#include "engine/renderer/renderer.h"
#include "engine/renderer/renderer_internal.h"
#include "engine/world/world_query.h"
#include "engine/world/world_areas.h"
#include "engine/services/visibility/visibility.h"
#include "engine/services/room_entity_map/room_entity_map.h"
#include "engine/ecs/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/core/time/time.h"

#include <math.h>
#include <stdio.h>

#if DEBUG_BUILD

static bool g_draw_ecs_colliders    = false;
static bool g_draw_phys_colliders   = false;
static bool g_draw_static_colliders = false;
static bool g_draw_areas            = false;
static bool g_draw_triggers         = false;
static bool g_show_fps              = false;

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

void draw_debug_collision_overlays(const render_view_t* view)
{
    if (!g_draw_ecs_colliders && !g_draw_phys_colliders && !g_draw_static_colliders) return;
    gfx_color ecs_hidden_color = GFX_BLACK;
    gfx_color ecs_visible_color = GFX_RED;
    gfx_color phys_color   = GFX_BLUE;
    gfx_color static_color = GFX_WHITE;

    if (g_draw_static_colliders) {
        draw_static_colliders(view, static_color);
        draw_dynamic_colliders(view, static_color);
    }

    if (g_draw_ecs_colliders || g_draw_phys_colliders) {
        // First pass: draw all ECS colliders in black (not rendered)
        if (g_draw_ecs_colliders) {
            for (int e = 0; e < ECS_MAX_ENTITIES; ++e) {
                if (!ecs_alive_idx(e)) continue;
                if ((ecs_mask[e] & (CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL))) != (CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL))) continue;
                gfx_rect bounds = collider_bounds_at(cmp_pos[e].x, cmp_pos[e].y, cmp_col[e].hx, cmp_col[e].hy);
                draw_collider_outline(bounds, &view->padded_view, ecs_hidden_color);
            }
        }

        // Second pass: draw colliders of entities in visible rooms (via room_entity_map)
        if (g_draw_ecs_colliders) {
            const world_areas_t* areas = world_areas_get();
            if (areas) {
                for (int ri = 0; ri < areas->room_count; ++ri) {
                    int room_id = areas->rooms[ri].id;
                    if (visibility_get_room_alpha(room_id) <= 0.0f) continue;

                    const room_entity_list_t* list = room_entity_map_get(room_id);
                    if (!list) continue;

                    for (int i = 0; i < list->count; ++i) {
                        int e = list->entity_idx[i];
                        if (!ecs_alive_idx(e)) continue;
                        if (!(ecs_mask[e] & CMP_MASK(CMP_COL))) continue;

                        gfx_rect bounds = collider_bounds_at(
                            cmp_pos[e].x, cmp_pos[e].y,
                            cmp_col[e].hx, cmp_col[e].hy);
                        draw_collider_outline(bounds, &view->padded_view, ecs_visible_color);
                    }
                }
            }
        }

        // Physics colliders (separate from visibility)
        if (g_draw_phys_colliders) {
            for (int e = 0; e < ECS_MAX_ENTITIES; ++e) {
                if (!ecs_alive_idx(e)) continue;
                if ((ecs_mask[e] & (CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL))) != (CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL))) continue;
                if (!(ecs_mask[e] & CMP_MASK(CMP_PHYS_BODY)) || !cmp_phys_body[e].created) continue;
                gfx_rect bounds = collider_bounds_at(cmp_pos[e].x, cmp_pos[e].y, cmp_col[e].hx, cmp_col[e].hy);
                draw_collider_outline(bounds, &view->padded_view, phys_color);
            }
        }
    }
}

void draw_debug_areas_overlay(const render_view_t* view)
{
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

            gfx_vec2 center_world  = (gfx_vec2){ r->x + r->w * 0.5f, r->y + r->h * 0.5f };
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

        gfx_vec2 center_world  = (gfx_vec2){ d->rect_x + d->rect_w * 0.5f, d->rect_y + d->rect_h * 0.5f };
        gfx_vec2 center_screen = gfx_world_to_screen(center_world, &view->cam);
        char label[24];
        snprintf(label, sizeof(label), "%d<->%d", d->room_a, d->room_b);
        int fs = 12;
        int tw = gfx_measure_text(label, fs);
        gfx_draw_text(label, (int)center_screen.x - tw / 2, (int)center_screen.y - fs / 2, fs, door_color);
    }
}

void draw_debug_trigger_overlays(const render_view_t* view)
{
    if (!g_draw_triggers) return;
    for (int e = 0; e < ECS_MAX_ENTITIES; ++e) {
        if (!ecs_alive_idx(e)) continue;
        if ((ecs_mask[e] & (CMP_MASK(CMP_POS) | CMP_MASK(CMP_TRIGGER))) != (CMP_MASK(CMP_POS) | CMP_MASK(CMP_TRIGGER))) continue;
        float hx = (ecs_mask[e] & CMP_MASK(CMP_COL)) ? cmp_col[e].hx : 0.0f;
        float hy = (ecs_mask[e] & CMP_MASK(CMP_COL)) ? cmp_col[e].hy : 0.0f;
        float pad = cmp_trigger[e].pad;
        gfx_rect bounds = (gfx_rect){
            .x = cmp_pos[e].x - hx - pad,
            .y = cmp_pos[e].y - hy - pad,
            .w = 2.f * hx + 2.f * pad,
            .h = 2.f * hy + 2.f * pad
        };
        if (!rects_intersect(bounds, view->padded_view)) continue;
        gfx_draw_rect_lines(bounds, GFX_GREEN);
    }
}

