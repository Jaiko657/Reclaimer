#include "game/navigation/nav_location.h"

#include "engine/world/world_areas.h"

bool nav_location_equals(const nav_location_t* a, const nav_location_t* b)
{
    if (!a || !b) return false;
    if (a->room_id != b->room_id) return false;
    if (a->has_position != b->has_position) return false;
    if (a->has_position && (a->x != b->x || a->y != b->y)) return false;
    return true;
}

bool nav_location_resolve_for_nav(const nav_location_t* loc, float* out_x, float* out_y)
{
    if (!loc || loc->room_id == ROOM_ID_INVALID || !out_x || !out_y) return false;
    if (loc->has_position) {
        room_id_t pr = ROOM_ID_INVALID;
        world_areas_point_kind_t pk =
            world_areas_room_at_point(loc->x, loc->y, &pr);
        if (pk == WORLD_AREAS_POINT_IN_ROOM
            && pr == loc->room_id) {
            *out_x = loc->x;
            *out_y = loc->y;
            return true;
        }
    }
    return world_areas_room_center(loc->room_id, out_x, out_y);
}
