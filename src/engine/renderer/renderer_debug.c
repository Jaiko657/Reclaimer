#include "engine/renderer/renderer.h"
#include "engine/renderer/renderer_internal.h"
#include "engine/world/world_query.h"
#include "engine/world/world_areas.h"
#include "engine/core/time/time.h"

#include <math.h>
#include <stdio.h>

#if DEBUG_BUILD

#if DEBUG_BUILD
static bool g_draw_ecs_colliders = false;
static bool g_draw_phys_colliders = false;
static bool g_draw_static_colliders = false;
#endif

#if DEBUG_BUILD
static bool g_draw_areas = false;
#endif

#if DEBUG_BUILD
static bool g_draw_triggers = false;
#endif

#if DEBUG_BUILD
static bool g_show_fps = false;
#endif

#if DEBUG_BUILD
bool renderer_toggle_ecs_colliders(void)
{
    g_draw_ecs_colliders = !g_draw_ecs_colliders;
    return g_draw_ecs_colliders;
}

bool renderer_toggle_phys_colliders(void)
{
    g_draw_phys_colliders = !g_draw_phys_colliders;
    return g_draw_phys_colliders;
}

bool renderer_toggle_static_colliders(void)
{
    g_draw_static_colliders = !g_draw_static_colliders;
    return g_draw_static_colliders;
}
#else
bool renderer_toggle_ecs_colliders(void) { return false; }
bool renderer_toggle_phys_colliders(void) { return false; }
bool renderer_toggle_static_colliders(void) { return false; }
#endif

#if DEBUG_BUILD
bool renderer_toggle_areas(void)
{
    g_draw_areas = !g_draw_areas;
    return g_draw_areas;
}
#else
bool renderer_toggle_areas(void) { return false; }
#endif

#if DEBUG_BUILD
bool renderer_toggle_triggers(void)
{
    g_draw_triggers = !g_draw_triggers;
    return g_draw_triggers;
}
#else
bool renderer_toggle_triggers(void) { return false; }
#endif

#if DEBUG_BUILD
bool renderer_toggle_fps_overlay(void)
{
    g_show_fps = !g_show_fps;
    return g_show_fps;
}
#else
bool renderer_toggle_fps_overlay(void) { return false; }
#endif

#endif

#if DEBUG_BUILD
static gfx_rect collider_bounds_at(float x, float y, float hx, float hy)
{
    return (gfx_rect){ .x = x - hx, .y = y - hy, .w = 2.f * hx, .h = 2.f * hy  };
}

static void draw_collider_outline(gfx_rect bounds, const gfx_rect* padded_view, gfx_color color)
{
    if (!rects_intersect(bounds, *padded_view)) return;
    gfx_draw_rect_lines(bounds, color);
}

static void draw_static_colliders(const render_view_t* view, gfx_color color)
{
    int tiles_w = 0, tiles_h = 0;
    if (!world_size_tiles(&tiles_w, &tiles_h)) return;
    int tile_px = world_tile_size();
    int subtile_px = world_subtile_size();
    if (tiles_w <= 0 || tiles_h <= 0 || tile_px <= 0 || subtile_px <= 0) return;

    int subtiles_per_tile = tile_px / subtile_px;
    if (subtiles_per_tile <= 0) return;

    for (int ty = 0; ty < tiles_h; ++ty) {
        for (int tx = 0; tx < tiles_w; ++tx) {
            if (world_tile_is_dynamic(tx, ty)) continue;

            gfx_rect tile_rect = { (float)(tx * tile_px), (float)(ty * tile_px), (float)tile_px, (float)tile_px };
            if (!rects_intersect(tile_rect, view->padded_view)) continue;

            uint16_t mask = world_subtile_mask_at(tx, ty);
            if (mask == 0) continue;

            for (int sy = 0; sy < subtiles_per_tile; ++sy) {
                for (int sx = 0; sx < subtiles_per_tile; ++sx) {
                    int bit = sy * subtiles_per_tile + sx;
                    if ((mask & (uint16_t)(1u << bit)) == 0) continue;

                    gfx_rect r = {
                        tile_rect.x + (float)(sx * subtile_px),
                        tile_rect.y + (float)(sy * subtile_px),
                        (float)subtile_px,
                        (float)subtile_px
                    };
                    draw_collider_outline(r, &view->padded_view, color);
                }
            }
        }
    }
}

static void draw_dynamic_colliders(const render_view_t* view, gfx_color color)
{
    int tiles_w = 0, tiles_h = 0;
    if (!world_size_tiles(&tiles_w, &tiles_h)) return;
    int tile_px = world_tile_size();
    int subtile_px = world_subtile_size();
    if (tiles_w <= 0 || tiles_h <= 0 || tile_px <= 0 || subtile_px <= 0) return;

    int subtiles_per_tile = tile_px / subtile_px;
    if (subtiles_per_tile <= 0) return;

    for (int ty = 0; ty < tiles_h; ++ty) {
        for (int tx = 0; tx < tiles_w; ++tx) {
            if (!world_tile_is_dynamic(tx, ty)) continue;

            gfx_rect tile_rect = { (float)(tx * tile_px), (float)(ty * tile_px), (float)tile_px, (float)tile_px };
            if (!rects_intersect(tile_rect, view->padded_view)) continue;

            uint16_t mask = world_subtile_mask_at(tx, ty);
            if (mask == 0) continue;

            for (int sy = 0; sy < subtiles_per_tile; ++sy) {
                for (int sx = 0; sx < subtiles_per_tile; ++sx) {
                    int bit = sy * subtiles_per_tile + sx;
                    if ((mask & (uint16_t)(1u << bit)) == 0) continue;

                    gfx_rect r = {
                        tile_rect.x + (float)(sx * subtile_px),
                        tile_rect.y + (float)(sy * subtile_px),
                        (float)subtile_px,
                        (float)subtile_px
                    };
                    draw_collider_outline(r, &view->padded_view, color);
                }
            }
        }
    }
}
#endif

