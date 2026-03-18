#include "game/debug/overlays/game_debug_ai_sight_overlay.h"

#include "game/ecs/ecs_game.h"

#include "engine/core/gfx/gfx.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/renderer/renderer_internal.h"

#include <math.h>

#if DEBUG_BUILD

static bool g_show_ai_sight_overlay = false;

void game_debug_ai_sight_overlay_set(bool v) { g_show_ai_sight_overlay = v; }
bool game_debug_ai_sight_overlay_get(void) { return g_show_ai_sight_overlay; }

static void facing_to_vector(facing_t dir, float* out_x, float* out_y)
{
    static const float k_diag = 0.7071067811865475f;
    static const float k_dx[] = {
        0.0f,   k_diag, 1.0f,  k_diag,  0.0f,  -k_diag, -1.0f, -k_diag
    };
    static const float k_dy[] = {
        -1.0f, -k_diag, 0.0f,  k_diag,  1.0f,   k_diag,  0.0f, -k_diag
    };

    int idx = (int)dir;
    if (idx < 0 || idx >= (int)(sizeof(k_dx) / sizeof(k_dx[0]))) {
        idx = DIR_EAST;
    }
    if (out_x) *out_x = k_dx[idx];
    if (out_y) *out_y = k_dy[idx];
}

static void draw_fov_cone(const render_view_t* view, int idx, float range, gfx_color color)
{
    float cx = cmp_pos[idx].x;
    float cy = cmp_pos[idx].y;
    gfx_rect bounds = { cx - range, cy - range, range * 2.0f, range * 2.0f };
    if (!rects_intersect(bounds, view->padded_view)) return;

    const float fov = cmp_ai_sight[idx].sight_fov_deg;
    if (fov >= 359.5f || (ecs_mask[idx] & CMP_MASK(CMP_VEL)) == 0) {
        gfx_draw_circle_lines((gfx_vec2){ cx, cy }, range, 2.0f, color);
        return;
    }

    float fx = 0.0f, fy = 0.0f;
    facing_to_vector(cmp_vel[idx].facing.facingDir, &fx, &fy);
    float base_angle = atan2f(fy, fx) * (180.0f / 3.14159265358979323846f);
    float half = fov * 0.5f;
    float start = base_angle - half;
    float end = base_angle + half;

    gfx_draw_arc((gfx_vec2){ cx, cy }, range, start, end, 2.0f, color);

    float a0 = start * (3.14159265358979323846f / 180.0f);
    float a1 = end * (3.14159265358979323846f / 180.0f);
    gfx_vec2 p0 = { cx + cosf(a0) * range, cy + sinf(a0) * range };
    gfx_vec2 p1 = { cx + cosf(a1) * range, cy + sinf(a1) * range };
    gfx_draw_line((gfx_vec2){ cx, cy }, p0, 1.5f, color);
    gfx_draw_line((gfx_vec2){ cx, cy }, p1, 1.5f, color);
}

void draw_game_debug_ai_sight_overlay(const render_view_t* view)
{
    if (!g_show_ai_sight_overlay || !view) return;

    gfx_color idle_color = GFX_COLOR(120, 180, 255, 220);
    gfx_color see_color = GFX_COLOR(120, 255, 140, 240);

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        if ((ecs_mask[idx] & (CMP_MASK(CMP_AI_SIGHT) | CMP_MASK(CMP_POS))) !=
            (CMP_MASK(CMP_AI_SIGHT) | CMP_MASK(CMP_POS))) {
            continue;
        }

        float range = cmp_ai_sight[idx].sight_range;
        if (range <= 0.0f) continue;

        bool can_see = false;
        if (ecs_mask[idx] & CMP_MASK(CMP_AI_FACTS)) {
            can_see = cmp_ai_facts[idx].sight.visible_now;
        }

        gfx_color c = can_see ? see_color : idle_color;
        draw_fov_cone(view, idx, range, c);
    }
}

void game_overlay_ai_sight_overlay(const render_view_t* view, void* data)
{
    (void)data;
    draw_game_debug_ai_sight_overlay(view);
}

#endif // DEBUG_BUILD
