#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/ecs/ecs_engine.h"
#include "engine/ecs/ecs_registry.h"
#include "engine/services/navigation/navigation.h"
#include "engine/world/door_tiles.h"

typedef enum {
    GRAV_GUN_STATE_FREE = 0,
    GRAV_GUN_STATE_HELD = 1
} grav_gun_state_t;

typedef enum {
    RESOURCE_TYPE_PLASTIC = 0,
    RESOURCE_TYPE_METAL,
    RESOURCE_TYPE_COUNT,
} resource_type_t;

typedef enum {
    AI_CHASER_STATE_IDLE = 0,
    AI_CHASER_STATE_CHASE,
    AI_CHASER_STATE_INVESTIGATE,
    AI_CHASER_STATE_RETURN_HOME,
} ai_chaser_state_t;

typedef enum {
    NAV_INTENT_NONE = 0,
    NAV_INTENT_PENDING,
    NAV_INTENT_ACTIVE,
    NAV_INTENT_REACHED,
    NAV_INTENT_FAILED,
} nav_intent_status_t;

// ===== Game component storage types =====
typedef struct {
    ecs_entity_t held_gun;
    ecs_entity_t held_liftable;
} cmp_player_t;

typedef struct {
    float goal_x;
    float goal_y;
    float move_speed;
    float arrival_radius;
    float repath_cooldown_sec;
    float repath_timer_sec;
    float stuck_timeout_sec;
    float stuck_timer_sec;
    float progress_epsilon;
    float last_progress_x;
    float last_progress_y;
    uint32_t world_gen;
    uint32_t collision_gen;
    int waypoint_index;
    int fail_count;
    nav_intent_status_t status;
    nav_path_t path;
} cmp_nav_intent_t;

typedef struct {
    float sight_range;
    float move_speed;
    float spot_delay_sec;
    float arrival_radius;
    float home_x;
    float home_y;
    float last_seen_x;
    float last_seen_y;
    float seen_timer;
    ai_chaser_state_t state;
    bool home_initialized;
} cmp_ai_chaser_t;

typedef struct {
    facing_t direction;
    float speed;
    bool block_player_input;
} cmp_conveyor_t;

typedef struct {
    int active_count;
    float vel_x;
    float vel_y;
    bool block_player_input;
} cmp_conveyor_rider_t;

typedef struct {
    grav_gun_state_t state;
    ecs_entity_t holder;
    float pickup_distance;
    float pickup_radius;
    float max_hold_distance;
    float breakoff_distance;
    float follow_gain;
    float max_speed;
    float damping;
    float hold_vel_x;
    float hold_vel_y;
    float grab_offset_x;
    float grab_offset_y;
    bool just_dropped;
    bool recycle_active;
    float recycle_target_y;
} cmp_liftable_t;

typedef struct {
    bool held;
    ecs_entity_t holder;
    float charge;
    float max_charge;
    float drain_rate;
    float regen_rate;
    float eject_timer;
    bool toast_pending;
} cmp_grav_gun_t;

typedef struct {
    ecs_entity_t stored_gun;
    float flash_timer;
} cmp_gun_charger_t;

typedef struct {
    int tx;
    int ty;
    int layer_idx;
    int tileset_idx;
    int base_tile_id;
    uint32_t flip_flags;
} door_tile_info_t;

typedef struct {
    float prox_radius;
    door_tile_info_t* tiles;
    int tile_count;
    int primary_anim_total_ms;
    enum { DOOR_CLOSED = 0, DOOR_OPENING, DOOR_OPEN, DOOR_CLOSING } state;
    float anim_time_ms;
    bool intent_open;
    bool locked;
} cmp_door_t;

typedef struct {
    ecs_entity_t unpacker_handle;
} cmp_unloader_t;

typedef struct {
    bool ready;
    ecs_entity_t spawned_entity;
} cmp_unpacker_t;

typedef struct {
    int counts[RESOURCE_TYPE_COUNT];
    int capacity;
} cmp_storage_t;

typedef struct {
    resource_type_t type;
    ecs_entity_t storage;
} cmp_recycle_bin_t;

// ===== Game component ids =====
extern ecs_component_t CMP_PLAYER;
extern ecs_component_t CMP_NAV_INTENT;
extern ecs_component_t CMP_AI_CHASER;
extern ecs_component_t CMP_RESOURCE;
extern ecs_component_t CMP_STORAGE;
extern ecs_component_t CMP_RECYCLE_BIN;
extern ecs_component_t CMP_LIFTABLE;
extern ecs_component_t CMP_CONVEYOR;
extern ecs_component_t CMP_CONVEYOR_RIDER;
extern ecs_component_t CMP_DOOR;
extern ecs_component_t CMP_GRAV_GUN;
extern ecs_component_t CMP_GUN_CHARGER;
extern ecs_component_t CMP_UNPACKER;
extern ecs_component_t CMP_UNLOADER;

// ===== Game component storage =====
extern cmp_player_t cmp_player[ECS_MAX_ENTITIES];
extern cmp_nav_intent_t cmp_nav_intent[ECS_MAX_ENTITIES];
extern cmp_ai_chaser_t cmp_ai_chaser[ECS_MAX_ENTITIES];
extern cmp_conveyor_t cmp_conveyor[ECS_MAX_ENTITIES];
extern cmp_conveyor_rider_t cmp_conveyor_rider[ECS_MAX_ENTITIES];
extern cmp_liftable_t cmp_liftable[ECS_MAX_ENTITIES];
extern cmp_grav_gun_t cmp_grav_gun[ECS_MAX_ENTITIES];
extern cmp_gun_charger_t cmp_gun_charger[ECS_MAX_ENTITIES];
extern cmp_door_t cmp_door[ECS_MAX_ENTITIES];
extern cmp_unloader_t cmp_unloader[ECS_MAX_ENTITIES];
extern cmp_unpacker_t cmp_unpacker[ECS_MAX_ENTITIES];
extern resource_type_t cmp_resource_type[ECS_MAX_ENTITIES];
extern cmp_storage_t cmp_storage[ECS_MAX_ENTITIES];
extern cmp_recycle_bin_t cmp_recycle_bin[ECS_MAX_ENTITIES];

void ecs_game_shutdown(void);

void cmp_add_player(ecs_entity_t e);
void cmp_add_nav_intent(ecs_entity_t e);
void cmp_nav_intent_clear(ecs_entity_t e);
bool cmp_nav_intent_set_goal_world(ecs_entity_t e, float goal_x, float goal_y, float move_speed, float arrival_radius);
void cmp_add_ai_chaser(ecs_entity_t e, float sight_range, float move_speed, float spot_delay_sec, float arrival_radius);
void cmp_add_conveyor(ecs_entity_t e, facing_t direction, float speed, bool block_player_input);
void cmp_add_liftable(ecs_entity_t e);
void cmp_add_grav_gun(ecs_entity_t e);
void cmp_add_gun_charger(ecs_entity_t e);
void cmp_add_unpacker(ecs_entity_t e);
void cmp_add_unloader(ecs_entity_t e, ecs_entity_t unpacker_handle);
void cmp_add_door(ecs_entity_t e, float prox_radius, int tile_count, const door_tile_xy_t* tile_xy);
void cmp_add_resource(ecs_entity_t e, resource_type_t type);
void cmp_add_storage(ecs_entity_t e, int capacity);
void cmp_add_recycle_bin(ecs_entity_t e, resource_type_t type);