void draw_debug_collision_overlays(const render_view_t* view)
{
#if DEBUG_BUILD
    if (!g_draw_ecs_colliders && !g_draw_phys_colliders && !g_draw_static_colliders) return;
    gfx_color ecs_color = GFX_RED;
    gfx_color phys_color = GFX_BLUE;
    gfx_color static_color = GFX_WHITE;

    if (g_draw_static_colliders) {
        draw_static_colliders(view, static_color);
        draw_dynamic_colliders(view, static_color);
    }

    if (g_draw_ecs_colliders || g_draw_phys_colliders) {
        for (ecs_collider_iter_t it = ecs_colliders_begin(); ; ) {
            ecs_collider_view_t c;
            if (!ecs_colliders_next(&it, &c)) break;

            if (g_draw_ecs_colliders) {
                gfx_rect bounds = collider_bounds_at(c.ecs_x, c.ecs_y, c.hx, c.hy);
                draw_collider_outline(bounds, &view->padded_view, ecs_color);
            }

            if (g_draw_phys_colliders && c.has_phys) {
                gfx_rect bounds = collider_bounds_at(c.phys_x, c.phys_y, c.hx, c.hy);
                draw_collider_outline(bounds, &view->padded_view, phys_color);
            }
        }
    }
#else
    (void)view;
#endif
}

void draw_debug_areas_overlay(const render_view_t* view)
{
#if DEBUG_BUILD
    if (!g_draw_areas) return;
    const world_areas_t* areas = world_areas_get();
    if (!areas) return;

    gfx_color room_color = GFX_COLOR(0,   200, 255, 180);
    gfx_color door_color = GFX_COLOR(255, 200,   0, 180);

    for (int ri = 0; ri < areas->room_count; ++ri) {
        const area_room_t* room = &areas->rooms[ri];
        for (int rci = 0; rci < room->rect_count; ++rci) {
            const area_rect_t* r = &room->rects[rci];
            gfx_rect rect = { r->x, r->y, r->w, r->h };
            if (!rects_intersect(rect, view->padded_view)) continue;
            gfx_draw_rect_lines(rect, room_color);

            gfx_vec2 center_world = { r->x + r->w * 0.5f, r->y + r->h * 0.5f };
            gfx_vec2 center_screen = gfx_world_to_screen(center_world, &view->cam);
            char label[16];
            snprintf(label, sizeof(label), "room %d", room->id);
            int fs = 12;
            int tw = gfx_measure_text(label, fs);
            gfx_draw_text(label, (int)center_screen.x - tw / 2, (int)center_screen.y - fs / 2, fs, room_color);
        }
    }

    for (int di = 0; di < areas->door_count; ++di) {
        const area_door_t* d = &areas->doors[di];
        gfx_rect rect = { d->rect_x, d->rect_y, d->rect_w, d->rect_h };
        if (!rects_intersect(rect, view->padded_view)) continue;
        gfx_draw_rect_lines(rect, door_color);

        gfx_vec2 center_world = { d->rect_x + d->rect_w * 0.5f, d->rect_y + d->rect_h * 0.5f };
        gfx_vec2 center_screen = gfx_world_to_screen(center_world, &view->cam);
        char label[24];
        snprintf(label, sizeof(label), "%d<->%d", d->room_a, d->room_b);
        int fs = 12;
        int tw = gfx_measure_text(label, fs);
        gfx_draw_text(label, (int)center_screen.x - tw / 2, (int)center_screen.y - fs / 2, fs, door_color);
    }
#else
    (void)view;
#endif
}

void draw_debug_trigger_overlays(const render_view_t* view)
{
#if DEBUG_BUILD
    if (!g_draw_triggers) return;
    for (ecs_trigger_iter_t it = ecs_triggers_begin(); ; ) {
        ecs_trigger_view_t c;
        if (!ecs_triggers_next(&it, &c)) break;

        gfx_rect bounds = (gfx_rect){ .x = c.x - c.hx - c.pad, .y = c.y - c.hy - c.pad, .w = 2.f * c.hx + 2.f * c.pad, .h = 2.f * c.hy + 2.f * c.pad  };
        if (!rects_intersect(bounds, view->padded_view)) continue;
        gfx_draw_rect_lines(bounds, GFX_GREEN);
    }
#else
    (void)view;
#endif
}

void renderer_debug_draw_ui(const render_view_t* view)
{
#if DEBUG_BUILD
    (void)view;
    if (!g_show_fps) return;

    int fps = time_fps();
    float ms = time_frame_dt() * 1000.0f;
    char buf[64];
    snprintf(buf, sizeof(buf), "FPS: %d | %.2f ms", fps, ms);

    int fs = 18;
    int tw = gfx_measure_text(buf, fs);
    int x = (gfx_screen_width() - tw)/2;
    int y = gfx_screen_height() - fs - 6;

    gfx_draw_rect((gfx_rect){ .x = (float)(x - 8), .y = (float)(y - 4), .w = (float)(tw + 16), .h = (float)(fs + 8)  }, GFX_COLOR(0, 0, 0, 160));
    gfx_draw_text(buf, x, y, fs, GFX_RAYWHITE);
#else
    (void)view;
#endif
}
