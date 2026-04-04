#include "engine/debug/engine_debug_args/engine_debug_args.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

static bool has_dashdash_prefix(const char* s)
{
    return s && s[0] == '-' && s[1] == '-';
}

#if DEBUG_BUILD
static bool is_cli_key_token(const char* s)
{
    return has_dashdash_prefix(s) && s[2] != '\0';
}
#endif

const char* engine_debug_args_find_work_dir_override(int argc, char** argv,
                                                     char* out_buf, size_t out_buf_size)
{
    if (!out_buf || out_buf_size == 0) return NULL;

    out_buf[0] = '\0';
    for (int i = 1; i < argc; ++i) {
        const char* arg = argv[i];
        if (!arg) continue;

        bool is_set_work_dir = false;
        if (strcmp(arg, "--set-work-dir") == 0) {
            is_set_work_dir = true;
        } else if (strcmp(arg, "--") == 0 && i + 1 < argc && argv[i + 1]
                   && strcmp(argv[i + 1], "set-work-dir") == 0) {
            is_set_work_dir = true;
            ++i;
        }

        if (!is_set_work_dir) continue;
        if (i + 1 >= argc || !argv[i + 1] || has_dashdash_prefix(argv[i + 1])) continue;

        const char* value = argv[i + 1];
        size_t n = strlen(value);
        if (n >= out_buf_size) n = out_buf_size - 1;
        memcpy(out_buf, value, n);
        out_buf[n] = '\0';
        ++i;
    }

    return out_buf[0] ? out_buf : NULL;
}

#if DEBUG_BUILD

#include "engine/app/engine_manager/engine_manager.h"
#include "engine/core/platform/platform.h"
#include "engine/app/engine_phases/engine_phase.h"
#include "engine/core/logger/logger.h"
#include "engine/core/logger/logger_debug_api.h"
#include "engine/debug/debug_commands/debug_command_registry.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define ENGINE_ARG_MAX_REGISTRY 16
#define ENGINE_ARG_MAX_CMDS     64
#define ENGINE_ARG_MAX_VALUE    512
#define ENGINE_ARG_MAX_LOG_CATS 64
#define ENGINE_ARG_LOG_CAT_LEN  32

typedef bool (*engine_arg_handler_fn)(const char* value);

typedef struct {
    const char* key;
    engine_arg_handler_fn fn;
} engine_arg_entry_t;

static engine_arg_entry_t s_registry[ENGINE_ARG_MAX_REGISTRY];
static int s_registry_count = 0;

static char s_pending_cmds[ENGINE_ARG_MAX_CMDS][ENGINE_ARG_MAX_VALUE];
static int s_pending_cmd_count = 0;

static char s_pending_debug_level[32] = {0};
static bool s_has_pending_debug_level = false;
static char s_pending_debug_cat_off[ENGINE_ARG_MAX_VALUE] = {0};
static char s_pending_debug_cat_on[ENGINE_ARG_MAX_VALUE] = {0};
static char s_seed_override[17] = {0};

static void trim_in_place(char* s)
{
    if (!s) return;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t')) {
        s[--n] = '\0';
    }
    size_t start = 0;
    while (s[start] == ' ' || s[start] == '\t') start++;
    if (start > 0) memmove(s, s + start, n - start + 1);
}

static void append_token(char* dst, size_t cap, const char* token)
{
    if (!dst || cap == 0 || !token) return;
    size_t used = strlen(dst);
    if (used > 0 && used + 1 < cap) {
        dst[used++] = ' ';
        dst[used] = '\0';
    }
    if (used + 1 >= cap) return;
    strncat(dst, token, cap - used - 1);
}

static void append_csv(char* dst, size_t cap, const char* csv)
{
    if (!dst || cap == 0 || !csv || !*csv) return;
    size_t used = strlen(dst);
    if (used > 0 && dst[used - 1] != ',' && used + 1 < cap) {
        dst[used++] = ',';
        dst[used] = '\0';
    }
    if (used + 1 >= cap) return;
    strncat(dst, csv, cap - used - 1);
}

