#pragma once

#include <stdbool.h>

#include "engine/ecs/ecs.h"
#include "engine/world/world_areas.h"

/* Clears stub ECS slots and world_areas fixture (does not touch door_registry). */
void door_registry_test_stub_reset(void);

/* When true, world_areas_get() returns NULL. */
void door_registry_test_stub_areas_return_null(bool enable);

/* Copies door definitions into the stub areas blob (door_count may be 0). */
void door_registry_test_stub_set_doors(const area_door_t* doors, int door_count);

/*
 * Marks slot idx alive (gen=1), sets DOOR+NAME+POS masks, name/position/door fields.
 * door_state: 0=closed, 1=opening, 2=open, 3=closing (matches cmp_door_t layout).
 */
void door_registry_test_stub_entity_set(
    int idx,
    const char* door_name,
    float px,
    float py,
    bool locked,
    int door_state,
    int primary_anim_total_ms);

ecs_entity_t door_registry_test_stub_entity(int idx);
