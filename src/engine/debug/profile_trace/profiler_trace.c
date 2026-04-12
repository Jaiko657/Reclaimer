
#if DEBUG_BUILD

#include "engine/debug/profile_trace/profiler_trace.h"
#include "engine/core/time/time.h"
#include "engine/core/logger/logger.h"
#include "engine/core/platform/platform.h"
#include "engine/core/gfx/gfx.h"

#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#if defined(_WIN32)
#include <direct.h>
#endif

#define PROF_TRACE_CAP 200000
#define PROF_TRACE_STACK_CAP 256
#define PROF_TRACE_LIVE_SAMPLE_CAP 512
#define PROF_TRACE_METRIC_NODE_CAP 256

typedef struct {
    const char* name;
    const char* cat;
    uint64_t ts_us;
    uint64_t dur_us;
    int tid;
    uint32_t frame_id;
} prof_trace_event_t;

typedef struct {
    const char* name;
    const char* cat;
    uint64_t start_us_abs;
    uint64_t json_start_us;
    uint32_t frame_id;
    int kind;
    int metric_id;
    bool json_record;
} prof_trace_stack_entry_t;

typedef struct {
    uint64_t dur_us;
} prof_trace_live_sample_t;

typedef struct {
    prof_trace_live_sample_t samples[PROF_TRACE_LIVE_SAMPLE_CAP];
    size_t head;
    size_t count;
    prof_trace_metric_stats_t stats;
} prof_trace_live_metric_t;

typedef enum {
    PROF_TRACE_NODE_ROOT = 0,
    PROF_TRACE_NODE_PHASE,
    PROF_TRACE_NODE_SYSTEM,
    PROF_TRACE_NODE_SUBSYSTEM
} prof_trace_node_kind_t;

typedef struct {
    const char* name;
    prof_trace_node_kind_t kind;
    int tid;
    int parent_id;
    bool overlay_visible;
    bool overlay_show_children;
    prof_trace_live_metric_t live;
} prof_trace_metric_node_t;

static prof_trace_event_t g_events[PROF_TRACE_CAP];
static size_t g_event_count = 0;

static prof_trace_stack_entry_t g_stack_tick[PROF_TRACE_STACK_CAP];
static size_t g_stack_tick_count = 0;
static prof_trace_stack_entry_t g_stack_present[PROF_TRACE_STACK_CAP];
static size_t g_stack_present_count = 0;

static bool g_active = false;
static uint64_t g_end_us = 0;
static uint64_t g_base_us = 0;
static int g_flags = 0;
static int g_auto_index = 0;
static bool g_show_overlay = false;
static bool g_enable_subsystems = false;
static uint32_t g_live_window_samples = 60;
static prof_trace_metric_node_t g_metric_nodes[PROF_TRACE_METRIC_NODE_CAP];
static size_t g_metric_node_count = 0;
static int g_root_tick_metric_id = -1;
static int g_root_present_metric_id = -1;

static uint64_t prof_trace_now_us(void)
{
    double now = time_now();
    if (now <= 0.0) return 0;
    return (uint64_t)(now * 1000000.0);
}

static bool prof_trace_json_is_enabled(void)
{
    return g_active && (g_flags & PROF_TRACE_ENABLE_JSON) != 0;
}

static void prof_trace_live_metric_refresh(prof_trace_live_metric_t* metric)
{
    uint32_t window = g_live_window_samples;
    if (window == 0) window = 1;
    while (metric->count > (size_t)window) {
        metric->head = (metric->head + 1) % PROF_TRACE_LIVE_SAMPLE_CAP;
        metric->count--;
    }

    prof_trace_metric_stats_t stats = {0};
    if (metric->count == 0) {
        metric->stats = stats;
        return;
    }

    uint64_t sum_us = 0;
    uint64_t min_us = UINT64_MAX;
    uint64_t max_us = 0;

    for (size_t i = 0; i < metric->count; ++i) {
        size_t idx = (metric->head + i) % PROF_TRACE_LIVE_SAMPLE_CAP;
        uint64_t dur_us = metric->samples[idx].dur_us;
        sum_us += dur_us;
        if (dur_us < min_us) min_us = dur_us;
        if (dur_us > max_us) max_us = dur_us;
    }

    size_t last_idx = (metric->head + metric->count - 1) % PROF_TRACE_LIVE_SAMPLE_CAP;
    stats.has_samples = true;
    stats.last_ms = (double)metric->samples[last_idx].dur_us / 1000.0;
    stats.avg_ms = ((double)sum_us / (double)metric->count) / 1000.0;
    stats.min_ms = (double)min_us / 1000.0;
    stats.max_ms = (double)max_us / 1000.0;
    stats.sample_count = (uint32_t)metric->count;
    metric->stats = stats;
}

static void prof_trace_live_metric_record(prof_trace_live_metric_t* metric, uint64_t dur_us)
{
    if (!metric) return;
    if (metric->count == PROF_TRACE_LIVE_SAMPLE_CAP) {
        metric->head = (metric->head + 1) % PROF_TRACE_LIVE_SAMPLE_CAP;
        metric->count--;
    }

    size_t tail = (metric->head + metric->count) % PROF_TRACE_LIVE_SAMPLE_CAP;
    metric->samples[tail] = (prof_trace_live_sample_t){
        .dur_us = dur_us,
    };
    metric->count++;
    prof_trace_live_metric_refresh(metric);
}