static void trim_span(const char** p_start, const char** p_end)
{
    const char* s = *p_start;
    const char* e = *p_end;
    while (s < e && (*s == ' ' || *s == '\t')) ++s;
    while (e > s && (e[-1] == ' ' || e[-1] == '\t')) --e;
    *p_start = s;
    *p_end = e;
}

static bool equals_ci_span(const char* s, const char* span, size_t span_len)
{
    if (!s || !span) return false;
    for (size_t i = 0; i < span_len; ++i) {
        if (s[i] == '\0') return false;
        char a = s[i];
        char b = span[i];
        if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
        if (a != b) return false;
    }
    return s[span_len] == '\0';
}

static bool parse_csv_categories(const char* csv,
                                 char out[ENGINE_ARG_MAX_LOG_CATS][ENGINE_ARG_LOG_CAT_LEN],
                                 int* out_count,
                                 bool* out_contains_all)
{
    if (!out || !out_count || !out_contains_all || !csv) return false;

    int count = 0;
    bool contains_all = false;
    const char* p = csv;

    while (*p != '\0') {
        const char* start = p;
        while (*p != '\0' && *p != ',') ++p;
        const char* end = p;
        trim_span(&start, &end);

        if (start < end) {
            size_t len = (size_t)(end - start);
            if (len >= ENGINE_ARG_LOG_CAT_LEN) return false;
            if (equals_ci_span("all", start, len)) {
                contains_all = true;
            } else {
                bool dup = false;
                for (int i = 0; i < count; ++i) {
                    if (equals_ci_span(out[i], start, len)) {
                        dup = true;
                        break;
                    }
                }
                if (!dup) {
                    if (count >= ENGINE_ARG_MAX_LOG_CATS) return false;
                    memcpy(out[count], start, len);
                    out[count][len] = '\0';
                    ++count;
                }
            }
        }

        if (*p == ',') ++p;
    }

    *out_count = count;
    *out_contains_all = contains_all;
    return true;
}

static bool list_contains_ci(const char* name,
                             char list[ENGINE_ARG_MAX_LOG_CATS][ENGINE_ARG_LOG_CAT_LEN],
                             int count)
{
    if (!name || !*name) return false;
    for (int i = 0; i < count; ++i) {
        size_t n = strlen(name);
        if (equals_ci_span(list[i], name, n)) return true;
    }
    return false;
}

static void list_to_csv(char list[ENGINE_ARG_MAX_LOG_CATS][ENGINE_ARG_LOG_CAT_LEN], int count,
                        char* out, size_t out_cap)
{
    if (!out || out_cap == 0) return;
    out[0] = '\0';

    size_t pos = 0;
    for (int i = 0; i < count; ++i) {
        const char* s = list[i];
        if (!s || !s[0]) continue;
        if (pos > 0) {
            if (pos + 1 >= out_cap) break;
            out[pos++] = ',';
        }
        for (size_t j = 0; s[j] != '\0'; ++j) {
            if (pos + 1 >= out_cap) break;
            out[pos++] = s[j];
        }
        if (pos + 1 >= out_cap) break;
    }
    out[pos] = '\0';
}

static void sanitize_seed_value(char out[17], const char* seed)
{
    int n = 0;
    for (const char* p = seed; p && *p && n < 16; ++p) {
        unsigned char ch = (unsigned char)*p;
        out[n++] = ((ch >= '0' && ch <= '9') ||
                    (ch >= 'A' && ch <= 'Z') ||
                    (ch >= 'a' && ch <= 'z') ||
                    ch == '_' || ch == '-') ? (char)ch : '_';
    }
    out[n] = '\0';
}

static void engine_arg_register(const char* key, engine_arg_handler_fn fn)
{
    if (!key || !*key || !fn) return;
    if (s_registry_count >= ENGINE_ARG_MAX_REGISTRY) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_ERROR, "engine_debug_args: registry full, cannot add --%s", key);
        return;
    }
    s_registry[s_registry_count++] = (engine_arg_entry_t){ .key = key, .fn = fn };
}

