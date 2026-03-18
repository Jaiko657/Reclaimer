#include "engine/services/room_entity_map/room_entity_map.h"

#include <string.h>
#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/world/world_areas.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"

// indexed by room_id
// Since room_ids come from areas (0..31) we use room_id as direct index
static room_entity_list_t g_rooms[WORLD_AREAS_MAX_ROOMS];
static bool g_valid = false;

void room_entity_map_init(void)
{
    memset(g_rooms, 0, sizeof(g_rooms));
    g_valid = false;
}

void room_entity_map_shutdown(void)
{
    memset(g_rooms, 0, sizeof(g_rooms));
    g_valid = false;
}

static void room_entity_map_add(int room_id, int e)
{
    if (room_id < 0 || room_id >= WORLD_AREAS_MAX_ROOMS) return;
    room_entity_list_t* list = &g_rooms[room_id];
    if (list->count >= ROOM_ENTITY_MAP_SLOTS_PER_ROOM) return;
    list->entity_idx[list->count++] = e;
}

void room_entity_map_rebuild(void)
{
    // 1. Clear all lists
    memset(g_rooms, 0, sizeof(g_rooms));
    g_valid = false;

    const world_areas_t* areas = world_areas_get();
    if (!areas || areas->room_count == 0) return;
    g_valid = true;

    // 2. For each entity with CMP_POS:
    for (int e = 0; e < ECS_MAX_ENTITIES; ++e) {
        if (!ecs_alive_idx(e)) continue;
        if (!(ecs_mask[e] & CMP_MASK(CMP_POS))) continue;

        float x = cmp_pos[e].x;
        float y = cmp_pos[e].y;

        // Doorway check: entity counts as in BOTH rooms
        const area_door_t* door = world_areas_door_at_point(x, y);
        if (door) {
            room_entity_map_add(door->room_a, e);
            room_entity_map_add(door->room_b, e);
        } else {
            room_id_t rid = ROOM_ID_INVALID;
            world_areas_point_kind_t rk = world_areas_room_at_point(x, y, &rid);
            if (rk == WORLD_AREAS_POINT_IN_ROOM
                && rid >= 0)
                room_entity_map_add((int)rid, e);
        }
    }
}

const room_entity_list_t* room_entity_map_get(int room_id)
{
    if (!g_valid || room_id < 0 || room_id >= WORLD_AREAS_MAX_ROOMS) return NULL;
    return &g_rooms[room_id];
}

SYSTEMS_ADAPT_VOID(sys_room_entity_map_adapt, room_entity_map_rebuild)