#include "game/awareness_indicator/awareness_indicator.h"

#include "game/ecs/ecs_game.h"
#include "game/ecs/helpers/ecs_player_helpers.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/core/asset/asset.h"
#include "engine/core/asset/asset_renderer_internal.h"
#include "engine/core/asset/tex_handle.h"
#include "engine/core/gfx/gfx.h"
#include "engine/ecs/ecs.h"
#include "engine/ecs/ecs_core.h"
#include "engine/renderer/renderer.h"
#include "engine/renderer/renderer_internal.h"
#include "engine/services/camera/camera.h"
#include "engine/core/logger/logger.h"

#include <math.h>
#include <stdint.h>

#define AWARENESS_IMAGE_PATH       "assets/images/props and items x1.png"
#define AWARENESS_MAX_SLOTS        12
#define AWARENESS_UI_SCALE         3.0f
#define AWARENESS_BLUE_LINGER_SEC  4.50f
#define AWARENESS_RAIL_INSET_PX    24.0f

typedef enum {
    SLOT_FREE = 0,
    SLOT_BLUE_SOUND,
    SLOT_RED_MECH,
} awareness_kind_t;

typedef struct {
    awareness_kind_t kind;
    ecs_entity_t     anchor;
    float            ttl_sec; /* used for blue only */
    float            wx;
    float            wy;
    bool             has_pos;
} awareness_slot_t;

static awareness_slot_t g_slots[AWARENESS_MAX_SLOTS];
static uint8_t          g_next_slot;
static tex_handle_t     g_tex = TEX_HANDLE_INVALID;
static bool             g_enabled;

static inline float icon_tile_px(void)
{
    return 32.0f;
}

static inline gfx_rect icon_src_rect(awareness_kind_t kind)
{
    //0 indexed
    const int icons_row = 7;
    const int red_col = 7;
    const int blue_col = 9;
    const float tile_px = icon_tile_px();
    const float row_y = (float)((icons_row) * 32);
    const float col_x = (float)(((kind == SLOT_RED_MECH ? red_col : blue_col)) * 32);
    return (gfx_rect){ col_x, row_y, tile_px, tile_px };
}

static inline gfx_vec2 icon_dot_center_src_px(void)
{
    /* center of the 32x32 tile for rotation */
    return (gfx_vec2){ 15.5f, 13.2069f };
}

static inline bool same_entity(ecs_entity_t a, ecs_entity_t b)
{
    return a.idx == b.idx && a.gen == b.gen;
}

static inline void slot_clear(awareness_slot_t* s)
{
    *s = (awareness_slot_t){0};
    s->kind = SLOT_FREE;
    s->anchor = ecs_null();
}

static void clear_all_slots(void)
{
    for (int i = 0; i < AWARENESS_MAX_SLOTS; ++i) slot_clear(&g_slots[i]);
    g_next_slot = 0;
}

static bool mech_report_still_active(int idx)
{
    if (!ecs_alive_idx(idx)) return false;
    if ((ecs_mask[idx] & CMP_MASK(CMP_AI_ROLE)) == 0 || cmp_ai_role[idx].role != AI_ROLE_MECH) {
        return false;
    }
    if ((ecs_mask[idx] & CMP_MASK(CMP_AI_TASK)) != 0 && cmp_ai_task[idx].type == AI_TASK_MECH_HUNT) {
        return true;
    }
    ai_state_t s = cmp_ai_state[idx].state;
    return s == AI_STATE_SUSPICIOUS || s == AI_STATE_INVESTIGATING || s == AI_STATE_SEARCHING;
}

static void refresh_anchor_pos(awareness_slot_t* s)
{
    int idx = ent_index_checked(s->anchor);
    if (idx < 0 || !ecs_alive_idx(idx) || (ecs_mask[idx] & CMP_MASK(CMP_POS)) == 0) {
        s->has_pos = false;
        return;
    }
    s->wx = cmp_pos[idx].x;
    s->wy = cmp_pos[idx].y;
    s->has_pos = true;
}

static awareness_slot_t* upsert_or_alloc_slot(awareness_kind_t kind, ecs_entity_t anchor)
{
    for (int i = 0; i < AWARENESS_MAX_SLOTS; ++i) {
        if (g_slots[i].kind == kind && same_entity(g_slots[i].anchor, anchor)) {
            return &g_slots[i];
        }
    }

    awareness_slot_t* s = &g_slots[g_next_slot];
    g_next_slot = (uint8_t)((g_next_slot + 1u) % (uint8_t)AWARENESS_MAX_SLOTS);
    slot_clear(s);
    s->kind = kind;
    s->anchor = anchor;
    return s;
}

