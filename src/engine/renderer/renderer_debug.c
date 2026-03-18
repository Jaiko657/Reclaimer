#include "engine/renderer/renderer.h"
#include "engine/renderer/renderer_internal.h"
#include "engine/world/world_query.h"
#include "engine/world/world_areas.h"
#include "engine/services/visibility/visibility.h"
#include "engine/services/room_entity_map/room_entity_map.h"
#include "engine/services/room_graph/room_graph.h"
#include "engine/ecs/core/ecs_core.h"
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
static bool g_draw_room_graph       = false;
static bool g_draw_nav_cost_grid    = false;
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
            char label[16];
            snprintf(label, sizeof(label), "room %d", room->id);
            int fs = 12;
            int tw = gfx_measure_text(label, fs);
            gfx_draw_text(label, (int)center_world.x - tw / 2, (int)center_world.y - fs / 2, fs, room_color);
        }
    }

    for (int di = 0; di < areas->door_count; ++di) {
        const area_door_t* d = &areas->doors[di];
        gfx_rect rect = { d->rect_x, d->rect_y, d->rect_w, d->rect_h };
        if (!rects_intersect(rect, view->padded_view)) continue;
        gfx_draw_rect_lines(rect, door_color);

        gfx_vec2 center_world  = (gfx_vec2){ d->rect_x + d->rect_w * 0.5f, d->rect_y + d->rect_h * 0.5f };
        char label[24];
        snprintf(label, sizeof(label), "%d<->%d", d->room_a, d->room_b);
        int fs = 12;
        int tw = gfx_measure_text(label, fs);
        gfx_draw_text(label, (int)center_world.x - tw / 2, (int)center_world.y - fs / 2, fs, door_color);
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

void draw_debug_room_graph_overlay(const render_view_t* view)
{
    if (!g_draw_room_graph || !room_graph_ready()) return;

    gfx_color edge_color = GFX_COLOR(100, 255, 100, 200);
    gfx_color node_color = GFX_COLOR(100, 255, 100, 255);

    int count = room_graph_node_count();
    for (int i = 0; i < count; ++i) {
        int room_id = -1;
        float cx = 0, cy = 0;
        room_graph_node_info(i, &room_id, &cx, &cy);

        // Draw edges (only once per pair: when room_id < neighbor_id)
        int ec = room_graph_node_edge_count(i);
        for (int e = 0; e < ec; ++e) {
            int neighbor_id = -1, conn_id = -1;
            float ncx = 0, ncy = 0;
            room_graph_node_edge(i, e, &neighbor_id, &conn_id, &ncx, &ncy);

            if (room_id >= neighbor_id) continue;

            // Approximate line with small rects along the path
            float dx = ncx - cx;
            float dy = ncy - cy;
            float len = sqrtf(dx * dx + dy * dy);
            if (len < 1.0f) continue;

            int segments = (int)(len / 4.0f);
            if (segments < 1) segments = 1;
            if (segments > 64) segments = 64;
            for (int s = 0; s < segments; ++s) {
                float t = (float)s / (float)segments;
                float px = cx + dx * t;
                float py = cy + dy * t;
                gfx_rect dot = { px - 1.0f, py - 1.0f, 2.0f, 2.0f };
                if (rects_intersect(dot, view->padded_view))
                    gfx_draw_rect(dot, edge_color);
            }

            // Connector ID label at midpoint
            float mx = (cx + ncx) * 0.5f;
            float my = (cy + ncy) * 0.5f;
            char label[16];
            snprintf(label, sizeof(label), "d%d", conn_id);
            int fs = 10;
            int tw = gfx_measure_text(label, fs);
            gfx_draw_text(label, (int)mx - tw / 2, (int)my - fs / 2, fs, edge_color);
        }

        // Node label with background
        char label[16];
        snprintf(label, sizeof(label), "[%d]", room_id);
        int fs = 12;
        int tw = gfx_measure_text(label, fs);
        gfx_draw_rect((gfx_rect){
            .x = cx - (float)(tw / 2) - 2.0f,
            .y = cy - (float)(fs / 2) - 1.0f,
            .w = (float)(tw + 4),
            .h = (float)(fs + 2)
        }, GFX_COLOR(0, 0, 0, 140));
        gfx_draw_text(label, (int)cx - tw / 2, (int)cy - fs / 2, fs, node_color);
    }
}

void draw_debug_nav_cost_overlay(const render_view_t* view)
{
    if (!g_draw_nav_cost_grid) return;

    // Forward declare to access the cost grid
    extern uint8_t nav_get_cost_at_world_point(float wx, float wy);

    int tiles_w = 0, tiles_h = 0;
    if (!world_size_tiles(&tiles_w, &tiles_h)) return;
    int tile_px = world_tile_size();
    int subtile_px = world_subtile_size();
    if (tiles_w <= 0 || tiles_h <= 0 || tile_px <= 0 || subtile_px <= 0) return;

    int subtiles_per_tile = tile_px / subtile_px;
    if (subtiles_per_tile <= 0) return;

    // Iterate all subtiles and draw those with cost >= 2
    gfx_color cost2_color = GFX_COLOR(255, 100, 100, 100);  // Reddish, semi-transparent (room borders)
    gfx_color cost5_color = GFX_COLOR(255, 0, 0, 150);      // Bright red, opaque (door edges)
    int grid_w = tiles_w * subtiles_per_tile;
    int grid_h = tiles_h * subtiles_per_tile;

    for (int sy = 0; sy < grid_h; ++sy) {
        for (int sx = 0; sx < grid_w; ++sx) {
            float world_x = (float)(sx * subtile_px) + (float)subtile_px * 0.5f;
            float world_y = (float)(sy * subtile_px) + (float)subtile_px * 0.5f;
            uint8_t cost = nav_get_cost_at_world_point(world_x, world_y);

            gfx_color color = {0};
            if (cost >= 10) {
                color = cost5_color;  // Door edges in bright red
            } else if (cost == 2) {
                color = cost2_color;  // Room borders in dim red
            } else {
                continue;
            }

            gfx_rect r = {
                (float)(sx * subtile_px),
                (float)(sy * subtile_px),
                (float)subtile_px,
                (float)subtile_px
            };
            if (rects_intersect(r, view->padded_view)) {
                gfx_draw_rect(r, color);
            }
        }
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
void renderer_set_room_graph(bool v)       { g_draw_room_graph = v; }
bool renderer_get_room_graph(void)         { return g_draw_room_graph; }
void renderer_set_nav_cost_grid(bool v)    { g_draw_nav_cost_grid = v; }
bool renderer_get_nav_cost_grid(void)      { return g_draw_nav_cost_grid; }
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
    dbgcmd_replyf("show_fps: %s\n", g_show_fps ? "true" : "false");
}

static void handle_set_show_ecs_colliders(const char* args)
{
    int v = 0; sscanf(args, "%d", &v);
    g_draw_ecs_colliders = v != 0;
}
static void handle_get_show_ecs_colliders(const char* args)
{
    (void)args;
    dbgcmd_replyf("show_ecs_colliders: %s\n", g_draw_ecs_colliders ? "true" : "false");
}

static void handle_set_show_physics_colliders(const char* args)
{
    int v = 0; sscanf(args, "%d", &v);
    g_draw_phys_colliders = v != 0;
}
static void handle_get_show_physics_colliders(const char* args)
{
    (void)args;
    dbgcmd_replyf("show_physics_colliders: %s\n", g_draw_phys_colliders ? "true" : "false");
}

static void handle_set_show_static_colliders(const char* args)
{
    int v = 0; sscanf(args, "%d", &v);
    g_draw_static_colliders = v != 0;
}
static void handle_get_show_static_colliders(const char* args)
{
    (void)args;
    dbgcmd_replyf("show_static_colliders: %s\n", g_draw_static_colliders ? "true" : "false");
}

static void handle_set_show_areas(const char* args)
{
    int v = 0; sscanf(args, "%d", &v);
    g_draw_areas = v != 0;
}
static void handle_get_show_areas(const char* args)
{
    (void)args;
    dbgcmd_replyf("show_areas: %s\n", g_draw_areas ? "true" : "false");
}

static void handle_set_show_triggers(const char* args)
{
    int v = 0; sscanf(args, "%d", &v);
    g_draw_triggers = v != 0;
}
static void handle_get_show_triggers(const char* args)
{
    (void)args;
    dbgcmd_replyf("show_triggers: %s\n", g_draw_triggers ? "true" : "false");
}

static void handle_set_show_room_graph(const char* args)
{
    int v = 0; sscanf(args, "%d", &v);
    g_draw_room_graph = v != 0;
}
static void handle_get_show_room_graph(const char* args)
{
    (void)args;
    dbgcmd_replyf("show_room_graph: %s\n", g_draw_room_graph ? "true" : "false");
}

static void handle_set_show_nav_cost_grid(const char* args)
{
    int v = 0; sscanf(args, "%d", &v);
    g_draw_nav_cost_grid = v != 0;
}
static void handle_get_show_nav_cost_grid(const char* args)
{
    (void)args;
    dbgcmd_replyf("show_nav_cost_grid: %s\n", g_draw_nav_cost_grid ? "true" : "false");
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
    dbgcmd_register_set("show_room_graph",        handle_set_show_room_graph);
    dbgcmd_register_get("show_room_graph",        handle_get_show_room_graph);
    dbgcmd_register_set("show_nav_cost_grid",     handle_set_show_nav_cost_grid);
    dbgcmd_register_get("show_nav_cost_grid",     handle_get_show_nav_cost_grid);
}

#else  // !DEBUG_BUILD

// In non-debug builds, these are all no-ops; the public
// toggle/get/set APIs are already inlined as stubs in renderer.h.

void draw_debug_collision_overlays(const render_view_t* view)  { (void)view; }
void draw_debug_areas_overlay(const render_view_t* view)       { (void)view; }
void draw_debug_trigger_overlays(const render_view_t* view)    { (void)view; }
void draw_debug_room_graph_overlay(const render_view_t* view)  { (void)view; }
void draw_debug_nav_cost_overlay(const render_view_t* view)    { (void)view; }
void renderer_debug_draw_ui(const render_view_t* view)         { (void)view; }

#endif // DEBUG_BUILD