static int prof_trace_root_metric_id_for_tid(int tid)
{
    int* root_id = (tid == 2) ? &g_root_present_metric_id : &g_root_tick_metric_id;
    const char* root_name = (tid == 2) ? "present" : "tick";
    if (*root_id >= 0) return *root_id;
    if (g_metric_node_count >= PROF_TRACE_METRIC_NODE_CAP) return -1;

    int metric_id = (int)g_metric_node_count++;
    g_metric_nodes[metric_id] = (prof_trace_metric_node_t){
        .name = root_name,
        .kind = PROF_TRACE_NODE_ROOT,
        .tid = tid,
        .parent_id = -1,
        .overlay_visible = true,
        .overlay_show_children = false,
    };
    *root_id = metric_id;
    return metric_id;
}

static int prof_trace_metric_node_find(const char* name, prof_trace_node_kind_t kind, int tid, int parent_id)
{
    for (size_t i = 0; i < g_metric_node_count; ++i) {
        prof_trace_metric_node_t* node = &g_metric_nodes[i];
        if (node->kind != kind) continue;
        if (node->tid != tid) continue;
        if (node->parent_id != parent_id) continue;
        if (strcmp(node->name, name) != 0) continue;
        return (int)i;
    }
    return -1;
}

static int prof_trace_metric_node_get_or_create(const char* name, prof_trace_node_kind_t kind, int tid, int parent_id)
{
    int metric_id = prof_trace_metric_node_find(name, kind, tid, parent_id);
    if (metric_id >= 0) return metric_id;
    if (g_metric_node_count >= PROF_TRACE_METRIC_NODE_CAP) return -1;

    metric_id = (int)g_metric_node_count++;
    g_metric_nodes[metric_id] = (prof_trace_metric_node_t){
        .name = name ? name : "(unnamed)",
        .kind = kind,
        .tid = tid,
        .parent_id = parent_id,
        .overlay_visible = true,
        .overlay_show_children = false,
    };
    return metric_id;
}

static size_t* prof_trace_stack_count_for_tid(int tid)
{
    return (tid == 2) ? &g_stack_present_count : &g_stack_tick_count;
}

static prof_trace_stack_entry_t* prof_trace_stack_for_tid(int tid)
{
    return (tid == 2) ? g_stack_present : g_stack_tick;
}

static void prof_trace_event_record(const char* name, const char* cat, uint64_t ts_us,
                                    uint64_t dur_us, int tid, uint32_t frame_id)
{
    if (g_event_count >= PROF_TRACE_CAP) return;
    g_events[g_event_count++] = (prof_trace_event_t){
        .name = name,
        .cat = cat,
        .ts_us = ts_us,
        .dur_us = dur_us,
        .tid = tid,
        .frame_id = frame_id,
    };
}

static void prof_trace_push(int tid, prof_trace_node_kind_t kind,
                            const char* cat, const char* name, uint32_t frame_id)
{
    size_t* count = prof_trace_stack_count_for_tid(tid);
    if (*count >= PROF_TRACE_STACK_CAP) return;

    prof_trace_stack_entry_t* stack = prof_trace_stack_for_tid(tid);
    uint64_t now_us = prof_trace_now_us();
    if (now_us == 0) return;
    if (now_us < g_base_us) now_us = g_base_us;

    int metric_id = -1;
    if (kind == PROF_TRACE_NODE_ROOT) {
        metric_id = prof_trace_root_metric_id_for_tid(tid);
    } else {
        int parent_id = (*count > 0)
            ? stack[*count - 1].metric_id
            : prof_trace_root_metric_id_for_tid(tid);
        metric_id = prof_trace_metric_node_get_or_create(name, kind, tid, parent_id);
    }
    if (metric_id < 0) return;

    stack[*count] = (prof_trace_stack_entry_t){
        .name = name ? name : "(unnamed)",
        .cat = cat,
        .start_us_abs = now_us,
        .json_start_us = now_us - g_base_us,
        .frame_id = frame_id,
        .kind = kind,
        .metric_id = metric_id,
        .json_record = prof_trace_json_is_enabled(),
    };
    (*count)++;
}

static void prof_trace_pop(int tid)
{
    size_t* count = prof_trace_stack_count_for_tid(tid);
    if (*count == 0) return;

    prof_trace_stack_entry_t* stack = prof_trace_stack_for_tid(tid);
    prof_trace_stack_entry_t entry = stack[*count - 1];
    (*count)--;

    uint64_t now_us = prof_trace_now_us();
    if (now_us == 0) return;
    if (now_us < g_base_us) now_us = g_base_us;
    uint64_t dur_us = now_us >= entry.start_us_abs ? (now_us - entry.start_us_abs) : 0;

    if (entry.metric_id >= 0 && entry.metric_id < (int)g_metric_node_count) {
        prof_trace_live_metric_record(&g_metric_nodes[entry.metric_id].live, dur_us);
    }

    if (entry.json_record && prof_trace_json_is_enabled()) {
        prof_trace_event_record(entry.name, entry.cat, entry.json_start_us, dur_us, tid, entry.frame_id);
    }
}

static void prof_trace_write_json(FILE* f)
{
    fprintf(f, "{\n  \"traceEvents\": [\n");

    for (size_t i = 0; i < g_event_count; ++i) {
        const prof_trace_event_t* ev = &g_events[i];
        fprintf(f, "    {");
        fprintf(f, "\"name\":\"");
        const char* name = ev->name ? ev->name : "";
        for (const char* p = name; *p; ++p) {
            if (*p == '\\' || *p == '"') {
                fputc('\\', f);
                fputc(*p, f);
            } else if (*p == '\n') {
                fputs("\\n", f);
            } else if (*p == '\r') {
                fputs("\\r", f);
            } else if (*p == '\t') {
                fputs("\\t", f);
            } else {
                fputc(*p, f);
            }
        }
        fprintf(f, "\",\"cat\":\"%s\",\"ph\":\"X\",", ev->cat ? ev->cat : "");
        fprintf(f, "\"ts\":%" PRIu64 ",\"dur\":%" PRIu64 ",", ev->ts_us, ev->dur_us);
        fprintf(f, "\"pid\":0,\"tid\":%d,", ev->tid);
        fprintf(f, "\"args\":{\"frame\":%u}", ev->frame_id);
        fprintf(f, "}%s\n", (i + 1 < g_event_count) ? "," : "");
    }

    fprintf(f, "  ]\n}\n");
}

