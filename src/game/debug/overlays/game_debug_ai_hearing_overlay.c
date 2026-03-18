#include "game/debug/overlays/game_debug_ai_hearing_overlay.h"

#include "game/ecs/ecs_game.h"

#include "engine/core/gfx/gfx.h"
#include "engine/core/time/time.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/renderer/renderer_internal.h"
#include "engine/world/world_areas.h"

#include <stdlib.h>

#if DEBUG_BUILD

static bool g_show_ai_hearing_overlay = false;

static float* g_door_highlight_timers = NULL;
static int g_door_highlight_count = 0;

enum { HEARING_DOOR_HIGHLIGHT_MS = 1000 };

void game_debug_ai_hearing_overlay_set(bool v) { g_show_ai_hearing_overlay = v; }
bool game_debug_ai_hearing_overlay_get(void) { return g_show_ai_hearing_overlay; }

static void ensure_door_highlight_capacity(void)
{
    const world_areas_t* areas = world_areas_get();
    if (!areas) return;
    if (areas->door_count <= g_door_highlight_count) return;

    int new_count = areas->door_count;
    float* next = (float*)realloc(g_door_highlight_timers, sizeof(float) * (size_t)new_count);
    if (!next) return;

    for (int i = g_door_highlight_count; i < new_count; ++i) {
        next[i] = 0.0f;
    }

    g_door_highlight_timers = next;
    g_door_highlight_count = new_count;
}

void game_debug_ai_hearing_overlay_mark_door(int door_id)
{
    if (!g_show_ai_hearing_overlay) return;
    ensure_door_highlight_capacity();
    if (door_id < 0 || door_id >= g_door_highlight_count) return;
    g_door_highlight_timers[door_id] = (float)HEARING_DOOR_HIGHLIGHT_MS / 1000.0f;
}

static void draw_hearing_radius(const render_view_t* view)
{
    if (!view) return;
    gfx_color ring_color = GFX_COLOR(80, 220, 255, 190);
    gfx_color fill_color = GFX_COLOR(80, 220, 255, 35);

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        if ((ecs_mask[idx] & (CMP_MASK(CMP_AI_HEARING) | CMP_MASK(CMP_POS))) !=
            (CMP_MASK(CMP_AI_HEARING) | CMP_MASK(CMP_POS))) {
            continue;
        }

        float range = cmp_ai_hearing[idx].hearing_range;
        if (range <= 0.0f) continue; // 0 == unlimited; skip to avoid giant circles.

        float cx = cmp_pos[idx].x;
        float cy = cmp_pos[idx].y;
        gfx_rect bounds = { cx - range, cy - range, range * 2.0f, range * 2.0f };
        if (!rects_intersect(bounds, view->padded_view)) continue;

        gfx_draw_circle((gfx_vec2){ cx, cy }, range, fill_color);
        gfx_draw_circle_lines((gfx_vec2){ cx, cy }, range, 2.0f, ring_color);
    }
}

static void draw_door_highlights(const render_view_t* view)
{
    if (!view) return;
    const world_areas_t* areas = world_areas_get();
    if (!areas || !g_door_highlight_timers) return;

    float dt = time_frame_dt();
    if (dt < 0.0f) dt = 0.0f;

    for (int di = 0; di < areas->door_count && di < g_door_highlight_count; ++di) {
        float t = g_door_highlight_timers[di];
        if (t <= 0.0f) continue;
        t -= dt;
        if (t < 0.0f) t = 0.0f;
        g_door_highlight_timers[di] = t;

        float alpha = t / ((float)HEARING_DOOR_HIGHLIGHT_MS / 1000.0f);
        if (alpha <= 0.0f) continue;

        const area_door_t* d = &areas->doors[di];
        gfx_rect rect = { d->rect_x, d->rect_y, d->rect_w, d->rect_h };
        if (!rects_intersect(rect, view->padded_view)) continue;

        gfx_color c = GFX_COLOR(255, 120, 0, (int)(200.0f * alpha));
        gfx_draw_rect_lines(rect, c);
    }
}

void draw_game_debug_ai_hearing_overlay(const render_view_t* view)
{
    if (!g_show_ai_hearing_overlay || !view) return;
    ensure_door_highlight_capacity();
    draw_hearing_radius(view);
    draw_door_highlights(view);
}

void game_overlay_ai_hearing_overlay(const render_view_t* view, void* data)
{
    (void)data;
    draw_game_debug_ai_hearing_overlay(view);
}

#endif // DEBUG_BUILD
