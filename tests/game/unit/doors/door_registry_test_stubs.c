#include "door_registry_test_stubs.h"

#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "game/ecs/ecs_game.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

/* Must match door_registry.c */
#define DOOR_CONNECTOR_INSET_PX 10.0f

ComponentMask ecs_mask[ECS_MAX_ENTITIES];
uint32_t ecs_gen[ECS_MAX_ENTITIES];

ecs_component_t CMP_DOOR = 10;
ecs_component_t CMP_NAME = 11;
ecs_component_t CMP_POS = 12;

cmp_position_t cmp_pos[ECS_MAX_ENTITIES];
cmp_name_t cmp_name[ECS_MAX_ENTITIES];
cmp_door_t cmp_door[ECS_MAX_ENTITIES];

static world_areas_t g_areas;
static bool g_areas_null;

void door_registry_test_stub_reset(void)
{
    memset(ecs_mask, 0, sizeof(ecs_mask));
    memset(ecs_gen, 0, sizeof(ecs_gen));
    memset(cmp_pos, 0, sizeof(cmp_pos));
    memset(cmp_name, 0, sizeof(cmp_name));
    memset(cmp_door, 0, sizeof(cmp_door));
    memset(&g_areas, 0, sizeof(g_areas));
    g_areas_null = false;
}

void door_registry_test_stub_areas_return_null(bool enable) { g_areas_null = enable; }

void door_registry_test_stub_set_doors(const area_door_t* doors, int door_count)
{
    memset(g_areas.doors, 0, sizeof(g_areas.doors));
    g_areas.door_count = 0;
    if (!doors || door_count <= 0) return;
    if (door_count > WORLD_AREAS_MAX_DOORS) door_count = WORLD_AREAS_MAX_DOORS;
    memcpy(g_areas.doors, doors, (size_t)door_count * sizeof(area_door_t));
    g_areas.door_count = door_count;
}

void door_registry_test_stub_entity_set(
    int idx,
    const char* door_name,
    float px,
    float py,
    bool locked,
    int door_state,
    int primary_anim_total_ms)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    ecs_gen[idx] = 1;
    ecs_mask[idx] = CMP_MASK(CMP_DOOR) | CMP_MASK(CMP_NAME) | CMP_MASK(CMP_POS);
    memset(cmp_name[idx].name, 0, sizeof(cmp_name[idx].name));
    if (door_name) {
        strncpy(cmp_name[idx].name, door_name, sizeof(cmp_name[idx].name) - 1);
    }
    cmp_pos[idx].x = px;
    cmp_pos[idx].y = py;
    memset(&cmp_door[idx], 0, sizeof(cmp_door[idx]));
    cmp_door[idx].locked = locked;
    cmp_door[idx].state = door_state;
    cmp_door[idx].primary_anim_total_ms = primary_anim_total_ms;
}

ecs_entity_t door_registry_test_stub_entity(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return ecs_null();
    return (ecs_entity_t){ .idx = (uint32_t)idx, .gen = ecs_gen[idx] };
}

int ent_index_checked(ecs_entity_t e)
{
    return (e.idx < ECS_MAX_ENTITIES && ecs_gen[e.idx] == e.gen && e.gen != 0) ? (int)e.idx : -1;
}

bool ecs_alive_handle(ecs_entity_t e) { return ent_index_checked(e) >= 0; }

bool ecs_alive_idx(int i) { return i >= 0 && i < ECS_MAX_ENTITIES && ecs_gen[i] != 0; }

ecs_entity_t handle_from_index(int i)
{
    if (i < 0 || i >= ECS_MAX_ENTITIES) return ecs_null();
    return (ecs_entity_t){ .idx = (uint32_t)i, .gen = ecs_gen[i] };
}

const world_areas_t* world_areas_get(void)
{
    if (g_areas_null) return NULL;
    return &g_areas;
}

world_areas_point_kind_t world_areas_room_at_point(float wx, float wy, room_id_t* out_room)
{
    if (out_room) *out_room = ROOM_ID_INVALID;

    for (int i = 0; i < g_areas.door_count && i < WORLD_AREAS_MAX_DOORS; ++i) {
        const area_door_t* d = &g_areas.doors[i];
        float cx = d->rect_x + d->rect_w * 0.5f;
        float y_north = d->rect_y - DOOR_CONNECTOR_INSET_PX;
        float y_south = d->rect_y + d->rect_h + DOOR_CONNECTOR_INSET_PX;
        const float eps = 0.001f;
        if (fabsf(wx - cx) < eps && fabsf(wy - y_north) < eps) {
            if (out_room) *out_room = d->room_a;
            return WORLD_AREAS_POINT_IN_ROOM;
        }
        if (fabsf(wx - cx) < eps && fabsf(wy - y_south) < eps) {
            if (out_room) *out_room = d->room_b;
            return WORLD_AREAS_POINT_IN_ROOM;
        }
    }
    return WORLD_AREAS_POINT_OUTSIDE;
}