static void prof_trace_reset(void)
{
    g_event_count = 0;
    g_stack_tick_count = 0;
    g_stack_present_count = 0;
}

static bool prof_trace_write_file(const char* out_prefix)
{
    if (!out_prefix || !*out_prefix) {
        LOGC(LOGCAT(PROF), LOG_LVL_WARN, "prof_trace_write_file: empty output prefix");
        return false;
    }

    char path[512];
    snprintf(path, sizeof(path), "%s_trace.json", out_prefix);

    FILE* f = fopen(path, "w");
    if (!f) {
        LOGC(LOGCAT(PROF), LOG_LVL_ERROR, "prof_trace_write_file: failed to open '%s'", path);
        return false;
    }
    prof_trace_write_json(f);
    fclose(f);
    return true;
}

static void prof_trace_stop_auto(void)
{
    struct stat st;
    if (stat("captures", &st) != 0) {
#if defined(_WIN32)
        _mkdir("captures");
#else
        mkdir("captures", 0755);
#endif
    }

    char prefix[256];
    int start = g_auto_index;
    for (int attempt = 0; attempt < 10000; ++attempt) {
        int idx = start + attempt;
        snprintf(prefix, sizeof(prefix), "captures/trace_auto_%05d", idx);
        char path[512];
        snprintf(path, sizeof(path), "%s_trace.json", prefix);

        FILE* f = fopen(path, "r");
        if (f) {
            fclose(f);
            continue;
        }

        g_auto_index = idx + 1;
        prof_trace_write_file(prefix);
        return;
    }
}

static void prof_trace_maybe_autostop(void)
{
    if (!g_active || g_end_us == 0) return;

    uint64_t now_us = prof_trace_now_us();
    if (now_us >= g_end_us) {
        prof_trace_stop_auto();
        g_active = false;
        prof_trace_reset();
    }
}

void prof_trace_start(double duration_sec, int flags)
{
    g_flags = flags;
    prof_trace_reset();
    g_base_us = prof_trace_now_us();
    g_end_us = (duration_sec > 0.0)
        ? (g_base_us + (uint64_t)(duration_sec * 1000000.0))
        : 0;
    g_active = true;
}

bool prof_trace_stop(const char* out_prefix)
{
    if (!g_active) {
        LOGC(LOGCAT(PROF), LOG_LVL_DEBUG, "prof_trace_stop: trace not active");
        return false;
    }
    bool ok = true;
    if ((g_flags & PROF_TRACE_ENABLE_JSON) != 0) {
        ok = prof_trace_write_file(out_prefix);
    }
    g_active = false;
    prof_trace_reset();
    return ok;
}

bool prof_trace_is_active(void)
{
    return g_active;
}

bool prof_trace_get_metric_stats(prof_trace_metric_id_t metric, prof_trace_metric_stats_t* out_stats)
{
    if (!out_stats) return false;
    if ((int)metric < 0 || metric >= PROF_TRACE_METRIC_COUNT) {
        *out_stats = (prof_trace_metric_stats_t){0};
        return false;
    }

    int metric_id = (metric == PROF_TRACE_METRIC_PRESENT)
        ? prof_trace_root_metric_id_for_tid(2)
        : prof_trace_root_metric_id_for_tid(1);
    if (metric_id < 0) {
        *out_stats = (prof_trace_metric_stats_t){0};
        return false;
    }

    prof_trace_metric_node_t* node = &g_metric_nodes[metric_id];
    prof_trace_live_metric_refresh(&node->live);
    *out_stats = node->live.stats;
    return node->live.stats.has_samples;
}

void prof_trace_set_live_window_samples(uint32_t sample_count)
{
    if (sample_count == 0) sample_count = 1;
    if (sample_count > PROF_TRACE_LIVE_SAMPLE_CAP) sample_count = PROF_TRACE_LIVE_SAMPLE_CAP;
    g_live_window_samples = sample_count;

    for (size_t i = 0; i < g_metric_node_count; ++i) {
        prof_trace_live_metric_refresh(&g_metric_nodes[i].live);
    }
}

uint32_t prof_trace_get_live_window_samples(void)
{
    return g_live_window_samples;
}

void prof_trace_overlay_set(bool v)
{
    g_show_overlay = v;
}

bool prof_trace_overlay_get(void)
{
    return g_show_overlay;
}

void prof_trace_subsystems_set(bool enabled)
{
    g_enable_subsystems = enabled;
}

bool prof_trace_subsystems_get(void)
{
    return g_enable_subsystems;
}

static const char* prof_trace_metric_display_name(const prof_trace_metric_node_t* node)
{
    if (!node) return "(unknown)";
    if (node->kind != PROF_TRACE_NODE_ROOT) return node->name;
    return (node->tid == 2) ? "Present" : "Tick";
}

static void prof_trace_overlay_reset_config(void)
{
    int tick_id = prof_trace_root_metric_id_for_tid(1);
    int present_id = prof_trace_root_metric_id_for_tid(2);

    if (tick_id >= 0) {
        g_metric_nodes[tick_id].overlay_visible = true;
        g_metric_nodes[tick_id].overlay_show_children = false;
    }
    if (present_id >= 0) {
        g_metric_nodes[present_id].overlay_visible = true;
        g_metric_nodes[present_id].overlay_show_children = false;
    }

    for (size_t i = 0; i < g_metric_node_count; ++i) {
        if (g_metric_nodes[i].kind == PROF_TRACE_NODE_PHASE ||
            g_metric_nodes[i].kind == PROF_TRACE_NODE_SYSTEM) {
            g_metric_nodes[i].overlay_show_children = false;
        }
    }
}

