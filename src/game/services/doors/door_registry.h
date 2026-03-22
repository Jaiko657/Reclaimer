#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/ecs/ecs.h"
#include "engine/world/world_areas.h"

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
    room_id_t room_a;
    room_id_t room_b;
    float center_x;
    float center_y;
    float room_a_x;
    float room_a_y;
    float room_b_x;
    float room_b_y;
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

void door_registry_set_room_doors_locked(room_id_t room_id, bool locked);

bool door_registry_ready(void);
int door_registry_count(void);
uint32_t door_registry_semantic_generation(void);

bool door_registry_get(int connector_id, door_plan_record_t* out);
int door_registry_find_connector_for_entity(ecs_entity_t e);
bool door_registry_connector_center(int connector_id, float* out_x, float* out_y);
bool door_registry_connector_room_point(int connector_id, room_id_t room_id, float* out_x, float* out_y);

/* Debug: e.g. "3 door_entity_15_18-a" or "3 rooms=15-18" if no bound entity name. */
void door_registry_format_connector(int connector_id, char* buf, size_t buf_sz);
const char* door_registry_plan_state_str(door_plan_state_t s);

#if DEBUG_BUILD
void door_registry_debug_set_logging(bool v);
bool door_registry_debug_get_logging(void);
#endif
