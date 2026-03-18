#include "game/services/navigation/location_point.h"

#include <stdbool.h>

static bool door_matches_pair(const area_door_t* d, room_id_t a, room_id_t b)
{
    if (!d) return false;
    return (d->room_a == a && d->room_b == b) || (d->room_a == b && d->room_b == a);
}

static const area_door_t* world_areas_find_door_pair(room_id_t a, room_id_t b)
{
    const world_areas_t* areas = world_areas_get();
    if (!areas) return NULL;
    for (int i = 0; i < areas->door_count; ++i) {
        const area_door_t* d = &areas->doors[i];
        if (door_matches_pair(d, a, b)) return d;
    }
    return NULL;
}

bool location_area_equals(const location_area_t* a, const location_area_t* b)
{
    if (!a || !b) return false;
    if (a->type != b->type) return false;
    if (a->type == LOCATION_AREA_TYPE_ROOM)
        return a->room.room_id == b->room.room_id;
    return a->door.room_a == b->door.room_a && a->door.room_b == b->door.room_b;
}

bool location_point_strategic_valid(const location_point_t* p)
{
    if (!p) return false;
    if (p->area.type == LOCATION_AREA_TYPE_ROOM)
        return p->area.room.room_id >= 0;
    if (p->area.type == LOCATION_AREA_TYPE_DOOR)
        return p->area.door.room_a >= 0 && p->area.door.room_b >= 0;
    return false;
}

room_id_t location_area_room_for_graph(const location_area_t* a)
{
    if (!a) return ROOM_ID_INVALID;
    if (a->type == LOCATION_AREA_TYPE_ROOM)
        return a->room.room_id;
    if (a->type == LOCATION_AREA_TYPE_DOOR)
        return a->door.room_a;
    return ROOM_ID_INVALID;
}

bool location_area_contains_graph_room(const location_area_t* a, int graph_room)
{
    if (!a || graph_room < 0) return false;
    if (a->type == LOCATION_AREA_TYPE_ROOM)
        return a->room.room_id == graph_room;
    if (a->type == LOCATION_AREA_TYPE_DOOR)
        return a->door.room_a == graph_room || a->door.room_b == graph_room;
    return false;
}

bool location_point_equals(const location_point_t* a, const location_point_t* b)
{
    if (!a || !b) return false;
    if (!location_area_equals(&a->area, &b->area)) return false;
    if (a->has_position != b->has_position) return false;
    if (a->has_position && (a->x != b->x || a->y != b->y)) return false;
    return true;
}

bool location_point_resolve_for_nav(const location_point_t* loc, float* out_x, float* out_y)
{
    if (!loc || !out_x || !out_y || !location_point_strategic_valid(loc)) return false;

    if (loc->area.type == LOCATION_AREA_TYPE_ROOM) {
        room_id_t rid = loc->area.room.room_id;
        if (loc->has_position) {
            room_id_t pr = ROOM_ID_INVALID;
            world_areas_point_kind_t pk = world_areas_room_at_point(loc->x, loc->y, &pr);
            if (pk == WORLD_AREAS_POINT_IN_ROOM && pr == rid) {
                *out_x = loc->x;
                *out_y = loc->y;
                return true;
            }
        }
        return world_areas_room_center(rid, out_x, out_y);
    }

    /* DOOR */
    room_id_t da = loc->area.door.room_a;
    room_id_t db = loc->area.door.room_b;
    const area_door_t* door = world_areas_find_door_pair(da, db);
    if (!door) return false;

    if (loc->has_position) {
        const area_door_t* at = world_areas_door_at_point(loc->x, loc->y);
        if (at && door_matches_pair(at, da, db)) {
            *out_x = loc->x;
            *out_y = loc->y;
            return true;
        }
    }

    *out_x = door->rect_x + door->rect_w * 0.5f;
    *out_y = door->rect_y + door->rect_h * 0.5f;
    return true;
}