static int prof_trace_overlay_root_id_from_token(const char* token)
{
    if (!token) return -1;
    if (strcmp(token, "tick") == 0) return prof_trace_root_metric_id_for_tid(1);
    if (strcmp(token, "present") == 0) return prof_trace_root_metric_id_for_tid(2);
    return -1;
}

static int prof_trace_overlay_phase_id_from_name(int root_id, const char* phase_name)
{
    if (root_id < 0 || !phase_name || !*phase_name) return -1;
    int tid = g_metric_nodes[root_id].tid;
    return prof_trace_metric_node_find(phase_name, PROF_TRACE_NODE_PHASE, tid, root_id);
}

typedef struct {
    int node_id;
    int indent;
} prof_trace_overlay_row_t;

static gfx_color prof_trace_overlay_color_for_indent(int indent)
{
    switch (indent) {
    case 0: return GFX_RAYWHITE;
    case 1: return GFX_COLOR(210, 210, 210, 255);
    default: return GFX_COLOR(170, 170, 170, 255);
    }
}

static bool prof_trace_overlay_append_row(int node_id, int indent,
                                          prof_trace_overlay_row_t* out_rows,
                                          size_t row_cap, size_t* row_count)
{
    if (!out_rows || !row_count) return false;
    if (node_id < 0 || node_id >= (int)g_metric_node_count) return false;
    if (*row_count >= row_cap) return false;

    prof_trace_metric_node_t* node = &g_metric_nodes[node_id];
    prof_trace_live_metric_refresh(&node->live);
    if (!node->live.stats.has_samples) return false;

    out_rows[*row_count] = (prof_trace_overlay_row_t){
        .node_id = node_id,
        .indent = indent,
    };
    (*row_count)++;
    return true;
}

static size_t prof_trace_overlay_collect_rows_for_parent(int parent_id, int indent,
                                                         prof_trace_overlay_row_t* rows,
                                                         size_t row_cap, size_t row_count)
{
    if (parent_id < 0 || parent_id >= (int)g_metric_node_count) return row_count;
    prof_trace_metric_node_t* parent = &g_metric_nodes[parent_id];

    for (size_t i = 0; i < g_metric_node_count; ++i) {
        prof_trace_metric_node_t* node = &g_metric_nodes[i];
        if (node->parent_id != parent_id) continue;
        if (row_count >= row_cap) return row_count;
        if (prof_trace_overlay_append_row((int)i, indent, rows, row_cap, &row_count)) {
        }
        if (parent->overlay_show_children && node->overlay_show_children) {
            row_count = prof_trace_overlay_collect_rows_for_parent((int)i, indent + 1, rows, row_cap, row_count);
        }
    }
    return row_count;
}

void prof_trace_overlay_draw(void)
{
    if (!g_show_overlay) return;
    const int fs = 16;
    const int line_h = fs + 3;
    const char* title = "Profiler";
    prof_trace_overlay_row_t rows[128];
    size_t row_count = 0;

    int root_ids[2] = {
        prof_trace_root_metric_id_for_tid(1),
        prof_trace_root_metric_id_for_tid(2),
    };

    for (size_t ri = 0; ri < 2; ++ri) {
        int root_id = root_ids[ri];
        if (root_id < 0) continue;
        prof_trace_metric_node_t* root = &g_metric_nodes[root_id];
        if (!root->overlay_visible) continue;
        if (row_count < (sizeof(rows) / sizeof(rows[0]))) {
            prof_trace_overlay_append_row(root_id, 0, rows, sizeof(rows) / sizeof(rows[0]), &row_count);
        }
        if (root->overlay_show_children) {
            row_count = prof_trace_overlay_collect_rows_for_parent(root_id, 1,
                                                                   rows,
                                                                   sizeof(rows) / sizeof(rows[0]),
                                                                   row_count);
        }
    }

    if (row_count == 0) return;

    const char* avg_title = "avg";
    const char* min_title = "min";
    const char* max_title = "max";
    int label_w = gfx_measure_text(title, fs);
    int avg_w = gfx_measure_text(avg_title, fs);
    int min_w = gfx_measure_text(min_title, fs);
    int max_w = gfx_measure_text(max_title, fs);
    char value_buf[32];

    for (size_t i = 0; i < row_count; ++i) {
        prof_trace_overlay_row_t row = rows[i];
        prof_trace_metric_node_t* node = &g_metric_nodes[row.node_id];
        int indent_px = row.indent * 18;
        int name_w = indent_px + gfx_measure_text(prof_trace_metric_display_name(node), fs);
        if (name_w > label_w) label_w = name_w;

        snprintf(value_buf, sizeof(value_buf), "%.2f", node->live.stats.avg_ms);
        { int w = gfx_measure_text(value_buf, fs); if (w > avg_w) avg_w = w; }
        snprintf(value_buf, sizeof(value_buf), "%.2f", node->live.stats.min_ms);
        { int w = gfx_measure_text(value_buf, fs); if (w > min_w) min_w = w; }
        snprintf(value_buf, sizeof(value_buf), "%.2f", node->live.stats.max_ms);
        { int w = gfx_measure_text(value_buf, fs); if (w > max_w) max_w = w; }
    }

    int x = 16;
    int y = 16;
    int name_x = x;
    int avg_x = name_x + label_w + 24;
    int min_x = avg_x + avg_w + 28;
    int max_x = min_x + min_w + 28;
    int tw = (max_x + max_w) - x;
    gfx_draw_rect((gfx_rect){
        .x = (float)(x - 8),
        .y = (float)(y - 4),
        .w = (float)(tw + 16),
        .h = (float)(line_h * (int)(row_count + 2) + 8)
    }, GFX_COLOR(0, 0, 0, 160));

    gfx_draw_text(title, x, y, fs, GFX_RAYWHITE);
    gfx_draw_text(avg_title, avg_x, y + line_h, fs, GFX_COLOR(190, 190, 190, 255));
    gfx_draw_text(min_title, min_x, y + line_h, fs, GFX_COLOR(190, 190, 190, 255));
    gfx_draw_text(max_title, max_x, y + line_h, fs, GFX_COLOR(190, 190, 190, 255));

    for (size_t i = 0; i < row_count; ++i) {
        prof_trace_overlay_row_t row = rows[i];
        prof_trace_metric_node_t* node = &g_metric_nodes[row.node_id];
        gfx_color row_color = prof_trace_overlay_color_for_indent(row.indent);
        int row_y = y + line_h * (int)(i + 2);
        int indent_px = row.indent * 18;

        gfx_draw_text(prof_trace_metric_display_name(node), name_x + indent_px, row_y, fs, row_color);

        snprintf(value_buf, sizeof(value_buf), "%.2f", node->live.stats.avg_ms);
        gfx_draw_text(value_buf, avg_x + (avg_w - gfx_measure_text(value_buf, fs)), row_y, fs, row_color);
        snprintf(value_buf, sizeof(value_buf), "%.2f", node->live.stats.min_ms);
        gfx_draw_text(value_buf, min_x + (min_w - gfx_measure_text(value_buf, fs)), row_y, fs, row_color);
        snprintf(value_buf, sizeof(value_buf), "%.2f", node->live.stats.max_ms);
        gfx_draw_text(value_buf, max_x + (max_w - gfx_measure_text(value_buf, fs)), row_y, fs, row_color);
    }
}

