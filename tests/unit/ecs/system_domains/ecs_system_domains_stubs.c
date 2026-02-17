#include "game/ecs/ecs_game.h"
#include "game/doors/door_registry.h"
#include "engine/core/asset/asset.h"
#include "engine/ecs/ecs_core.h"
#include "engine/ecs/ecs_physics.h"
#include "engine/services/room_graph/room_graph.h"
#include "engine/world/world_areas.h"
#include "engine/world/world_map.h"
#include "engine/world/world_query.h"

#include <string.h>

bool g_world_has_map = true;
int g_world_subtile = 0;
bool g_world_has_los = true;
bool g_world_walkable = true;
int g_world_resolve_axis_calls = 0;
int g_world_resolve_mtv_calls = 0;
uint32_t g_world_map_gen = 1;
uint32_t g_world_collision_gen = 1;
nav_result_t g_nav_stub_result = NAV_RESULT_OK;
nav_path_t g_nav_stub_path;
ecs_entity_t g_player = { UINT32_MAX, 0 };
world_areas_t g_test_areas;
int g_forced_room_at_point = -2;
bool g_force_no_door_at_point = false;

void ecs_system_domains_stub_reset(void)
{
    g_world_has_map = true;
    g_world_subtile = 0;
    g_world_has_los = true;
    g_world_walkable = true;
    g_world_resolve_axis_calls = 0;
    g_world_resolve_mtv_calls = 0;
    g_world_map_gen = 1;
    g_world_collision_gen = 1;
    nav_path_reset(&g_nav_stub_path);
    g_nav_stub_result = NAV_RESULT_OK;
    g_player = ecs_null();
    g_forced_room_at_point = -2;
    g_force_no_door_at_point = false;

    memset(&g_test_areas, 0, sizeof(g_test_areas));
    g_test_areas.room_count = 2;
    g_test_areas.rooms[0].id = 0;
    g_test_areas.rooms[0].bounds_x = 0.0f;
    g_test_areas.rooms[0].bounds_y = 0.0f;
    g_test_areas.rooms[0].bounds_w = 32.0f;
    g_test_areas.rooms[0].bounds_h = 32.0f;
    g_test_areas.rooms[1].id = 1;
    g_test_areas.rooms[1].bounds_x = 32.0f;
    g_test_areas.rooms[1].bounds_y = 0.0f;
    g_test_areas.rooms[1].bounds_w = 32.0f;
    g_test_areas.rooms[1].bounds_h = 32.0f;
    g_test_areas.door_count = 1;
    g_test_areas.doors[0] = (area_door_t){
        .room_a = 0,
        .room_b = 1,
        .rect_x = 28.0f,
        .rect_y = 0.0f,
        .rect_w = 8.0f,
        .rect_h = 32.0f,
    };
}

ecs_entity_t ecs_find_player(void)
{
    return g_player;
}

int world_subtile_size(void)
{
    return g_world_subtile;
}

int world_tile_size(void)
{
    return 32;
}

bool world_size_tiles(int* out_w, int* out_h)
{
    if (out_w) *out_w = 20;
    if (out_h) *out_h = 20;
    return g_world_has_map;
}

uint32_t world_map_generation(void)
{
    return g_world_map_gen;
}

uint32_t world_collision_generation(void)
{
    return g_world_collision_gen;
}

bool world_has_line_of_sight(
    float ax, float ay,
    float bx, float by,
    float max_dist,
    float clear_hx,
    float clear_hy)
{
    (void)ax;
    (void)ay;
    (void)bx;
    (void)by;
    (void)max_dist;
    (void)clear_hx;
    (void)clear_hy;
    return g_world_has_los;
}

bool world_is_walkable_rect_px(float x, float y, float hx, float hy)
{
    (void)x;
    (void)y;
    (void)hx;
    (void)hy;
    return g_world_walkable;
}

bool world_has_map(void)
{
    return g_world_has_map;
}

