#include "game/debug/overlays/game_debug_nav_plan_overlay.h"

#include "game/ecs/ecs_game.h"

#include "engine/core/gfx/gfx.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/renderer/renderer_internal.h"
#include "engine/world/world_areas.h"

#include <math.h>
#include <stdio.h>

#if DEBUG_BUILD

static bool g_show_nav_plan_overlay;

void game_debug_nav_plan_overlay_set(bool v) { g_show_nav_plan_overlay = v; }
bool game_debug_nav_plan_overlay_get(void) { return g_show_nav_plan_overlay; }

static bool room_center_for_id(int room_id, float* cx, float* cy)
{
    const world_areas_t* areas = world_areas_get();
    if (!areas || !cx || !cy) return false;
    for (int i = 0; i < areas->room_count; ++i) {
        if (areas->rooms[i].id == room_id) {
            const area_room_t* r = &areas->rooms[i];
            *cx = r->bounds_x + r->bounds_w * 0.5f;
            *cy = r->bounds_y + r->bounds_h * 0.5f;
            return true;
        }
    }
    return false;
}

static void draw_dotted_segment(float x0, float y0, float x1, float y1,
                                const gfx_rect* clip, gfx_color color, float step_px)
{
    float dx = x1 - x0;
    float dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 1.0f) return;
    int n = (int)(len / step_px);
    if (n < 1) n = 1;
    if (n > 256) n = 256;
    for (int i = 0; i <= n; i += 2) {
        float t = (float)i / (float)n;
        float px = x0 + dx * t;
        float py = y0 + dy * t;
        gfx_rect dot = { px - 1.5f, py - 1.5f, 3.0f, 3.0f };
        if (rects_intersect(dot, *clip))
            gfx_draw_rect(dot, color);
    }
}

static void draw_crosshair(float x, float y, const gfx_rect* clip, gfx_color color)
{
    const float s = 5.0f;
    gfx_rect h = { x - s, y - 1.0f, 2.0f * s, 2.0f };
    gfx_rect v = { x - 1.0f, y - s, 2.0f, 2.0f * s };
    if (rects_intersect(h, *clip)) gfx_draw_rect(h, color);
    if (rects_intersect(v, *clip)) gfx_draw_rect(v, color);
}

static void draw_nav_intent_path(const cmp_nav_intent_t* nav,
                                 float ex, float ey,
                                 const gfx_rect* clip,
                                 gfx_color color)
{
    if (!nav || nav->path.point_count <= 0) return;

    int start = nav->waypoint_index;
    if (start < 0) start = 0;
    if (start >= nav->path.point_count) return;

    float ax = ex;
    float ay = ey;
    for (int i = start; i < nav->path.point_count; ++i) {
        const nav_point_t p = nav->path.points[i];
        draw_dotted_segment(ax, ay, p.x, p.y, clip, color, 4.0f);
        ax = p.x;
        ay = p.y;
    }
}

void draw_game_debug_nav_plan_overlay(const render_view_t* view)
{
    if (!g_show_nav_plan_overlay || !view) return;

    gfx_color route_color = GFX_COLOR(0, 220, 255, 200);
    gfx_color route_hi_color = GFX_COLOR(120, 255, 255, 255);
    gfx_color seg_line_color = GFX_COLOR(255, 240, 80, 220);
    gfx_color seg_goal_color = GFX_COLOR(255, 255, 0, 255);
    gfx_color nav_path_color = GFX_COLOR(255, 170, 40, 220);

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        if ((ecs_mask[idx] & CMP_MASK(CMP_NAV_PLAN)) == 0) continue;
        if ((ecs_mask[idx] & CMP_MASK(CMP_POS)) == 0) continue;

        const cmp_nav_plan_t* plan = &cmp_nav_plan[idx];
        if (!plan->route_valid || plan->strategic_route.count < 1) continue;

        int hi_room = -1;
        if (plan->strategic_step_index >= 0 && plan->strategic_step_index < plan->strategic_route.count)
            hi_room = plan->strategic_route.steps[plan->strategic_step_index].room_id;

        for (int i = 0; i + 1 < plan->strategic_route.count; ++i) {
            float ax, ay, bx, by;
            if (!room_center_for_id(plan->strategic_route.steps[i].room_id, &ax, &ay)) continue;
            if (!room_center_for_id(plan->strategic_route.steps[i + 1].room_id, &bx, &by)) continue;
            gfx_color c = (plan->strategic_route.steps[i].room_id == hi_room ||
                           plan->strategic_route.steps[i + 1].room_id == hi_room)
                ? route_hi_color : route_color;
            draw_dotted_segment(ax, ay, bx, by, &view->padded_view, c, 5.0f);
        }

        if (plan->segment_goal_active) {
            float ex = cmp_pos[idx].x;
            float ey = cmp_pos[idx].y;
            draw_dotted_segment(ex, ey, plan->segment_goal_x, plan->segment_goal_y,
                                &view->padded_view, seg_line_color, 4.0f);
            draw_crosshair(plan->segment_goal_x, plan->segment_goal_y, &view->padded_view, seg_goal_color);
        }

        if ((ecs_mask[idx] & CMP_MASK(CMP_NAV_INTENT)) != 0) {
            const cmp_nav_intent_t* nav = &cmp_nav_intent[idx];
            draw_nav_intent_path(nav, cmp_pos[idx].x, cmp_pos[idx].y,
                                 &view->padded_view, nav_path_color);

            char buf[48];
            snprintf(buf, sizeof(buf), "A*:%u", (unsigned)nav->astar_rebuilds_last_sec);
            int fs = 11;
            int tw = gfx_measure_text(buf, fs);
            int tx = (int)cmp_pos[idx].x - tw / 2;
            int ty = (int)cmp_pos[idx].y - 28;
            gfx_draw_text(buf, tx, ty, fs, seg_line_color);
        }
    }
}

void game_overlay_nav_plan_overlay(const render_view_t* view, void* data)
{
    (void)data;
    draw_game_debug_nav_plan_overlay(view);
}

#else

void game_debug_nav_plan_overlay_set(bool v) { (void)v; }
bool game_debug_nav_plan_overlay_get(void) { return false; }
void draw_game_debug_nav_plan_overlay(const render_view_t* view) { (void)view; }

#endif