static void awareness_tick(float dt)
{
    if (!g_enabled) return;
    if (dt < 0.0f) dt = 0.0f;

    for (int i = 0; i < AWARENESS_MAX_SLOTS; ++i) {
        awareness_slot_t* s = &g_slots[i];
        if (s->kind == SLOT_FREE) continue;

        int idx = ent_index_checked(s->anchor);
        if (idx < 0 || !ecs_alive_idx(idx)) {
            slot_clear(s);
            continue;
        }

        if (s->kind == SLOT_BLUE_SOUND) {
            s->ttl_sec -= dt;
            if (s->ttl_sec <= 0.0f) {
                slot_clear(s);
                continue;
            }
        } else if (s->kind == SLOT_RED_MECH) {
            if (!mech_report_still_active(idx)) {
                slot_clear(s);
                continue;
            }
        }

        refresh_anchor_pos(s);
    }
}

SYSTEMS_ADAPT_DT(sys_awareness_indicator_tick_adapt, awareness_tick)

static void reference_world(float* out_wx, float* out_wy)
{
    ecs_entity_t pl = ecs_find_player();
    gfx_vec2 p;
    if (ecs_get_position(pl, &p)) {
        *out_wx = p.x;
        *out_wy = p.y;
        return;
    }
    camera_view_t cv = camera_get_view();
    *out_wx = cv.center.x;
    *out_wy = cv.center.y;
}

static void rail_intersection_and_dir(const render_view_t* view,
                                      float ref_wx, float ref_wy,
                                      float anchor_wx, float anchor_wy,
                                      float* out_ex, float* out_ey,
                                      float* out_dx, float* out_dy)
{
    const float sw = (float)gfx_screen_width();
    const float sh = (float)gfx_screen_height();
    const float min_x = AWARENESS_RAIL_INSET_PX;
    const float min_y = AWARENESS_RAIL_INSET_PX;
    const float max_x = sw - AWARENESS_RAIL_INSET_PX;
    const float max_y = sh - AWARENESS_RAIL_INSET_PX;

    gfx_vec2 po = gfx_world_to_screen((gfx_vec2){ ref_wx, ref_wy }, &view->cam);
    gfx_vec2 pa = gfx_world_to_screen((gfx_vec2){ anchor_wx, anchor_wy }, &view->cam);

    float dx = pa.x - po.x;
    float dy = pa.y - po.y;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 1.0f) {
        dx = 0.0f;
        dy = -1.0f;
        len = 1.0f;
    }
    dx /= len;
    dy /= len;

    *out_dx = dx;
    *out_dy = dy;

    const float ox = po.x;
    const float oy = po.y;
    const float eps = 0.001f;
    float best_t = 1.0e30f;
    bool found = false;

    if (fabsf(dx) > eps) {
        float t = (min_x - ox) / dx;
        if (t > 0.0f) {
            float y = oy + dy * t;
            if (y >= min_y - eps && y <= max_y + eps) { best_t = t; found = true; }
        }
        t = (max_x - ox) / dx;
        if (t > 0.0f) {
            float y = oy + dy * t;
            if (y >= min_y - eps && y <= max_y + eps && t < best_t) { best_t = t; found = true; }
        }
    }

    if (fabsf(dy) > eps) {
        float t = (min_y - oy) / dy;
        if (t > 0.0f) {
            float x = ox + dx * t;
            if (x >= min_x - eps && x <= max_x + eps && t < best_t) { best_t = t; found = true; }
        }
        t = (max_y - oy) / dy;
        if (t > 0.0f) {
            float x = ox + dx * t;
            if (x >= min_x - eps && x <= max_x + eps && t < best_t) { best_t = t; found = true; }
        }
    }

    if (!found) {
        *out_ex = clampf(ox, min_x, max_x);
        *out_ey = clampf(oy, min_y, max_y);
        return;
    }

    *out_ex = ox + dx * best_t;
    *out_ey = oy + dy * best_t;
}

static bool target_inside_rail(const render_view_t* view, float anchor_wx, float anchor_wy)
{
    const float min_x = AWARENESS_RAIL_INSET_PX;
    const float min_y = AWARENESS_RAIL_INSET_PX;
    const float max_x = (float)gfx_screen_width() - AWARENESS_RAIL_INSET_PX;
    const float max_y = (float)gfx_screen_height() - AWARENESS_RAIL_INSET_PX;

    gfx_vec2 pa = gfx_world_to_screen((gfx_vec2){ anchor_wx, anchor_wy }, &view->cam);
    return pa.x >= min_x && pa.x <= max_x && pa.y >= min_y && pa.y <= max_y;
}

