#include "game/debug/overlays/game_debug_facts_overlay.h"

#include "game/debug/debug_handle_ref.h"
#include "game/ecs/ecs_game.h"

#include "engine/core/gfx/gfx.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/renderer/renderer_internal.h"
#include "game/services/navigation/location_point.h"

#include <stdio.h>

#if DEBUG_BUILD

static bool g_show_facts_overlay = false;
static bool g_has_explicit_target = false;
static ecs_entity_t g_facts_overlay_target = {0};

void game_debug_facts_overlay_set(bool v) { g_show_facts_overlay = v; }
bool game_debug_facts_overlay_get(void) { return g_show_facts_overlay; }

bool game_debug_facts_overlay_set_target(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0 || !ecs_alive_idx(idx) || (ecs_mask[idx] & CMP_MASK(CMP_AI_FACTS)) == 0) {
        return false;
    }
    g_facts_overlay_target = e;
    g_has_explicit_target = true;
    return true;
}

void game_debug_facts_overlay_clear_target(void)
{
    g_facts_overlay_target = ecs_null();
    g_has_explicit_target = false;
}

bool game_debug_facts_overlay_has_explicit_target(void)
{
    return g_has_explicit_target;
}

ecs_entity_t game_debug_facts_overlay_get_target(void)
{
    return g_facts_overlay_target;
}

static int first_entity_with_facts(void)
{
    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        if ((ecs_mask[idx] & (CMP_MASK(CMP_AI_FACTS) | CMP_MASK(CMP_POS)))
            != (CMP_MASK(CMP_AI_FACTS) | CMP_MASK(CMP_POS))) {
            continue;
        }
        return idx;
    }
    return -1;
}

static int facts_overlay_target_idx(void)
{
    if (g_has_explicit_target) {
        int idx = ent_index_checked(g_facts_overlay_target);
        if (idx >= 0 && ecs_alive_idx(idx) && (ecs_mask[idx] & CMP_MASK(CMP_AI_FACTS)) != 0) {
            return idx;
        }
        return -1;
    }
    return first_entity_with_facts();
}

static int facts_room_for_location(const location_point_t* loc)
{
    if (!loc) return -1;
    return (int)location_area_room_for_graph(&loc->area);
}

static void facts_location_label(const location_point_t* loc, char* out, size_t cap)
{
    if (!out || cap == 0) return;
    if (!loc || !loc->has_position) {
        snprintf(out, cap, "<none>");
    } else {
        snprintf(out, cap, "%.0f,%.0f r=%d",
                 loc->x, loc->y, facts_room_for_location(loc));
    }
    out[cap - 1] = '\0';
}

static void draw_line_with_backdrop(const char* text, int x, int y, int fs,
                                    gfx_color fg, gfx_color bg)
{
    int tw = gfx_measure_text(text, fs);
    gfx_rect box = gfx_rect_xywh((float)(x - 3), (float)(y - 2),
                                 (float)(tw + 6), (float)(fs + 4));
    gfx_draw_rect(box, bg);
    gfx_draw_text(text, x, y, fs, fg);
}

void draw_game_debug_facts_overlay(const render_view_t* view)
{
    if (!g_show_facts_overlay || !view) return;

    const int idx = facts_overlay_target_idx();
    if (idx < 0) {
        int fs = 12;
        int x = 16;
        int y = 120;
        draw_line_with_backdrop("FACTS: no live entity with AI_FACTS",
                                x, y, fs,
                                GFX_COLOR(255, 210, 120, 255),
                                GFX_COLOR(0, 0, 0, 170));
        return;
    }

    const cmp_ai_facts_t* facts = &cmp_ai_facts[idx];
    const char* ent_name = "(unnamed)";
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAME)) != 0 && cmp_name[idx].name[0] != '\0') {
        ent_name = cmp_name[idx].name;
    }

    char handle_ref[128];
    char visible_loc[48];
    char last_seen_loc[48];
    char heard_loc[48];
    char last_heard_loc[48];
    char report_loc[48];
    char last_report_loc[48];
    char line0[256];
    char line1[256];
    char line2[256];
    char line3[256];
    char line4[256];

    debug_handle_ref_format(handle_from_index(idx), handle_ref, sizeof(handle_ref));
    facts_location_label(&facts->sight.visible_target_loc, visible_loc, sizeof(visible_loc));
    facts_location_label(&facts->sight.last_seen_loc, last_seen_loc, sizeof(last_seen_loc));
    facts_location_label(&facts->hearing.heard_loc, heard_loc, sizeof(heard_loc));
    facts_location_label(&facts->hearing.last_heard_loc, last_heard_loc, sizeof(last_heard_loc));
    facts_location_label(&facts->report.report_loc, report_loc, sizeof(report_loc));
    facts_location_label(&facts->report.last_report_loc, last_report_loc, sizeof(last_report_loc));

    snprintf(line0, sizeof(line0), "FACTS %s [%u:%u]%s",
             ent_name,
             handle_from_index(idx).idx,
             handle_from_index(idx).gen,
             g_has_explicit_target ? " target=locked" : " target=auto");
    snprintf(line4, sizeof(line4), "%s", handle_ref);
    snprintf(line1, sizeof(line1), "sight now=%d vis=%s last=%s t=%.2fs",
             facts->sight.visible_now ? 1 : 0,
             visible_loc,
             last_seen_loc,
             facts->sight.time_since_last_seen_sec);
    snprintf(line2, sizeof(line2), "hearing now=%d heard=%s last=%s t=%.2fs",
             facts->hearing.heard_now ? 1 : 0,
             heard_loc,
             last_heard_loc,
             facts->hearing.time_since_last_heard_sec);
    snprintf(line3, sizeof(line3), "report now=%d loc=%s last=%s t=%.2fs",
             facts->report.reported_now ? 1 : 0,
             report_loc,
             last_report_loc,
             facts->report.time_since_last_report_sec);

    int fs = 11;
    int x = 16;
    int y = 120;
    gfx_color fg = GFX_COLOR(240, 250, 255, 255);
    gfx_color bg = GFX_COLOR(0, 0, 0, 170);
    gfx_color marker = GFX_COLOR(255, 235, 120, 240);
    draw_line_with_backdrop(line0, x, y, fs, marker, bg);
    draw_line_with_backdrop(line1, x, y + 14, fs, fg, bg);
    draw_line_with_backdrop(line2, x, y + 28, fs, fg, bg);
    draw_line_with_backdrop(line3, x, y + 42, fs, fg, bg);
    draw_line_with_backdrop(line4, x, y + 56, fs, GFX_COLOR(180, 180, 180, 255), bg);
}

void game_overlay_facts_overlay(const render_view_t* view, void* data)
{
    (void)data;
    draw_game_debug_facts_overlay(view);
}

#endif // DEBUG_BUILD
