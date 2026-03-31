#include "nav_dynamic_test_stubs.h"

#include "engine/ecs/ecs_engine.h"
#include "engine/ecs/core/ecs_registry.h"
#include "engine/services/room_entity_map/room_entity_map.h"
#include "engine/world/world_areas.h"
#include "game/ecs/ecs_game.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Minimal ECS + world stubs for nav_dynamic_occupancy unit tests. */

ComponentMask ecs_mask[ECS_MAX_ENTITIES];
uint32_t ecs_gen[ECS_MAX_ENTITIES];
cmp_position_t cmp_pos[ECS_MAX_ENTITIES];
cmp_collider_t cmp_col[ECS_MAX_ENTITIES];
cmp_phys_body_t cmp_phys_body[ECS_MAX_ENTITIES];
cmp_role_t cmp_role[ECS_MAX_ENTITIES];

ecs_component_t CMP_POS = 0;
ecs_component_t CMP_COL = 1;
ecs_component_t CMP_PHYS_BODY = 2;
ecs_component_t CMP_ROLE = 3;

bool ecs_alive_idx(int i)
{
    if (i < 0 || i >= ECS_MAX_ENTITIES) return false;
    return ecs_gen[i] != 0;
}

static int g_tiles_w = 4;
static int g_tiles_h = 1;
static bool g_world_geom_ok = true;
static uint32_t g_map_gen = 0;

static bool g_areas_ready = true;
static area_room_t g_rooms[WORLD_AREAS_MAX_ROOMS];
static bool g_room_valid[WORLD_AREAS_MAX_ROOMS];

static room_entity_list_t g_room_lists[WORLD_AREAS_MAX_ROOMS];

static bool g_has_door = false;
static float g_door_x = 0.0f;
static float g_door_y = 0.0f;
static area_door_t g_door;

void nav_dynamic_test_stub_reset(void)
{
    memset(ecs_mask, 0, sizeof(ecs_mask));
    memset(ecs_gen, 0, sizeof(ecs_gen));
    memset(cmp_pos, 0, sizeof(cmp_pos));
    memset(cmp_col, 0, sizeof(cmp_col));
    memset(cmp_phys_body, 0, sizeof(cmp_phys_body));
    memset(cmp_role, 0, sizeof(cmp_role));

    g_tiles_w = 4;
    g_tiles_h = 1;
    g_world_geom_ok = true;
    g_map_gen = 0;

    g_areas_ready = true;
    memset(g_rooms, 0, sizeof(g_rooms));
    memset(g_room_valid, 0, sizeof(g_room_valid));

    for (int i = 0; i < WORLD_AREAS_MAX_ROOMS; ++i) {
        g_room_lists[i].count = 0;
    }

    g_has_door = false;

    nav_dynamic_test_stub_setup_default_rooms();
}

void nav_dynamic_test_stub_set_world_tiles(int tiles_w, int tiles_h, bool geometry_ok)
{
    g_tiles_w = tiles_w;
    g_tiles_h = tiles_h;
    g_world_geom_ok = geometry_ok;
}

void nav_dynamic_test_stub_set_world_gen(uint32_t gen)
{
    g_map_gen = gen;
}

void nav_dynamic_test_stub_set_areas_ready(bool ready)
{
    g_areas_ready = ready;
}

void nav_dynamic_test_stub_set_room_geometry(int room_id, const area_rect_t* rects, int rect_count)
{
    if (room_id < 0 || room_id >= WORLD_AREAS_MAX_ROOMS) return;
    memset(&g_rooms[room_id], 0, sizeof(g_rooms[room_id]));
    g_rooms[room_id].id = (room_id_t)room_id;
    if (!rects || rect_count <= 0) {
        g_room_valid[room_id] = false;
        return;
    }
    int n = rect_count;
    if (n > WORLD_AREAS_MAX_RECTS) n = WORLD_AREAS_MAX_RECTS;
    g_rooms[room_id].rect_count = n;
    memcpy(g_rooms[room_id].rects, rects, (size_t)n * sizeof(area_rect_t));
    g_room_valid[room_id] = true;
}