static bool handle_cmd_arg(const char* value)
{
    if (s_pending_cmd_count >= ENGINE_ARG_MAX_CMDS) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: too many --cmd entries (max=%d)", ENGINE_ARG_MAX_CMDS);
        return false;
    }
    if (!value) value = "";
    strncpy(s_pending_cmds[s_pending_cmd_count], value, ENGINE_ARG_MAX_VALUE - 1);
    s_pending_cmds[s_pending_cmd_count][ENGINE_ARG_MAX_VALUE - 1] = '\0';
    trim_in_place(s_pending_cmds[s_pending_cmd_count]);
    if (s_pending_cmds[s_pending_cmd_count][0] == '\0') {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: --cmd ignored (empty value)");
        return false;
    }
    s_pending_cmd_count++;
    return true;
}

static bool handle_seed_arg(const char* value)
{
    if (!value || !*value) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: --seed requires value");
        return false;
    }

    sanitize_seed_value(s_seed_override, value);
    if (s_seed_override[0] == '\0') {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: --seed ignored (empty value)");
        return false;
    }

    LOGC(LOGCAT(DBG_CMD), LOG_LVL_INFO, "engine_debug_args: seed override '%s'", s_seed_override);
    return true;
}

static bool handle_debug_level_arg(const char* value)
{
    if (!value || !*value) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN,
             "engine_debug_args: --debug-level requires value (trace|debug|info|warn|error|fatal|0-5)");
        return false;
    }
    strncpy(s_pending_debug_level, value, sizeof(s_pending_debug_level) - 1);
    s_pending_debug_level[sizeof(s_pending_debug_level) - 1] = '\0';
    trim_in_place(s_pending_debug_level);
    if (s_pending_debug_level[0] == '\0') {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: --debug-level ignored (empty value)");
        return false;
    }
    s_has_pending_debug_level = true;
    return true;
}

static bool handle_debug_categories_off_arg(const char* value)
{
    if (!value || !*value) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: --debug-categories-off requires CSV or 'all'");
        return false;
    }
    append_csv(s_pending_debug_cat_off, sizeof(s_pending_debug_cat_off), value);
    trim_in_place(s_pending_debug_cat_off);
    return true;
}

static bool handle_debug_categories_on_arg(const char* value)
{
    if (!value || !*value) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: --debug-categories-on requires CSV");
        return false;
    }
    append_csv(s_pending_debug_cat_on, sizeof(s_pending_debug_cat_on), value);
    trim_in_place(s_pending_debug_cat_on);
    return true;
}

static bool handle_custom_tmx_arg(const char* value)
{
    if (!value || !*value) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: --custom-tmx requires TMX path");
        return false;
    }

    if (!engine_set_world_tmx_path(value)) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: --custom-tmx failed '%s'", value);
        return false;
    }

    LOGC(LOGCAT(DBG_CMD), LOG_LVL_INFO, "engine_debug_args: startup TMX override '%s'", value);
    return true;
}