void nav_path_reset(nav_path_t* path)
{
    if (!path) return;
    memset(path, 0, sizeof(*path));
    path->result = NAV_RESULT_INVALID_QUERY;
}

nav_result_t nav_find_path(const nav_query_t* query, nav_path_t* out_path)
{
    (void)query;
    if (!out_path) return NAV_RESULT_INVALID_QUERY;
    *out_path = g_nav_stub_path;
    out_path->result = g_nav_stub_result;
    return g_nav_stub_result;
}

bool world_resolve_rect_axis_px(float* cx, float* cy, float hx, float hy, bool resolve_x)
{
    (void)cx;
    (void)cy;
    (void)hx;
    (void)hy;
    (void)resolve_x;
    g_world_resolve_axis_calls++;
    return false;
}

bool world_resolve_rect_mtv_px(float* cx, float* cy, float hx, float hy)
{
    (void)cx;
    (void)cy;
    (void)hx;
    (void)hy;
    g_world_resolve_mtv_calls++;
    return false;
}

world_areas_point_kind_t world_areas_room_at_point(float wx, float wy, room_id_t* out_room)
{
    if (out_room) *out_room = ROOM_ID_INVALID;
    if (g_forced_room_at_point != -2) {
        if (out_room) *out_room = (room_id_t)g_forced_room_at_point;
        return WORLD_AREAS_POINT_IN_ROOM;
    }
    if (!g_force_no_door_at_point && wx >= 28.0f && wx < 36.0f)
        return WORLD_AREAS_POINT_IN_DOOR;
    if (out_room) *out_room = wx < 32.0f ? (room_id_t)0 : (room_id_t)1;
    return WORLD_AREAS_POINT_IN_ROOM;
}

int world_areas_room_id_for_nav_walk(float wx, float wy)
{
    room_id_t r = ROOM_ID_INVALID;
    world_areas_point_kind_t k = world_areas_room_at_point(wx, wy, &r);
    if (k == WORLD_AREAS_POINT_IN_ROOM)
        return (int)r;
    return -1;
}

const area_door_t* world_areas_door_at_point(float wx, float wy)
{
    (void)wy;
    if (g_force_no_door_at_point) return NULL;
    if (wx >= 28.0f && wx < 36.0f) return &g_test_areas.doors[0];
    return NULL;
}

location_area_t world_areas_location_at_point(float wx, float wy)
{
    const area_door_t* door = world_areas_door_at_point(wx, wy);
    if (door) {
        return (location_area_t){
            .door = { .type = LOCATION_AREA_TYPE_DOOR,
                      .room_a = door->room_a,
                      .room_b = door->room_b }
        };
    }
    room_id_t room_id = ROOM_ID_INVALID;
    world_areas_room_at_point(wx, wy, &room_id);
    return (location_area_t){
        .room = { .type = LOCATION_AREA_TYPE_ROOM, .room_id = room_id }
    };
}

bool world_areas_room_center(int room_id, float* out_x, float* out_y)
{
    const world_areas_t* areas = world_areas_get();
    if (!areas || !out_x || !out_y) return false;
    for (int i = 0; i < areas->room_count; ++i) {
        if (areas->rooms[i].id != room_id) continue;
        const area_room_t* r = &areas->rooms[i];
        *out_x = r->bounds_x + r->bounds_w * 0.5f;
        *out_y = r->bounds_y + r->bounds_h * 0.5f;
        return true;
    }
    return false;
}

bool room_graph_ready(void)
{
    return true;
}

bool room_graph_get_rooms_within_distance(int source_room_id, int k, room_graph_room_list_t* out)
{
    if (!out || k < 0) return false;
    out->count = 0;

    if (source_room_id == 0 || source_room_id == 1) {
        out->room_ids[out->count++] = source_room_id;
        if (k >= 1) out->room_ids[out->count++] = (source_room_id == 0) ? 1 : 0;
        return true;
    }

    return false;
}

int room_graph_node_count(void)
{
    return 2;
}