void prof_trace_overlay_layer(const render_view_t* view, void* data)
{
    (void)view;
    (void)data;
    prof_trace_overlay_draw();
}

void prof_trace_frame_begin(uint32_t frame_id)
{
    (void)frame_id;
}

void prof_trace_frame_end(uint32_t frame_id)
{
    (void)frame_id;
    prof_trace_maybe_autostop();
}

void prof_trace_tick_begin(uint32_t frame_id)
{
    prof_trace_push(1, PROF_TRACE_NODE_ROOT, "tick", "tick", frame_id);
}

void prof_trace_tick_end(uint32_t frame_id)
{
    (void)frame_id;
    prof_trace_pop(1);
    prof_trace_maybe_autostop();
}

void prof_trace_present_begin(uint32_t frame_id)
{
    prof_trace_push(2, PROF_TRACE_NODE_ROOT, "present", "present", frame_id);
}

void prof_trace_present_end(uint32_t frame_id)
{
    (void)frame_id;
    prof_trace_pop(2);
    prof_trace_maybe_autostop();
}

void prof_trace_present_end_frame(uint32_t frame_id)
{
    prof_trace_present_end(frame_id);
    prof_trace_frame_end(frame_id);
}

void prof_trace_phase_begin(int tid, uint32_t frame_id, const char* phase_name)
{
    prof_trace_push(tid, PROF_TRACE_NODE_PHASE, "phase", phase_name, frame_id);
}

void prof_trace_phase_end(int tid, uint32_t frame_id)
{
    (void)frame_id;
    prof_trace_pop(tid);
}

void prof_trace_system_begin(int tid, uint32_t frame_id, const char* system_name)
{
    prof_trace_push(tid, PROF_TRACE_NODE_SYSTEM, "system", system_name, frame_id);
}

void prof_trace_system_end(int tid, uint32_t frame_id)
{
    (void)frame_id;
    prof_trace_pop(tid);
}

ProfilerSubscopeHandle profiler_subsystem_begin(const char* subsystem_name)
{
    if (!g_enable_subsystems) return (ProfilerSubscopeHandle){0};

    const int stack_search_order[2] = {1, 2};
    for (size_t i = 0; i < 2; ++i) {
        int tid = stack_search_order[i];
        size_t* count = prof_trace_stack_count_for_tid(tid);
        if (!count || *count == 0) continue;

        prof_trace_stack_entry_t* stack = prof_trace_stack_for_tid(tid);
        prof_trace_stack_entry_t top = stack[*count - 1];
        if (top.kind != PROF_TRACE_NODE_SYSTEM && top.kind != PROF_TRACE_NODE_SUBSYSTEM) continue;

        prof_trace_push(tid, PROF_TRACE_NODE_SUBSYSTEM, "subsystem", subsystem_name, top.frame_id);
        size_t* new_count = prof_trace_stack_count_for_tid(tid);
        if (!new_count || *new_count == 0) return (ProfilerSubscopeHandle){0};

        return (ProfilerSubscopeHandle){
            .tid = tid,
            .frame_id = top.frame_id,
            .depth = (uint32_t)(*new_count),
            .active = true,
        };
    }

    return (ProfilerSubscopeHandle){0};
}

void profiler_subsystem_end(ProfilerSubscopeHandle handle)
{
    if (!handle.active) return;

    size_t* count = prof_trace_stack_count_for_tid(handle.tid);
    if (!count || *count == 0) return;

    prof_trace_stack_entry_t* stack = prof_trace_stack_for_tid(handle.tid);
    prof_trace_stack_entry_t top = stack[*count - 1];
    if (top.kind != PROF_TRACE_NODE_SUBSYSTEM) return;
    if (top.frame_id != handle.frame_id) return;
    if ((uint32_t)(*count) != handle.depth) return;

    prof_trace_pop(handle.tid);
}