static void apply_pending_logger_args(void)
{
    char err[256] = {0};

    if (s_has_pending_debug_level) {
        if (!logger_debug_apply_log_level_arg(s_pending_debug_level, err, sizeof(err))) {
            LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: --debug-level %s", err[0] ? err : "invalid value");
        } else {
            LOGC(LOGCAT(DBG_CMD), LOG_LVL_INFO, "engine_debug_args: debug level applied: %s", s_pending_debug_level);
        }
    }

    if (s_pending_debug_cat_off[0] == '\0' && s_pending_debug_cat_on[0] == '\0') {
        return;
    }

    char off[ENGINE_ARG_MAX_LOG_CATS][ENGINE_ARG_LOG_CAT_LEN] = {{0}};
    char on[ENGINE_ARG_MAX_LOG_CATS][ENGINE_ARG_LOG_CAT_LEN] = {{0}};
    int off_count = 0;
    int on_count = 0;
    bool off_all = false;
    bool on_has_all = false;

    if (s_pending_debug_cat_off[0] != '\0') {
        if (!parse_csv_categories(s_pending_debug_cat_off, off, &off_count, &off_all)) {
            LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN,
                 "engine_debug_args: --debug-categories-off invalid (max %d categories, names < %d chars)",
                 ENGINE_ARG_MAX_LOG_CATS, ENGINE_ARG_LOG_CAT_LEN);
            return;
        }
    }

    if (s_pending_debug_cat_on[0] != '\0') {
        if (!parse_csv_categories(s_pending_debug_cat_on, on, &on_count, &on_has_all)) {
            LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN,
                 "engine_debug_args: --debug-categories-on invalid (max %d categories, names < %d chars)",
                 ENGINE_ARG_MAX_LOG_CATS, ENGINE_ARG_LOG_CAT_LEN);
            return;
        }
    }

    if (on_has_all) {
        logger_debug_clear_log_cat_filters_arg();
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_INFO, "engine_debug_args: debug categories reset to all on");
        return;
    }

    if (off_all) {
        if (on_count > 0) {
            char allow_csv[ENGINE_ARG_MAX_VALUE] = {0};
            list_to_csv(on, on_count, allow_csv, sizeof(allow_csv));
            if (!logger_debug_apply_log_cat_allow_arg(allow_csv, err, sizeof(err))) {
                LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: --debug-categories-on %s",
                     err[0] ? err : "invalid value");
                return;
            }
            logger_debug_apply_log_cat_deny_arg("clear", err, sizeof(err));
            LOGC(LOGCAT(DBG_CMD), LOG_LVL_INFO, "engine_debug_args: debug categories on-only: %s", allow_csv);
        } else {
            if (!logger_debug_apply_log_cat_allow_arg("__NONE__", err, sizeof(err))) {
                LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: failed to apply category mute-all");
                return;
            }
            logger_debug_apply_log_cat_deny_arg("clear", err, sizeof(err));
            LOGC(LOGCAT(DBG_CMD), LOG_LVL_INFO, "engine_debug_args: debug categories all off");
        }
        return;
    }

    char deny_final[ENGINE_ARG_MAX_LOG_CATS][ENGINE_ARG_LOG_CAT_LEN] = {{0}};
    int deny_final_count = 0;
    for (int i = 0; i < off_count; ++i) {
        if (list_contains_ci(off[i], on, on_count)) continue;
        strncpy(deny_final[deny_final_count], off[i], ENGINE_ARG_LOG_CAT_LEN - 1);
        deny_final[deny_final_count][ENGINE_ARG_LOG_CAT_LEN - 1] = '\0';
        ++deny_final_count;
    }

    if (deny_final_count == 0) {
        logger_debug_apply_log_cat_deny_arg("clear", err, sizeof(err));
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_INFO, "engine_debug_args: debug categories deny cleared");
    } else {
        char deny_csv[ENGINE_ARG_MAX_VALUE] = {0};
        list_to_csv(deny_final, deny_final_count, deny_csv, sizeof(deny_csv));
        if (!logger_debug_apply_log_cat_deny_arg(deny_csv, err, sizeof(err))) {
            LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: --debug-categories-off %s",
                 err[0] ? err : "invalid value");
            return;
        }
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_INFO, "engine_debug_args: debug categories off applied: %s", deny_csv);
    }
}

#if !defined(BACKEND_HEADLESS)
static bool handle_input_record_arg(const char* value)
{
    if (!value || !*value) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: --input-record requires file path");
        return false;
    }
    char cmd[ENGINE_ARG_MAX_VALUE] = {0};
    snprintf(cmd, sizeof(cmd), "run input_record_start %s", value);
    return handle_cmd_arg(cmd);
}
#endif

static bool handle_input_replay_arg(const char* value)
{
    if (!value || !*value) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: --input-replay requires file path");
        return false;
    }
    char cmd[ENGINE_ARG_MAX_VALUE] = {0};
    snprintf(cmd, sizeof(cmd), "run input_replay_start %s", value);
    return handle_cmd_arg(cmd);
}

static bool handle_ticks_arg(const char* value)
{
    if (!value || !*value) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: --ticks requires integer value");
        return false;
    }
    char* end = NULL;
    long ticks = strtol(value, &end, 10);
    if (end == value || *end != '\0' || ticks <= 0) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: --ticks invalid '%s' (expected > 0)", value);
        return false;
    }
    platform_headless_set_max_ticks((int)ticks);
    LOGC(LOGCAT(DBG_CMD), LOG_LVL_INFO, "engine_debug_args: max ticks=%ld", ticks);
    return true;
}

