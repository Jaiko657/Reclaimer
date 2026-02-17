#pragma once

#include <stdbool.h>
#include "engine/world/world_areas.h"

/* Optional world point anchored to a location_area_t (room or door). */
typedef struct {
    location_area_t area;
    bool  has_position;
    float x;
    float y;
} location_point_t;

bool location_area_equals(const location_area_t* a, const location_area_t* b);

/* ROOM with id >= 0, or DOOR with both rooms >= 0 — usable as a nav strategic goal. */
bool location_point_strategic_valid(const location_point_t* p);

/* Room id for room_graph / BFS: ROOM → room_id; DOOR → room_a (anchor, same as hearing). */
room_id_t location_area_room_for_graph(const location_area_t* a);

/* True if graph-room id is this room or touches this door threshold. */
bool location_area_contains_graph_room(const location_area_t* a, int graph_room);

bool location_point_equals(const location_point_t* a, const location_point_t* b);

/* World (x,y) for pathing: explicit point if valid for area, else room or door center. */
bool location_point_resolve_for_nav(const location_point_t* loc, float* out_x, float* out_y);

static inline location_point_t location_point_invalid(void)
{
    location_point_t p = {
        .area = { .room = { .type = LOCATION_AREA_TYPE_ROOM, .room_id = ROOM_ID_INVALID } },
        .has_position = false,
        .x = 0.0f,
        .y = 0.0f,
    };
    return p;
}

static inline location_point_t location_point_room_only(room_id_t room_id)
{
    location_point_t p = {
        .area = { .room = { .type = LOCATION_AREA_TYPE_ROOM, .room_id = room_id } },
        .has_position = false,
        .x = 0.0f,
        .y = 0.0f,
    };
    return p;
}

static inline location_point_t location_point_room(room_id_t room_id, float x, float y)
{
    location_point_t p = {
        .area = { .room = { .type = LOCATION_AREA_TYPE_ROOM, .room_id = room_id } },
        .has_position = true,
        .x = x,
        .y = y,
    };
    return p;
}

static inline location_point_t location_point_door_only(room_id_t room_a, room_id_t room_b)
{
    location_point_t p = {
        .area = { .door = { .type = LOCATION_AREA_TYPE_DOOR, .room_a = room_a, .room_b = room_b } },
        .has_position = false,
        .x = 0.0f,
        .y = 0.0f,
    };
    return p;
}

static inline location_point_t location_point_door(room_id_t room_a, room_id_t room_b, float x, float y)
{
    location_point_t p = {
        .area = { .door = { .type = LOCATION_AREA_TYPE_DOOR, .room_a = room_a, .room_b = room_b } },
        .has_position = true,
        .x = x,
        .y = y,
    };
    return p;
}

static inline location_point_t location_point_from_world(float wx, float wy)
{
    location_point_t p;
    p.area           = world_areas_location_at_point(wx, wy);
    p.has_position   = true;
    p.x              = wx;
    p.y              = wy;
    return p;
}