#include "engine/debug/debug_commands/debug_command_registry.h"

static bool trace_next_prefix(char* out_prefix, size_t cap)
{
    const char* dir = "captures";
    if (!platform_dir_exists(dir)) {
        if (!platform_make_dir(dir)) return false;
    }

    static int s_next = 0;
    for (int attempt = 0; attempt < 10000; ++attempt) {
        int idx = s_next + attempt;
        snprintf(out_prefix, cap, "%s/trace_%05d", dir, idx);
        char path[512];
        snprintf(path, sizeof(path), "%s_trace.json", out_prefix);
        if (platform_file_exists(path)) continue;
        s_next = idx + 1;
        return true;
    }
    return false;
}

static void handle_run_trace_start(const char* args)
{
    (void)args;
    if (prof_trace_is_active()) {
        dbgcmd_replyf("trace: already active\n");
        return;
    }
    prof_trace_start(0.0, PROF_TRACE_ENABLE_JSON);
    dbgcmd_replyf("trace: started\n");
}

static void handle_run_trace_end(const char* args)
{
    (void)args;
    if (!prof_trace_is_active()) {
        dbgcmd_replyf("trace: not active\n");
        return;
    }
    char prefix[256];
    if (!trace_next_prefix(prefix, sizeof(prefix))) {
        dbgcmd_replyf("trace: failed: no free filename\n");
        return;
    }
    if (!prof_trace_stop(prefix)) {
        dbgcmd_replyf("trace: failed: write error\n");
        return;
    }
    dbgcmd_replyf("trace: saved %s_trace.json\n", prefix);
}

static void handle_run_trace_for_ticks(const char* args)
{
    int ticks = 0;
    if (sscanf(args, "%d", &ticks) != 1 || ticks <= 0) {
        dbgcmd_replyf("trace_for_ticks: expected positive tick count\n");
        return;
    }
    if (prof_trace_is_active()) {
        dbgcmd_replyf("trace: already active\n");
        return;
    }
    double dt = (double)time_frame_dt();
    if (dt <= 0.0) dt = 1.0 / 60.0;
    double duration = ticks * dt;
    prof_trace_start(duration, PROF_TRACE_ENABLE_JSON);
    dbgcmd_replyf("trace_for_ticks: started for %d ticks\n", ticks);
}

static void handle_set_show_profiler_overlay(const char* args)
{
    int v = 0; sscanf(args, "%d", &v);
    prof_trace_overlay_set(v != 0);
}

static void handle_get_show_profiler_overlay(const char* args)
{
    (void)args;
    dbgcmd_replyf("show_profiler_overlay: %s\n", prof_trace_overlay_get() ? "true" : "false");
}

static void handle_set_profiler_subsystems(const char* args)
{
    int v = 0;
    sscanf(args, "%d", &v);
    prof_trace_subsystems_set(v != 0);
}

static void handle_get_profiler_subsystems(const char* args)
{
    (void)args;
    dbgcmd_replyf("profiler_subsystems: %s\n", prof_trace_subsystems_get() ? "true" : "false");
}

static void handle_set_profiler_overlay_roots(const char* args)
{
    char mode[32] = {0};
    if (sscanf(args, "%31s", mode) != 1) {
        dbgcmd_replyf("usage: set profiler_overlay_roots <tick|present|both>\n");
        return;
    }

    int tick_id = prof_trace_root_metric_id_for_tid(1);
    int present_id = prof_trace_root_metric_id_for_tid(2);
    if (tick_id < 0 || present_id < 0) return;

    if (strcmp(mode, "tick") == 0) {
        g_metric_nodes[tick_id].overlay_visible = true;
        g_metric_nodes[present_id].overlay_visible = false;
    } else if (strcmp(mode, "present") == 0) {
        g_metric_nodes[tick_id].overlay_visible = false;
        g_metric_nodes[present_id].overlay_visible = true;
    } else if (strcmp(mode, "both") == 0) {
        g_metric_nodes[tick_id].overlay_visible = true;
        g_metric_nodes[present_id].overlay_visible = true;
    } else {
        dbgcmd_replyf("usage: set profiler_overlay_roots <tick|present|both>\n");
    }
}

static void handle_set_profiler_overlay_phases(const char* args)
{
    char root_name[32] = {0};
    int enabled = 0;
    if (sscanf(args, "%31s %d", root_name, &enabled) != 2) {
        dbgcmd_replyf("usage: set profiler_overlay_phases <tick|present> <0|1>\n");
        return;
    }

    int root_id = prof_trace_overlay_root_id_from_token(root_name);
    if (root_id < 0) {
        dbgcmd_replyf("unknown profiler root: %s\n", root_name);
        return;
    }

    g_metric_nodes[root_id].overlay_visible = true;
    g_metric_nodes[root_id].overlay_show_children = enabled != 0;
}

static void handle_set_profiler_overlay_systems(const char* args)
{
    char root_name[32] = {0};
    char phase_name[64] = {0};
    int enabled = 0;
    if (sscanf(args, "%31s %63s %d", root_name, phase_name, &enabled) != 3) {
        dbgcmd_replyf("usage: set profiler_overlay_systems <tick|present> <PHASE_NAME> <0|1>\n");
        return;
    }

    int root_id = prof_trace_overlay_root_id_from_token(root_name);
    if (root_id < 0) {
        dbgcmd_replyf("unknown profiler root: %s\n", root_name);
        return;
    }

    int phase_id = prof_trace_overlay_phase_id_from_name(root_id, phase_name);
    if (phase_id < 0) {
        dbgcmd_replyf("unknown profiler phase under %s: %s\n", root_name, phase_name);
        return;
    }

    g_metric_nodes[root_id].overlay_visible = true;
    g_metric_nodes[root_id].overlay_show_children = true;
    g_metric_nodes[phase_id].overlay_show_children = enabled != 0;
}

