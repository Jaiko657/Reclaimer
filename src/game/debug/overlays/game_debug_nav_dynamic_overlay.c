#include "game/debug/overlays/game_debug_nav_dynamic_overlay.h"
#include "game/services/navigation/nav_dynamic_occupancy.h"

#include "engine/core/gfx/gfx.h"
#include "engine/renderer/renderer_internal.h"

#if DEBUG_BUILD

static bool g_show_nav_dynamic_overlay = false;

void game_debug_nav_dynamic_overlay_set(bool v) { g_show_nav_dynamic_overlay = v; }
bool game_debug_nav_dynamic_overlay_get(void)   { return g_show_nav_dynamic_overlay; }

typedef struct {
    const gfx_rect* clip;
} draw_ctx_t;

static void draw_tile_cb(float wx, float wy, int subtile_px,
                         uint8_t in_room_mask, uint16_t occupancy_count,
                         void* user)
{
    if (!in_room_mask && occupancy_count == 0) return;

    draw_ctx_t* ctx = (draw_ctx_t*)user;
    gfx_rect r = { wx, wy, (float)subtile_px, (float)subtile_px };
    if (!rects_intersect(r, *ctx->clip)) return;

    gfx_color color;
    if (occupancy_count > 0) {
        color = GFX_COLOR(255, 60, 0, 160);
    } else {
        color = GFX_COLOR(0, 200, 80, 40);
    }
    gfx_draw_rect(r, color);
}

void game_overlay_nav_dynamic_overlay(const render_view_t* view, void* data)
{
    (void)data;
    if (!g_show_nav_dynamic_overlay || !view) return;

    draw_ctx_t ctx = { .clip = &view->padded_view };
    nav_dynamic_occupancy_debug_iterate(draw_tile_cb, &ctx);
}

#else

void game_debug_nav_dynamic_overlay_set(bool v) { (void)v; }
bool game_debug_nav_dynamic_overlay_get(void)   { return false; }

#endif