static bool handle_seconds_arg(const char* value)
{
    if (!value || !*value) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: --seconds requires numeric value");
        return false;
    }

    char* end = NULL;
    double seconds = strtod(value, &end);
    if (end == value || *end != '\0' || seconds <= 0.0) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: --seconds invalid '%s' (expected > 0)", value);
        return false;
    }

    const double hz = 60.0;
    long ticks = (long)llround(seconds * hz);
    if (ticks <= 0) ticks = 1;

    platform_headless_set_max_ticks((int)ticks);
    LOGC(LOGCAT(DBG_CMD), LOG_LVL_INFO,
         "engine_debug_args: --seconds %.3f -> max ticks=%ld (60Hz)", seconds, ticks);
    return true;
}

static bool handle_set_work_dir_arg(const char* value)
{
    if (!value || !*value) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: --set-work-dir requires path");
        return false;
    }
    LOGC(LOGCAT(DBG_CMD), LOG_LVL_INFO,
         "engine_debug_args: --set-work-dir '%s' already handled during early init", value);
    return true;
}

static void apply_pending_debug_commands(engine_phase_t phase, void* data)
{
    (void)phase;
    (void)data;
    for (int i = 0; i < s_pending_cmd_count; ++i) {
        debug_command(s_pending_cmds[i]);
    }
    s_pending_cmd_count = 0;
}

static void register_all_args(void)
{
    engine_arg_register("cmd", handle_cmd_arg);
    engine_arg_register("custom-tmx", handle_custom_tmx_arg);
    engine_arg_register("seed", handle_seed_arg);
    engine_arg_register("debug-level", handle_debug_level_arg);
    engine_arg_register("debug-categories-off", handle_debug_categories_off_arg);
    engine_arg_register("debug-categories-on", handle_debug_categories_on_arg);
#if !defined(BACKEND_HEADLESS)
    engine_arg_register("input-record", handle_input_record_arg);
#endif
    engine_arg_register("input-replay", handle_input_replay_arg);
    engine_arg_register("ticks", handle_ticks_arg);
    engine_arg_register("seconds", handle_seconds_arg);
    engine_arg_register("set-work-dir", handle_set_work_dir_arg);
}

static void parse_engine_argv(int argc, char** argv)
{
    for (int i = 1; i < argc; ++i) {
        const char* arg = argv[i];
        if (!arg) continue;

        const char* key = NULL;
        int value_start = i + 1;
        if (strcmp(arg, "--") == 0) {
            if (i + 1 >= argc) continue;
            key = argv[i + 1];
            value_start = i + 2;
            if (has_dashdash_prefix(key)) key += 2;
            if (!key || !*key) continue;
        } else {
            if (!is_cli_key_token(arg) || strlen(arg) <= 2) continue;
            key = arg + 2;
            value_start = i + 1;
        }

        char value[ENGINE_ARG_MAX_VALUE] = {0};

        int j = value_start;
        while (j < argc && !has_dashdash_prefix(argv[j])) {
            append_token(value, sizeof(value), argv[j]);
            ++j;
        }
        trim_in_place(value);

        bool handled = false;
        for (int r = 0; r < s_registry_count; ++r) {
            if (strcmp(s_registry[r].key, key) != 0) continue;
            s_registry[r].fn(value);
            handled = true;
            break;
        }

        if (!handled) {
            LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_debug_args: unknown arg '--%s'", key);
        }

        i = j - 1;
    }
}

void engine_debug_args_init(int argc, char** argv)
{
    s_registry_count = 0;
    s_pending_cmd_count = 0;
    s_pending_debug_level[0] = '\0';
    s_has_pending_debug_level = false;
    s_pending_debug_cat_off[0] = '\0';
    s_pending_debug_cat_on[0] = '\0';
    s_seed_override[0] = '\0';
    register_all_args();
    parse_engine_argv(argc, argv);
    apply_pending_logger_args();
    engine_phase_register(ENGINE_PHASE_DEBUG_ARGS, 0, apply_pending_debug_commands, NULL, "engine_debug_args_apply_cmd");
}

const char* engine_debug_args_seed_override(void)
{
    return s_seed_override[0] ? s_seed_override : NULL;
}

#endif /* DEBUG_BUILD */