static int prof_trace_overlay_system_id_from_name(int phase_id, const char* system_name)
{
    if (phase_id < 0 || !system_name || !*system_name) return -1;
    int tid = g_metric_nodes[phase_id].tid;
    return prof_trace_metric_node_find(system_name, PROF_TRACE_NODE_SYSTEM, tid, phase_id);
}

static void handle_set_profiler_overlay_subsystems(const char* args)
{
    char root_name[32] = {0};
    char phase_name[64] = {0};
    char system_name[64] = {0};
    int enabled = 0;
    if (sscanf(args, "%31s %63s %63s %d", root_name, phase_name, system_name, &enabled) != 4) {
        dbgcmd_replyf("usage: set profiler_overlay_subsystems <tick|present> <PHASE_NAME> <SYSTEM_NAME> <0|1>\n");
        return;
    }

    int root_id = prof_trace_overlay_root_id_from_token(root_name);
    if (root_id < 0) {
        dbgcmd_replyf("unknown profiler root: %s\n", root_name);
        return;
    }
    int phase_id = prof_trace_overlay_phase_id_from_name(root_id, phase_name);
    if (phase_id < 0) {
        dbgcmd_replyf("unknown profiler phase under %s: %s\n", root_name, phase_name);
        return;
    }
    int system_id = prof_trace_overlay_system_id_from_name(phase_id, system_name);
    if (system_id < 0) {
        dbgcmd_replyf("unknown profiler system under %s/%s: %s\n", root_name, phase_name, system_name);
        return;
    }

    g_metric_nodes[root_id].overlay_visible = true;
    g_metric_nodes[root_id].overlay_show_children = true;
    g_metric_nodes[phase_id].overlay_show_children = true;
    g_metric_nodes[system_id].overlay_show_children = enabled != 0;
}

static void handle_get_profiler_overlay_config(const char* args)
{
    (void)args;
    dbgcmd_replyf("window_samples=%u\n", prof_trace_get_live_window_samples());
    int root_ids[2] = {
        prof_trace_root_metric_id_for_tid(1),
        prof_trace_root_metric_id_for_tid(2),
    };

    for (size_t ri = 0; ri < 2; ++ri) {
        int root_id = root_ids[ri];
        if (root_id < 0) continue;
        prof_trace_metric_node_t* root = &g_metric_nodes[root_id];
        dbgcmd_replyf("%s visible=%s phases=%s\n",
                      prof_trace_metric_display_name(root),
                      root->overlay_visible ? "true" : "false",
                      root->overlay_show_children ? "true" : "false");
        for (size_t i = 0; i < g_metric_node_count; ++i) {
            prof_trace_metric_node_t* node = &g_metric_nodes[i];
            if (node->parent_id != root_id || node->kind != PROF_TRACE_NODE_PHASE) continue;
            dbgcmd_replyf("  %s systems=%s\n",
                          node->name,
                          node->overlay_show_children ? "true" : "false");
            for (size_t j = 0; j < g_metric_node_count; ++j) {
                prof_trace_metric_node_t* sys = &g_metric_nodes[j];
                if (sys->parent_id != (int)i || sys->kind != PROF_TRACE_NODE_SYSTEM) continue;
                dbgcmd_replyf("    %s subsystems=%s\n",
                              sys->name,
                              sys->overlay_show_children ? "true" : "false");
            }
        }
    }
    dbgcmd_replyf("subsystems_enabled=%s\n", prof_trace_subsystems_get() ? "true" : "false");
}

static void prof_trace_print_node_stats(const char* path, prof_trace_metric_node_t* node)
{
    prof_trace_live_metric_refresh(&node->live);
    if (!node->live.stats.has_samples) {
        dbgcmd_replyf("profiler %s: no samples\n", path);
        return;
    }
    dbgcmd_replyf("profiler %s: avg=%.3fms min=%.3fms max=%.3fms last=%.3fms n=%u\n",
                  path,
                  node->live.stats.avg_ms,
                  node->live.stats.min_ms,
                  node->live.stats.max_ms,
                  node->live.stats.last_ms,
                  node->live.stats.sample_count);
}

static void handle_get_profiler_root_stats(const char* args)
{
    char root_name[32] = {0};
    if (sscanf(args, "%31s", root_name) != 1) {
        dbgcmd_replyf("usage: get profiler_root_stats <tick|present>\n");
        return;
    }
    int root_id = prof_trace_overlay_root_id_from_token(root_name);
    if (root_id < 0) {
        dbgcmd_replyf("unknown profiler root: %s\n", root_name);
        return;
    }
    prof_trace_print_node_stats(root_name, &g_metric_nodes[root_id]);
}

static void handle_get_profiler_phase_stats(const char* args)
{
    char root_name[32] = {0};
    char phase_name[64] = {0};
    if (sscanf(args, "%31s %63s", root_name, phase_name) != 2) {
        dbgcmd_replyf("usage: get profiler_phase_stats <tick|present> <PHASE_NAME>\n");
        return;
    }
    int root_id = prof_trace_overlay_root_id_from_token(root_name);
    if (root_id < 0) {
        dbgcmd_replyf("unknown profiler root: %s\n", root_name);
        return;
    }
    int phase_id = prof_trace_overlay_phase_id_from_name(root_id, phase_name);
    if (phase_id < 0) {
        dbgcmd_replyf("unknown profiler phase under %s: %s\n", root_name, phase_name);
        return;
    }
    char path[160];
    snprintf(path, sizeof(path), "%s/%s", root_name, phase_name);
    prof_trace_print_node_stats(path, &g_metric_nodes[phase_id]);
}