void nav_dynamic_test_stub_setup_default_rooms(void)
{
    area_rect_t r0 = {0.0f, 0.0f, 64.0f, 32.0f};
    area_rect_t r1 = {64.0f, 0.0f, 64.0f, 32.0f};
    g_tiles_w = 4;
    g_tiles_h = 1;
    nav_dynamic_test_stub_set_room_geometry(0, &r0, 1);
    nav_dynamic_test_stub_set_room_geometry(1, &r1, 1);
}

void nav_dynamic_test_stub_clear_room_entities(void)
{
    for (int i = 0; i < WORLD_AREAS_MAX_ROOMS; ++i) {
        g_room_lists[i].count = 0;
    }
}

void nav_dynamic_test_stub_add_room_entity(int room_id, int entity_idx)
{
    if (room_id < 0 || room_id >= WORLD_AREAS_MAX_ROOMS) return;
    room_entity_list_t* L = &g_room_lists[room_id];
    if (L->count >= ROOM_ENTITY_MAP_SLOTS_PER_ROOM) return;
    L->entity_idx[L->count++] = entity_idx;
}

static int stub_room_id_at(float x, float y)
{
    if (x >= 0.0f && x < 64.0f && y >= 0.0f && y < 32.0f) return 0;
    if (x >= 64.0f && x < 128.0f && y >= 0.0f && y < 32.0f) return 1;
    return -1;
}

void nav_dynamic_test_stub_set_door_at(float x, float y, room_id_t room_a, room_id_t room_b)
{
    g_has_door = true;
    g_door_x = x;
    g_door_y = y;
    g_door.room_a = room_a;
    g_door.room_b = room_b;
    g_door.rect_x = x;
    g_door.rect_y = y;
    g_door.rect_w = 4.0f;
    g_door.rect_h = 4.0f;
}

bool world_areas_ready(void)
{
    return g_areas_ready;
}

const area_room_t* world_areas_room_by_id(room_id_t room_id)
{
    if (room_id < 0 || room_id >= WORLD_AREAS_MAX_ROOMS) return NULL;
    if (!g_room_valid[(int)room_id]) return NULL;
    return &g_rooms[(int)room_id];
}

bool world_areas_nav_scoped_room_allows(int nav_room_id, int nav_exit_room_id, int room_id)
{
    if (nav_room_id < 0) return true;
    if (room_id < 0) return true;
    if (room_id == nav_room_id) return true;
    if (nav_exit_room_id >= 0 && room_id == nav_exit_room_id) return true;
    return false;
}

int world_areas_room_id_for_nav_walk(float wx, float wy)
{
    return stub_room_id_at(wx, wy);
}

const area_door_t* world_areas_door_at_point(float x, float y)
{
    if (!g_has_door) return NULL;
    if (fabsf(x - g_door_x) < 8.0f && fabsf(y - g_door_y) < 8.0f) return &g_door;
    return NULL;
}

world_areas_point_kind_t world_areas_room_at_point(float x, float y, room_id_t* out_rid)
{
    if (out_rid) *out_rid = ROOM_ID_INVALID;
    const area_door_t* d = world_areas_door_at_point(x, y);
    if (d) {
        if (out_rid) *out_rid = d->room_a;
        return WORLD_AREAS_POINT_IN_DOOR;
    }
    int rid = stub_room_id_at(x, y);
    if (rid >= 0) {
        if (out_rid) *out_rid = (room_id_t)rid;
        return WORLD_AREAS_POINT_IN_ROOM;
    }
    return WORLD_AREAS_POINT_OUTSIDE;
}

int world_subtile_size(void)
{
    return 8;
}

int world_tile_size(void)
{
    return 32;
}

bool world_size_tiles(int* out_w, int* out_h)
{
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (!g_world_geom_ok || g_tiles_w <= 0 || g_tiles_h <= 0) return false;
    if (out_w) *out_w = g_tiles_w;
    if (out_h) *out_h = g_tiles_h;
    return true;
}

uint32_t world_map_generation(void)
{
    return g_map_gen;
}

const room_entity_list_t* room_entity_map_get(int room_id)
{
    if (room_id < 0 || room_id >= WORLD_AREAS_MAX_ROOMS) return NULL;
    if (g_room_lists[room_id].count <= 0) return NULL;
    return &g_room_lists[room_id];
}
