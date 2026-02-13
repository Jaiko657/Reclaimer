#pragma once

#include <stdbool.h>
#include "engine/world/world_areas.h"

typedef struct {
    room_id_t room_id;
    bool  has_position;
    float x;
    float y;
} nav_location_t;

bool nav_location_equals(const nav_location_t* a, const nav_location_t* b);

/* Returns optional x/y with room center if no position is provided. */
bool nav_location_resolve_for_nav(const nav_location_t* loc, float* out_x, float* out_y);

static inline nav_location_t nav_location_point(room_id_t room_id, float x, float y)
{
    nav_location_t loc = { .room_id = room_id, .has_position = true, .x = x, .y = y };
    return loc;
}

static inline nav_location_t nav_location_room_only(room_id_t room_id)
{
    nav_location_t loc = { .room_id = room_id, .has_position = false };
    return loc;
}

static inline nav_location_t nav_location_invalid(void)
{
    nav_location_t loc = { .room_id = ROOM_ID_INVALID, .has_position = false };
    return loc;
}
