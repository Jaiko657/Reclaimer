#include "game/ecs/ecs_game.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/world/world_areas.h"
#include "engine/services/visibility/visibility.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"

void sys_room_tracker(float dt, const input_t *in)
{
    (void)dt; (void)in;

    for (int e = 0; e < ECS_MAX_ENTITIES; ++e) {
        if (!ecs_alive_idx(e)) continue;
        if ((ecs_mask[e] & (CMP_MASK(CMP_PLAYER) | CMP_MASK(CMP_POS))) != (CMP_MASK(CMP_PLAYER) | CMP_MASK(CMP_POS))) continue;

        float px = cmp_pos[e].x;
        float py = cmp_pos[e].y;

        const area_door_t *door = world_areas_door_at_point(px, py);
        if (door) {
            // Player is inside an area-door rect: show both connected rooms,
            // hold off the transition until they exit.
            visibility_set_in_doorway(door->room_a, door->room_b);
        } else {
            room_id_t rid = ROOM_ID_INVALID;
            world_areas_point_kind_t rk = world_areas_room_at_point(px, py, &rid);
            if (rk == WORLD_AREAS_POINT_IN_ROOM
                && rid >= 0)
                visibility_set_current_room((int)rid);
        }
        break;  // only one player
    }
}

SYSTEMS_ADAPT_BOTH(sys_room_tracker_adapt, sys_room_tracker)