static void handle_get_profiler_system_stats(const char* args)
{
    char root_name[32] = {0};
    char phase_name[64] = {0};
    char system_name[64] = {0};
    if (sscanf(args, "%31s %63s %63s", root_name, phase_name, system_name) != 3) {
        dbgcmd_replyf("usage: get profiler_system_stats <tick|present> <PHASE_NAME> <SYSTEM_NAME>\n");
        return;
    }
    int root_id = prof_trace_overlay_root_id_from_token(root_name);
    if (root_id < 0) {
        dbgcmd_replyf("unknown profiler root: %s\n", root_name);
        return;
    }
    int phase_id = prof_trace_overlay_phase_id_from_name(root_id, phase_name);
    if (phase_id < 0) {
        dbgcmd_replyf("unknown profiler phase under %s: %s\n", root_name, phase_name);
        return;
    }
    int system_id = prof_trace_overlay_system_id_from_name(phase_id, system_name);
    if (system_id < 0) {
        dbgcmd_replyf("unknown profiler system under %s/%s: %s\n",
                      root_name, phase_name, system_name);
        return;
    }
    char path[256];
    snprintf(path, sizeof(path), "%s/%s/%s", root_name, phase_name, system_name);
    prof_trace_print_node_stats(path, &g_metric_nodes[system_id]);
}

static void handle_get_profiler_subsystem_stats(const char* args)
{
    char root_name[32] = {0};
    char phase_name[64] = {0};
    char system_name[64] = {0};
    char subsystem_name[64] = {0};
    if (sscanf(args, "%31s %63s %63s %63s",
               root_name, phase_name, system_name, subsystem_name) != 4) {
        dbgcmd_replyf("usage: get profiler_subsystem_stats <tick|present> <PHASE_NAME> <SYSTEM_NAME> <SUBSYSTEM_NAME>\n");
        return;
    }
    int root_id = prof_trace_overlay_root_id_from_token(root_name);
    if (root_id < 0) {
        dbgcmd_replyf("unknown profiler root: %s\n", root_name);
        return;
    }
    int phase_id = prof_trace_overlay_phase_id_from_name(root_id, phase_name);
    if (phase_id < 0) {
        dbgcmd_replyf("unknown profiler phase under %s: %s\n", root_name, phase_name);
        return;
    }
    int system_id = prof_trace_overlay_system_id_from_name(phase_id, system_name);
    if (system_id < 0) {
        dbgcmd_replyf("unknown profiler system under %s/%s: %s\n",
                      root_name, phase_name, system_name);
        return;
    }
    int sub_id = prof_trace_metric_node_find(subsystem_name, PROF_TRACE_NODE_SUBSYSTEM,
                                             g_metric_nodes[system_id].tid, system_id);
    if (sub_id < 0) {
        dbgcmd_replyf("unknown profiler subsystem under %s/%s/%s: %s\n",
                      root_name, phase_name, system_name, subsystem_name);
        return;
    }
    char path[320];
    snprintf(path, sizeof(path), "%s/%s/%s/%s",
             root_name, phase_name, system_name, subsystem_name);
    prof_trace_print_node_stats(path, &g_metric_nodes[sub_id]);
}

static void handle_run_profiler_overlay_reset(const char* args)
{
    (void)args;
    prof_trace_overlay_reset_config();
    dbgcmd_replyf("profiler overlay config reset\n");
}

static void handle_set_profiler_window_samples(const char* args)
{
    unsigned int sample_count = 0;
    if (sscanf(args, "%u", &sample_count) != 1 || sample_count == 0) {
        dbgcmd_replyf("usage: set profiler_window_samples <1-%d>\n", PROF_TRACE_LIVE_SAMPLE_CAP);
        return;
    }
    prof_trace_set_live_window_samples((uint32_t)sample_count);
}

static void handle_get_profiler_window_samples(const char* args)
{
    (void)args;
    dbgcmd_replyf("profiler_window_samples: %u\n", prof_trace_get_live_window_samples());
}

void debug_command_register_profiler(void)
{
    dbgcmd_register_set("show_profiler_overlay", handle_set_show_profiler_overlay);
    dbgcmd_register_get("show_profiler_overlay", handle_get_show_profiler_overlay);
    dbgcmd_register_set("profiler_subsystems", handle_set_profiler_subsystems);
    dbgcmd_register_get("profiler_subsystems", handle_get_profiler_subsystems);
    dbgcmd_register_set("profiler_window_samples", handle_set_profiler_window_samples);
    dbgcmd_register_get("profiler_window_samples", handle_get_profiler_window_samples);
    dbgcmd_register_set("profiler_overlay_roots", handle_set_profiler_overlay_roots);
    dbgcmd_register_set("profiler_overlay_phases", handle_set_profiler_overlay_phases);
    dbgcmd_register_set("profiler_overlay_systems", handle_set_profiler_overlay_systems);
    dbgcmd_register_set("profiler_overlay_subsystems", handle_set_profiler_overlay_subsystems);
    dbgcmd_register_get("profiler_overlay_config", handle_get_profiler_overlay_config);
    dbgcmd_register_get("profiler_root_stats", handle_get_profiler_root_stats);
    dbgcmd_register_get("profiler_phase_stats", handle_get_profiler_phase_stats);
    dbgcmd_register_get("profiler_system_stats", handle_get_profiler_system_stats);
    dbgcmd_register_get("profiler_subsystem_stats", handle_get_profiler_subsystem_stats);
    dbgcmd_register_run("profiler_overlay_reset", handle_run_profiler_overlay_reset);
    dbgcmd_register_run("trace_start", handle_run_trace_start);
    dbgcmd_register_run("trace_end",   handle_run_trace_end);
    dbgcmd_register_run("trace_for_ticks", handle_run_trace_for_ticks);
}

#endif