void renderer_debug_draw_ui(const render_view_t* view)
{
    (void)view;
    if (!g_show_fps) return;

    int fps   = time_fps();
    float ms  = time_frame_dt() * 1000.0f;
    char buf[64];
    snprintf(buf, sizeof(buf), "FPS: %d | %.2f ms", fps, ms);

    int fs = 18;
    int tw = gfx_measure_text(buf, fs);
    int x  = gfx_screen_width() - tw - 8;
    int y  = 6;

    gfx_draw_rect((gfx_rect){
        .x = (float)(x - 8),
        .y = (float)(y - 4),
        .w = (float)(tw + 16),
        .h = (float)(fs + 8)
    }, GFX_COLOR(0, 0, 0, 160));
    gfx_draw_text(buf, x, y, fs, GFX_RAYWHITE);
}

#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/services/toast/toast.h"

void renderer_set_ecs_colliders(bool v)    { g_draw_ecs_colliders = v; }
bool renderer_get_ecs_colliders(void)      { return g_draw_ecs_colliders; }
void renderer_set_phys_colliders(bool v)   { g_draw_phys_colliders = v; }
bool renderer_get_phys_colliders(void)     { return g_draw_phys_colliders; }
void renderer_set_static_colliders(bool v) { g_draw_static_colliders = v; }
bool renderer_get_static_colliders(void)   { return g_draw_static_colliders; }
void renderer_set_areas(bool v)            { g_draw_areas = v; }
bool renderer_get_areas(void)              { return g_draw_areas; }
void renderer_set_triggers(bool v)         { g_draw_triggers = v; }
bool renderer_get_triggers(void)           { return g_draw_triggers; }
void renderer_set_fps_overlay(bool v)      { g_show_fps = v; }
bool renderer_get_fps_overlay(void)        { return g_show_fps; }

static void handle_set_show_fps(const char* args)
{
    int v = 0; sscanf(args, "%d", &v);
    g_show_fps = v != 0;
}
static void handle_get_show_fps(const char* args)
{
    (void)args;
    printf("show_fps: %s\n", g_show_fps ? "true" : "false");
}

static void handle_set_show_ecs_colliders(const char* args)
{
    int v = 0; sscanf(args, "%d", &v);
    g_draw_ecs_colliders = v != 0;
}
static void handle_get_show_ecs_colliders(const char* args)
{
    (void)args;
    printf("show_ecs_colliders: %s\n", g_draw_ecs_colliders ? "true" : "false");
}

static void handle_set_show_physics_colliders(const char* args)
{
    int v = 0; sscanf(args, "%d", &v);
    g_draw_phys_colliders = v != 0;
}
static void handle_get_show_physics_colliders(const char* args)
{
    (void)args;
    printf("show_physics_colliders: %s\n", g_draw_phys_colliders ? "true" : "false");
}

static void handle_set_show_static_colliders(const char* args)
{
    int v = 0; sscanf(args, "%d", &v);
    g_draw_static_colliders = v != 0;
}
static void handle_get_show_static_colliders(const char* args)
{
    (void)args;
    printf("show_static_colliders: %s\n", g_draw_static_colliders ? "true" : "false");
}

static void handle_set_show_areas(const char* args)
{
    int v = 0; sscanf(args, "%d", &v);
    g_draw_areas = v != 0;
}
static void handle_get_show_areas(const char* args)
{
    (void)args;
    printf("show_areas: %s\n", g_draw_areas ? "true" : "false");
}

static void handle_set_show_triggers(const char* args)
{
    int v = 0; sscanf(args, "%d", &v);
    g_draw_triggers = v != 0;
}
static void handle_get_show_triggers(const char* args)
{
    (void)args;
    printf("show_triggers: %s\n", g_draw_triggers ? "true" : "false");
}

void debug_command_register_renderer(void)
{
    dbgcmd_register_set("show_fps",               handle_set_show_fps);
    dbgcmd_register_get("show_fps",               handle_get_show_fps);
    dbgcmd_register_set("show_ecs_colliders",     handle_set_show_ecs_colliders);
    dbgcmd_register_get("show_ecs_colliders",     handle_get_show_ecs_colliders);
    dbgcmd_register_set("show_physics_colliders", handle_set_show_physics_colliders);
    dbgcmd_register_get("show_physics_colliders", handle_get_show_physics_colliders);
    dbgcmd_register_set("show_static_colliders",  handle_set_show_static_colliders);
    dbgcmd_register_get("show_static_colliders",  handle_get_show_static_colliders);
    dbgcmd_register_set("show_areas",             handle_set_show_areas);
    dbgcmd_register_get("show_areas",             handle_get_show_areas);
    dbgcmd_register_set("show_triggers",          handle_set_show_triggers);
    dbgcmd_register_get("show_triggers",          handle_get_show_triggers);
}

#else  // !DEBUG_BUILD

// In non-debug builds, these are all no-ops; the public
// toggle/get/set APIs are already inlined as stubs in renderer.h.

void draw_debug_collision_overlays(const render_view_t* view) { (void)view; }
void draw_debug_areas_overlay(const render_view_t* view)      { (void)view; }
void draw_debug_trigger_overlays(const render_view_t* view)   { (void)view; }
void renderer_debug_draw_ui(const render_view_t* view)        { (void)view; }

#endif // DEBUG_BUILD
