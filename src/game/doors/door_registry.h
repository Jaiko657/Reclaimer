#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/ecs/ecs.h"

typedef enum {
    DOOR_PLAN_OPEN = 0,
    DOOR_PLAN_CLOSED_OPENABLE,
    DOOR_PLAN_LOCKED,
    DOOR_PLAN_BLOCKED,
} door_plan_state_t;

typedef struct {
    int door_id;
    int connector_id; // index into world_areas->doors[]
    ecs_entity_t door_entity;
    int room_a;
    int room_b;
    door_plan_state_t state;
    float expected_open_delay_sec;
    uint32_t semantic_gen;
} door_plan_record_t;

void door_registry_init(void);
void door_registry_shutdown(void);

// Rebuild connector<->entity bindings from current ECS + world_areas and
// refresh semantic state from door components.
void door_registry_rebuild_connectors(void);
void door_registry_add_entity(ecs_entity_t e);
void door_registry_remove_entity(ecs_entity_t e);
void door_registry_update_entity(ecs_entity_t e);

bool door_registry_ready(void);
int door_registry_count(void);
uint32_t door_registry_semantic_generation(void);

bool door_registry_get(int connector_id, door_plan_record_t* out);
