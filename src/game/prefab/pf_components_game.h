#pragma once

#include "engine/prefab/components/pf_component_helpers.h"
#include "engine/prefab/registry/pf_registry.h"
#include "game/ecs/helpers/ecs_resource_helpers.h"
#include "engine/world/door_tiles.h"
#include "engine/utils/dynarray.h"

typedef struct {
    resource_type_t type;
    bool refined;
} pf_component_resource_t;
bool pf_component_resource_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_resource_t* out_resource);

typedef struct {
    /* AI_TASK prefab carries no config of its own — task state is seeded by
       sys_ai_task_selection at runtime. Kept as a separate prefab component
       so entities can opt into task scheduling without pulling role wiring. */
    int _reserved;
} pf_component_ai_task_t;
bool pf_component_ai_task_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_ai_task_t* out_cfg);

typedef struct {
    const char* report_forwarding_entity_name;
} pf_component_security_node_t;
bool pf_component_security_node_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_security_node_t* out_cfg);

typedef struct {
    const char* report_forwarding_entities; /* CSV of mech entity names */
} pf_component_security_system_t;
bool pf_component_security_system_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_security_system_t* out_cfg);

typedef struct {
    float sight_range;
    float sight_fov_deg;
    bool  room_chase;
    ComponentMask target_mask;
} pf_component_ai_sight_t;
bool pf_component_ai_sight_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_ai_sight_t* out_ai_sight);

typedef struct {
    float hearing_range;
    bool  hear_doors;
    float hear_doors_radius;
    uint32_t hear_door_source_mask;
} pf_component_ai_hearing_t;
bool pf_component_ai_hearing_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_ai_hearing_t* out_ai_hearing);

typedef struct {
    int patrol_hops;
    float patrol_pause_min_sec;
    float patrol_pause_max_sec;
} pf_component_ai_patrol_t;
bool pf_component_ai_patrol_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_ai_patrol_t* out_ai_patrol);

typedef struct {
    int capacity;
    bool has_capacity;
    int initial_each;
    bool has_initial_each;
    item_type_t initial_item_type;
    int initial_item_count;
    bool has_initial_item;
} pf_component_storage_t;
bool pf_component_storage_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_storage_t* out_storage);

typedef struct {
    resource_type_t type;
} pf_component_recycle_bin_t;
bool pf_component_recycle_bin_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_recycle_bin_t* out_recycle_bin);

typedef struct {
    char            objective_name[32];
    resource_type_t cost_type;
    int             cost_count;
} pf_component_repairable_objective_t;
bool pf_component_repairable_objective_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_repairable_objective_t* out);

typedef struct {
    int unused;
} pf_component_objective_tracker_t;
bool pf_component_objective_tracker_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_objective_tracker_t* out);

typedef struct {
    upgrade_kind_t kind;
} pf_component_upgrade_station_t;
bool pf_component_upgrade_station_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_upgrade_station_t* out);

typedef struct {
    item_type_t type;
} pf_component_item_t;
bool pf_component_item_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_item_t* out_item);

typedef struct {
    float output_x;
    float output_y;
} pf_component_item_recycler_t;
bool pf_component_item_recycler_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_item_recycler_t* out);

typedef struct {
    float warmup_duration;
    float output_x;
    float output_y;
} pf_component_refiner_t;
bool pf_component_refiner_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_refiner_t* out);

typedef struct {
    bool has_pickup_distance; float pickup_distance;
    bool has_pickup_radius; float pickup_radius;
    bool has_max_hold_distance; float max_hold_distance;
    bool has_breakoff_distance; float breakoff_distance;
    bool has_follow_gain; float follow_gain;
    bool has_max_speed; float max_speed;
    bool has_damping; float damping;
} pf_component_grav_gun_t;
bool pf_component_grav_gun_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_grav_gun_t* out_grav_gun);

typedef struct {
    float delay_sec;
    float active_sec;
    int room_hops;
    float pulse_interval_sec;
    noise_maker_state_t initial_state;
} pf_component_noise_maker_t;
bool pf_component_noise_maker_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_noise_maker_t* out_noise_maker);

typedef struct {
    facing_t direction;
    float speed;
    bool block_player_input;
} pf_component_conveyor_t;
bool pf_component_conveyor_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_conveyor_t* out_conveyor);

typedef DA(door_tile_xy_t) pf_door_tile_xy_list_t;

typedef struct {
    float prox_radius;
    pf_door_tile_xy_list_t tiles;
    bool locked;
} pf_component_door_t;
bool pf_component_door_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_door_t* out_door);
void pf_component_door_free(pf_component_door_t* door);

typedef struct {
    const char* unpacker_name;
} pf_component_unloader_t;
bool pf_component_unloader_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_unloader_t* out_unloader);

typedef struct {
    int room_id;
} pf_component_acid_emitter_t;
bool pf_component_acid_emitter_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_acid_emitter_t* out);

typedef struct {
    level_portal_kind_t kind;
} pf_component_level_portal_t;
bool pf_component_level_portal_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_level_portal_t* out);

typedef struct {
    const char* base_name;
    float warmup_sec;
    float active_sec;
    float cooldown_sec;
    float velocity_threshold;
} pf_component_movement_alarm_t;
bool pf_component_movement_alarm_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_movement_alarm_t* out);

const pf_component_ops_t* pf_component_acid_emitter_ops(void);
const pf_component_ops_t* pf_component_level_portal_ops(void);
const pf_component_ops_t* pf_component_movement_alarm_ops(void);
const pf_component_ops_t* pf_component_ai_sight_ops(void);
const pf_component_ops_t* pf_component_ai_hearing_ops(void);
const pf_component_ops_t* pf_component_ai_patrol_ops(void);
const pf_component_ops_t* pf_component_nav_intent_ops(void);
const pf_component_ops_t* pf_component_nav_plan_ops(void);
const pf_component_ops_t* pf_component_opens_door_ops(void);
const pf_component_ops_t* pf_component_resource_ops(void);
const pf_component_ops_t* pf_component_storage_ops(void);
const pf_component_ops_t* pf_component_recycle_bin_ops(void);
const pf_component_ops_t* pf_component_repairable_objective_ops(void);
const pf_component_ops_t* pf_component_objective_tracker_ops(void);
const pf_component_ops_t* pf_component_upgrade_station_ops(void);
const pf_component_ops_t* pf_component_item_ops(void);
const pf_component_ops_t* pf_component_item_recycler_ops(void);
const pf_component_ops_t* pf_component_refiner_ops(void);
const pf_component_ops_t* pf_component_liftable_ops(void);
const pf_component_ops_t* pf_component_conveyor_ops(void);
const pf_component_ops_t* pf_component_door_ops(void);
const pf_component_ops_t* pf_component_grav_gun_ops(void);
const pf_component_ops_t* pf_component_noise_maker_ops(void);
const pf_component_ops_t* pf_component_gun_charger_ops(void);
const pf_component_ops_t* pf_component_unpacker_ops(void);
const pf_component_ops_t* pf_component_unloader_ops(void);
const pf_component_ops_t* pf_component_role_ops(void);
const pf_component_ops_t* pf_component_ai_task_ops(void);
const pf_component_ops_t* pf_component_security_node_ops(void);
const pf_component_ops_t* pf_component_security_system_ops(void);
const pf_component_ops_t* pf_component_mech_action_ops(void);
const pf_component_ops_t* pf_component_tardas_ops(void);
const pf_component_ops_t* pf_component_ai_facts_ops(void);
const pf_component_ops_t* pf_component_perception_inbox_ops(void);
const pf_component_ops_t* pf_component_extraction_zone_ops(void);