void room_graph_node_info(int idx, int* out_room_id, float* out_cx, float* out_cy)
{
    if (out_room_id) *out_room_id = idx;
    if (out_cx) *out_cx = idx == 0 ? 16.0f : 48.0f;
    if (out_cy) *out_cy = 16.0f;
}

bool room_graph_find_route_weighted(int room_a, int room_b,
                                    room_graph_cost_fn cost_fn, void* user,
                                    room_graph_route_t* out)
{
    (void)cost_fn;
    (void)user;
    if (!out) return false;
    if (room_a == room_b) {
        out->count = 1;
        out->steps[0] = (room_graph_step_t){ .room_id = room_a, .connector_id = -1 };
        out->reachable = true;
        return true;
    }
    out->count = 2;
    out->steps[0] = (room_graph_step_t){ .room_id = room_a, .connector_id = -1 };
    out->steps[1] = (room_graph_step_t){ .room_id = room_b, .connector_id = -1 };
    out->reachable = true;
    return true;
}

bool room_graph_find_route(int room_a, int room_b, room_graph_route_t* out)
{
    if (!out) return false;
    if (room_a == room_b) {
        out->count = 1;
        out->steps[0] = (room_graph_step_t){ .room_id = room_a, .connector_id = -1 };
        out->reachable = true;
        return true;
    }
    if ((room_a == 0 && room_b == 1) || (room_a == 1 && room_b == 0)) {
        out->count = 2;
        out->steps[0] = (room_graph_step_t){ .room_id = room_a, .connector_id = -1 };
        out->steps[1] = (room_graph_step_t){ .room_id = room_b, .connector_id = 0 };
        out->reachable = true;
        return true;
    }
    out->count = 0;
    out->reachable = false;
    return false;
}

void door_registry_init(void) {}
void door_registry_shutdown(void) {}
void door_registry_rebuild_connectors(void) {}
void door_registry_add_entity(ecs_entity_t e) { (void)e; }
void door_registry_remove_entity(ecs_entity_t e) { (void)e; }
void door_registry_update_entity(ecs_entity_t e) { (void)e; }

bool door_registry_ready(void) { return false; }
int door_registry_count(void) { return 0; }

uint32_t door_registry_semantic_generation(void) { return 0; }

bool door_registry_get(int connector_id, door_plan_record_t* out)
{
    (void)connector_id;
    if (out) memset(out, 0, sizeof(*out));
    return false;
}

bool door_registry_connector_center(int connector_id, float* out_x, float* out_y)
{
    (void)connector_id;
    if (out_x) *out_x = 32.0f;
    if (out_y) *out_y = 16.0f;
    return true;
}

bool door_registry_connector_room_point(int connector_id, int room_id, float* out_x, float* out_y)
{
    (void)connector_id;
    if (!out_x || !out_y) return false;
    if (room_id == 0) {
        *out_x = 24.0f;
        *out_y = 16.0f;
        return true;
    }
    if (room_id == 1) {
        *out_x = 40.0f;
        *out_y = 16.0f;
        return true;
    }
    return false;
}

const world_areas_t* world_areas_get(void)
{
    return &g_test_areas;
}

tex_handle_t asset_acquire_texture(const char* path)
{
    (void)path;
    tex_handle_t h = { 0, 0 };
    return h;
}

void asset_addref_texture(tex_handle_t h)
{
    (void)h;
}

void asset_release_texture(tex_handle_t h)
{
    (void)h;
}

bool asset_texture_valid(tex_handle_t h)
{
    (void)h;
    return false;
}

const world_map_t* world_get_map(void)
{
    return NULL;
}

bool world_set_tile_gid(int layer_idx, int tx, int ty, uint32_t raw_gid)
{
    (void)layer_idx;
    (void)tx;
    (void)ty;
    (void)raw_gid;
    return false;
}

bool world_tile_anim_disable(int layer_idx, int tx, int ty, bool disable)
{
    (void)layer_idx;
    (void)tx;
    (void)ty;
    (void)disable;
    return false;
}
