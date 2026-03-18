#pragma once

#include "engine/world/world_areas.h"

#include <stddef.h>

void door_registry_test_wa_reset(void);

/* Point world_areas_get() at this storage (copied). */
void door_registry_test_wa_use_static_copy(const world_areas_t* src);

/* Optional probe for connector geometry (north/south inset points). */
typedef world_areas_point_kind_t (*door_registry_test_room_at_fn)(
    float wx, float wy, room_id_t* out_room, const world_areas_t* areas, void* user);

void door_registry_test_wa_set_room_at(door_registry_test_room_at_fn fn, void* user);