static void awareness_ui_layer(const render_view_t* view, void* data)
{
    (void)data;
    if (!view || !g_enabled) return;

    const gfx_texture* tex = asset_lookup_texture(g_tex);
    if (!tex) return;

#if DEBUG_BUILD
    if (awareness_indicator_debug_show_rail_get()) {
        const float inset = AWARENESS_RAIL_INSET_PX;
        gfx_rect rail = {
            inset,
            inset,
            (float)gfx_screen_width() - inset * 2.0f,
            (float)gfx_screen_height() - inset * 2.0f,
        };
        gfx_draw_rect_lines(rail, GFX_RED);
    }
#endif

    const float tile_px = icon_tile_px();
    const float draw_w = tile_px * AWARENESS_UI_SCALE;
    const float draw_h = tile_px * AWARENESS_UI_SCALE;

    float ref_wx = 0.0f, ref_wy = 0.0f;
    reference_world(&ref_wx, &ref_wy);

    for (int i = 0; i < AWARENESS_MAX_SLOTS; ++i) {
        const awareness_slot_t* s = &g_slots[i];
        if (s->kind == SLOT_FREE || !s->has_pos) continue;
        if (target_inside_rail(view, s->wx, s->wy)) continue;

        float ex = 0.0f, ey = 0.0f, dir_x = 0.0f, dir_y = -1.0f;
        rail_intersection_and_dir(view, ref_wx, ref_wy, s->wx, s->wy, &ex, &ey, &dir_x, &dir_y);

        float alpha = 1.0f;
        if (s->kind == SLOT_BLUE_SOUND) {
            alpha = clampf(s->ttl_sec / AWARENESS_BLUE_LINGER_SEC, 0.0f, 1.0f);
            if (alpha <= 0.01f) continue;
        }

        const float kRadToDeg = 180.0f / 3.14159265f;
        const float angle_from_dir_deg = atan2f(dir_y, dir_x) * kRadToDeg;
        const float texture_forward_offset_deg = 90.0f;
        const float arrow_flip_deg = 180.0f; /* Flip icon so arrow points toward reacting entity. */
        float rot_deg = angle_from_dir_deg + texture_forward_offset_deg;
        rot_deg += arrow_flip_deg;

        gfx_vec2 dot_center_src = icon_dot_center_src_px();
        float local_x = (dot_center_src.x - 16.0f) * AWARENESS_UI_SCALE;
        float local_y = (dot_center_src.y - 16.0f) * AWARENESS_UI_SCALE;
        float rot_rad = rot_deg * (3.14159265f / 180.0f);
        float cos_r = cosf(rot_rad);
        float sin_r = sinf(rot_rad);
        float rot_x = local_x * cos_r - local_y * sin_r;
        float rot_y = local_x * sin_r + local_y * cos_r;

        float center_x = ex - rot_x;
        float center_y = ey - rot_y;

        gfx_rect dst = { center_x, center_y, draw_w, draw_h };
        gfx_vec2 origin = { draw_w * 0.5f, draw_h * 0.5f };
        gfx_color tint = GFX_WHITE;
        tint.a = alpha;

        gfx_draw_texture_pro(tex, icon_src_rect(s->kind), dst, origin, rot_deg, tint);

#if DEBUG_BUILD
        if (awareness_indicator_debug_show_rail_get()) {
            gfx_vec2 po = gfx_world_to_screen((gfx_vec2){ ref_wx, ref_wy }, &view->cam);
            gfx_draw_line(po, (gfx_vec2){ ex, ey }, 1.5f, GFX_COLOR(255, 80, 80, 120));
            gfx_draw_rect((gfx_rect){ ex - 2.0f, ey - 2.0f, 4.0f, 4.0f }, GFX_COLOR(255, 255, 0, 255));
        }
#endif
    }
}

void awareness_indicator_init(void)
{
    g_enabled = false;
    clear_all_slots();

    if (asset_texture_valid(g_tex)) {
        asset_release_texture(g_tex);
        g_tex = TEX_HANDLE_INVALID;
    }

    g_tex = asset_acquire_texture(AWARENESS_IMAGE_PATH);
    if (!asset_texture_valid(g_tex)) {
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR,
             "awareness_indicator: failed to load atlas '%s'", AWARENESS_IMAGE_PATH);
        return;
    }
    g_enabled = true;
}

void awareness_indicator_shutdown(void)
{
    g_enabled = false;
    clear_all_slots();

    if (asset_texture_valid(g_tex)) {
        asset_release_texture(g_tex);
    }
    g_tex = TEX_HANDLE_INVALID;
}

void awareness_indicator_push_sound_heard(ecs_entity_t hearer)
{
    if (!g_enabled) return;

    int idx = ent_index_checked(hearer);
    if (idx < 0 || !ecs_alive_idx(idx)) return;

    awareness_slot_t* s = upsert_or_alloc_slot(SLOT_BLUE_SOUND, hearer);
    s->ttl_sec = AWARENESS_BLUE_LINGER_SEC;
    refresh_anchor_pos(s);
}

void awareness_indicator_push_mech_report(ecs_entity_t mech)
{
    if (!g_enabled) return;

    int idx = ent_index_checked(mech);
    if (idx < 0 || !ecs_alive_idx(idx)) return;

    awareness_slot_t* s = upsert_or_alloc_slot(SLOT_RED_MECH, mech);
    s->ttl_sec = 0.0f;
    refresh_anchor_pos(s);
}

void awareness_indicator_register_ui_layer(void)
{
    renderer_ui_register_layer(awareness_ui_layer, NULL, 20);
}
