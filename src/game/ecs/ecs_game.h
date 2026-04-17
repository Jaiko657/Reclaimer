#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "engine/ecs/ecs_engine.h"
#include "engine/ecs/core/ecs_registry.h"
#include "engine/services/navigation/navigation.h"
#include "engine/services/room_graph/room_graph.h"
#include "engine/world/door_tiles.h"
#include "engine/world/world_areas.h"
#include "game/services/navigation/location_point.h"
#include "game/perception/perception_events.h"

typedef enum {
    GRAV_GUN_STATE_FREE = 0,
    GRAV_GUN_STATE_HELD = 1
} grav_gun_state_t;

typedef enum {
    RESOURCE_TYPE_FERUS = 0,
    RESOURCE_TYPE_NON_FERUS,
    RESOURCE_TYPE_PLASTIC,
    RESOURCE_TYPE_GLASS,
    RESOURCE_TYPE_BIO,
    RESOURCE_TYPE_COUNT,
} resource_type_t;

typedef enum {
    ITEM_TYPE_PIPE_SEGMENT = 0,
    ITEM_TYPE_CABLE_BUNDLE,
    ITEM_TYPE_PEN_PIECE,
    ITEM_TYPE_BROKEN_SCREEN,
    ITEM_TYPE_CASING_FRAGMENT,
    ITEM_TYPE_PLASTIC_BOTTLE,
    ITEM_TYPE_COUNT,
} item_type_t;

typedef enum {
    NAV_INTENT_NONE = 0,
    NAV_INTENT_PENDING,
    NAV_INTENT_ACTIVE,
    NAV_INTENT_REACHED,
    NAV_INTENT_FAILED,
} nav_intent_status_t;

typedef enum {
    ROLE_NONE = 0,
    ROLE_PLAYER,
    ROLE_DRONE,
    ROLE_THIEF,
    ROLE_MECH,
    ROLE_GUARD,
} role_t;

typedef enum {
    AI_HEARING_SOURCE_UNKNOWN = 1u << 0,
    AI_HEARING_SOURCE_DRONE   = 1u << 1,
    AI_HEARING_SOURCE_THIEF   = 1u << 2,
    AI_HEARING_SOURCE_MECH    = 1u << 3,
    AI_HEARING_SOURCE_PLAYER  = 1u << 4,
    AI_HEARING_SOURCE_ALL     = AI_HEARING_SOURCE_UNKNOWN
                              | AI_HEARING_SOURCE_DRONE
                              | AI_HEARING_SOURCE_THIEF
                              | AI_HEARING_SOURCE_MECH
                              | AI_HEARING_SOURCE_PLAYER,
} ai_hearing_source_mask_t;

typedef enum {
    AI_TASK_NONE = 0,
    AI_TASK_PATROL,
    AI_TASK_DRONE_SPOT,
    AI_TASK_DRONE_RADIO,
    AI_TASK_DRONE_WAIT,
    AI_TASK_DRONE_RETURN,

    AI_TASK_THIEF_PATROL,
    AI_TASK_GO_TO_NOISE,
    AI_TASK_INVESTIGATE_NOISE,
    AI_TASK_SPOT_TARDAS,
    AI_TASK_APPROACH_TARDAS,
    AI_TASK_STEAL,
    AI_TASK_RUNAWAY,
    AI_TASK_THIEF_HIDEOUT_WAIT,

    AI_TASK_MECH_SLEEP,
    AI_TASK_MECH_GO_TO_REPORT,
    AI_TASK_MECH_SEARCH_REPORT,
    AI_TASK_MECH_ENGAGING,
    AI_TASK_MECH_RETURN_HOME,

    AI_TASK_GUARD_ENGAGING,
} ai_task_type_t;

typedef enum {
    MECH_ACTION_NONE = 0,
    MECH_ACTION_STOMP,
    MECH_ACTION_KNOCKBACK,
    MECH_ACTION_ZAP,
} mech_action_type_t;

typedef enum {
    MECH_ATTACK_PHASE_NOTHING = 0,
    MECH_ATTACK_PHASE_BUILDUP = 1,
    MECH_ATTACK_PHASE_ATTACK = 2,
    MECH_ATTACK_PHASE_COOLDOWN = 3,
} mech_attack_phase_t;

typedef enum {
    PLAYER_HOLDING_NOTHING = 0,
    PLAYER_HOLDING_GRAV_GUN = 1,
} player_holding_t;

typedef struct {
    ecs_entity_t held_gun;
    ecs_entity_t held_liftable;
    player_holding_t currently_holding;
} role_player_transient_t;

// ===== Game component storage types =====

typedef struct {
    float goal_x;
    float goal_y;
    float move_speed;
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
    uint32_t astar_rebuilds_last_sec;
    uint32_t astar_rebuild_bucket;
    float astar_rebuild_window_t;
    /* Room-scoped A* constraint set by nav_plan segment layer.
       nav_room_id  : confine A* to this room's walkable area (-1 = global).
       nav_exit_room_id : also allow this room for door-crossing segments (-1 = none).
       Both are reset to -1 by cmp_nav_intent_clear / when not using nav_plan. */
    int nav_room_id;
    int nav_exit_room_id;
} cmp_nav_intent_t;

typedef enum {
    NAV_GOAL_EXACT_POINT = 0,
    NAV_GOAL_REACHABLE_NEAR_POINT = 1,
} nav_goal_rule_t;

typedef struct {
    location_point_t strategic_goal;
    room_graph_route_t strategic_route;
    int  strategic_step_index;
    uint32_t semantic_gen_snapshot;
    bool route_valid;

    float segment_goal_x;
    float segment_goal_y;
    bool  segment_goal_active;

    float move_speed;

    bool two_phase_door;  // Use two-phase door crossing (handoff + entry), or direct crossing
    nav_goal_rule_t goal_rule;
} cmp_nav_plan_t;

typedef struct {
    bool             visible_now;
    /* be careful with this — only use to read pos/component data when visible_now is true */
    ecs_entity_t     visible_target;
    location_point_t visible_target_loc;
    bool             has_last_seen;
    location_point_t last_seen_loc;
    float            time_since_last_seen_sec;
} ai_facts_sight_t;

typedef struct {
    bool             heard_now;
    location_point_t heard_loc;
    bool             has_last_heard;
    location_point_t last_heard_loc;
    float            time_since_last_heard_sec;
} ai_facts_hearing_t;

typedef struct {
    bool             reported_now;
    location_point_t report_loc;
    bool             has_last_report;
    location_point_t last_report_loc;
    float            time_since_last_report_sec;
} ai_facts_report_t;

/* ── AI facts — persistent live knowledge derived from perception.
 *    sys_perception_process is the sole writer.
 *    Task selection/execution read these channels but must not mutate them. */
typedef struct {
    ai_facts_sight_t   sight;
    ai_facts_hearing_t hearing;
    ai_facts_report_t  report;
} cmp_ai_facts_t;

/* ── Role "global" — shared shape every role uses ──
 *    home is lazily initialised from spawn pos by task selection;
 *    rng_state seeds per-entity from cmp_add_role.
 *    Global state is read/written by systems regardless of role. */
typedef struct {
    uint32_t         rng_state;
    location_point_t home;
    bool             home_initialized;
} role_global_t;

/* ── Role transient data
 *    Drone lifetime: populated when selection enters SPOT, consumed through
 *    SPOT → RADIO → WAIT → RETURN, cleared when returning to PATROL. */
typedef struct {
    /* Set once at prefab link time, never mutated after. */
    ecs_entity_t     base;

    /* Mission memory (valid only while mission_active). */
    bool             mission_active;
    ecs_entity_t     sighted;
    location_point_t sighted_loc;
    location_point_t return_loc;
    bool             return_loc_valid;
} role_drone_transient_t;

typedef struct {
    /* Phase 1 state: sound pursuit */
    location_point_t noise_location;

    /* Phase 2 state: steal mission (locked in once set) */
    bool             steal_mission_active;
    ecs_entity_t     tardas_target;
    location_point_t tardas_location;

    /* Runaway details */
    location_point_t hideout_location;
    bool             resources_dropped;
} role_thief_transient_t;

typedef struct {
    location_point_t report_loc;
    bool             has_report;
} role_mech_transient_t;

/* Guard role is a test-only chaser: wanders via shared PATROL, engages player
   on sight, never attacks. No mission state needed across task transitions. */
typedef struct {
    char _unused;
} role_guard_transient_t;

typedef union {
    role_player_transient_t player;
    role_drone_transient_t drone;
    role_thief_transient_t thief;
    role_mech_transient_t  mech;
    role_guard_transient_t guard;
} role_transient_t;

typedef struct {
    /* Sight detection parameters */
    float sight_range;
    float sight_fov_deg;       /* 360 = full circle */
    bool  room_chase;           /* only pursue if player in same room/door */
    float sight_grace_timer;   /* extends FOV grace after losing sight */
    ComponentMask target_mask;  /* which entities to look for (e.g. CMP_MASK(CMP_ROLE)) */
} cmp_ai_sight_t;

typedef struct {
    /* Hearing detection parameters */
    float hearing_range;        /* 0 = unlimited */
    bool  hear_doors;
    float hear_doors_radius;    /* 0 = unlimited */
    uint32_t hear_door_source_mask; /* bitmask of ai_hearing_source_mask_t */
} cmp_ai_hearing_t;

typedef struct {
    /* Patrol behavior configuration */
    int patrol_hops;
    float patrol_pause_min_sec;
    float patrol_pause_max_sec;
} cmp_ai_patrol_t;

typedef struct {
    role_t           role;
    role_global_t    global;
    role_transient_t transient;
} cmp_role_t;

typedef struct {
    ecs_entity_t security_system_handle;
    gfx_rect     sprite_base_src;
    bool         sprite_base_src_cached;
    bool         sprite_disabled_visual;
} cmp_security_node_t;

#define SECURITY_SYSTEM_MAX_MECHS 4

typedef struct {
    ecs_entity_t mech_handles[SECURITY_SYSTEM_MAX_MECHS];
    int mech_count;
    bool is_disabled;
    float disable_timer;
} cmp_security_system_t;

/* ── Mech action system — runs after FSM to override nav ── */
typedef struct {
    mech_action_type_t action_type;
    mech_attack_phase_t attack_phase;  /* current phase of knockback attack */
    float phase_timer;                 /* countdown for current phase */
    bool is_acting;                    /* true if phase != NOTHING */
} cmp_mech_action_t;

/* Task variants — tagged union for the currently selected objective.
   Switching task type discards the previous variant payload. Shared controller
   state that survives a switch belongs in cmp_role_t.transient.<role>, not here. */
typedef struct {
    ai_task_type_t type; /* AI_TASK_PATROL */
    room_id_t goal_room;
    float goal_x;
    float goal_y;
    bool goal_active;
    room_id_t prev_room;
    float pause_timer;
    float search_x;
    float search_y;
    bool search_active;
} ai_task_patrol_t;

typedef struct {
    ai_task_type_t type; /* AI_TASK_DRONE_SPOT */
    float current_time_sec;
    float max_time_sec;
    bool done_spot;
} ai_task_drone_spot_pause_t;

typedef struct {
    ai_task_type_t type; /* AI_TASK_DRONE_RADIO */
    /* Mission payload (sighted/sighted_loc/return_loc/base) lives on
       cmp_role.transient.drone. Execution sets these "done" flags;
       selection reads them to decide the next task. */
    bool done_radio;   /* arrived at base and ally report pushed */
} ai_task_drone_go_to_base_t;

typedef struct {
    ai_task_type_t type; /* AI_TASK_DRONE_WAIT */
    float current_time_sec;
    float max_time_sec;
    bool done_wait;
} ai_task_drone_wait_at_base_t;

typedef struct {
    ai_task_type_t type; /* AI_TASK_DRONE_RETURN */
    bool arrived;      /* execution sets true once within the return radius */
} ai_task_drone_return_home_t;

typedef struct {
    ai_task_type_t type; /* AI_TASK_THIEF_PATROL */
    room_id_t goal_room;
    float goal_x;
    float goal_y;
    bool goal_active;
    room_id_t prev_room;
    float pause_timer;
    float search_x;
    float search_y;
    bool search_active;
} ai_task_thief_patrol_t;

typedef struct {
    ai_task_type_t type; /* AI_TASK_GO_TO_NOISE */
    ecs_entity_t source_entity;
    location_point_t source_loc;
    bool arrived;
} ai_task_go_to_noise_t;

typedef struct {
    ai_task_type_t type; /* AI_TASK_INVESTIGATE_NOISE */
    location_point_t noise_loc;
    float investigation_timer;
    float investigation_duration_sec;
    bool investigation_done;
} ai_task_investigate_noise_t;

typedef struct {
    ai_task_type_t type; /* AI_TASK_SPOT_TARDAS */
    ecs_entity_t tardas;
    location_point_t tardas_loc;
    float spot_timer;
    float spot_duration_sec;
    bool flashing_on;
    float flash_phase;
    bool spot_done;
} ai_task_spot_tardas_t;

typedef struct {
    ai_task_type_t type; /* AI_TASK_APPROACH_TARDAS */
    ecs_entity_t tardas;
    location_point_t target_loc;
    float approach_distance;
    bool can_steal;
} ai_task_approach_tardas_t;

typedef struct {
    ai_task_type_t type; /* AI_TASK_STEAL */
    ecs_entity_t tardas;
    float steal_timer;
    float steal_shake_duration_sec;
    bool steal_shake_started;
    float shake_amplitude_px;
    float shake_frequency_hz;
    bool steal_complete;
    bool runaway_ready;
} ai_task_steal_t;

typedef struct {
    ai_task_type_t type; /* AI_TASK_RUNAWAY */
    location_point_t hideout;
    int dead_end_room_id;
    float runaway_distance_threshold;
    bool distance_threshold_met;
    bool resources_dropped;
    bool runaway_complete;
} ai_task_runaway_t;

typedef struct {
    ai_task_type_t type; /* AI_TASK_THIEF_HIDEOUT_WAIT */
    float wait_timer;
    float wait_duration_sec;
    bool wait_done;
} ai_task_thief_hideout_wait_t;

typedef struct {
    ai_task_type_t type; /* AI_TASK_MECH_SLEEP */
    float pulse_phase_sec; /* accumulates while asleep for yellow highlight sine */
} ai_task_mech_sleep_t;

typedef struct {
    ai_task_type_t type; /* AI_TASK_MECH_GO_TO_REPORT */
    location_point_t report_loc;
    bool arrived;
} ai_task_mech_go_to_report_t;

typedef struct {
    ai_task_type_t type; /* AI_TASK_MECH_SEARCH_REPORT */
    int search_room;
    float search_x;
    float search_y;
    bool search_active;
    float search_timer;
    float search_duration_sec;
    bool search_done;
} ai_task_mech_search_report_t;

typedef struct {
    ai_task_type_t type; /* AI_TASK_MECH_ENGAGING */
    location_point_t target_loc;   /* last known player position, updated by execution */
    bool lost_track;               /* execution sets when arrived at last_seen with no sight */
    bool spotted_fx_played;        /* first-tick alert fx / pulse already fired */
    float spotted_fx_timer_sec;    /* local pulse timer for the engage flash */
    float engage_start_pause_sec;  /* one-shot opening pause when engage starts */
} ai_task_mech_engaging_t;

typedef struct {
    ai_task_type_t type; /* AI_TASK_MECH_RETURN_HOME */
    location_point_t home;    /* snapshot from global.home at transition */
    bool arrived_home;       /* execution sets true within arrival radius */
} ai_task_mech_return_home_t;

typedef struct {
    ai_task_type_t type;          /* AI_TASK_GUARD_ENGAGING */
    location_point_t target_loc;  /* updated each frame from facts.sight */
    bool lost_track;              /* execution sets when arrived at last_seen with no sight */
} ai_task_guard_engaging_t;

typedef union {
    ai_task_type_t type; /* overlap field for quick switch */
    ai_task_patrol_t patrol;
    ai_task_drone_spot_pause_t spot_pause;
    ai_task_drone_go_to_base_t go_to_base;
    ai_task_drone_wait_at_base_t wait_at_base;
    ai_task_drone_return_home_t return_home;
    ai_task_thief_patrol_t thief_patrol;
    ai_task_go_to_noise_t go_to_noise;
    ai_task_investigate_noise_t investigate_noise;
    ai_task_spot_tardas_t spot_tardas;
    ai_task_approach_tardas_t approach_tardas;
    ai_task_steal_t steal;
    ai_task_runaway_t runaway;
    ai_task_thief_hideout_wait_t thief_hideout_wait;
    ai_task_mech_sleep_t mech_sleep;
    ai_task_mech_go_to_report_t mech_go_to_report;
    ai_task_mech_search_report_t mech_search_report;
    ai_task_mech_engaging_t mech_engaging;
    ai_task_mech_return_home_t mech_return_home;
    ai_task_guard_engaging_t guard_engaging;
} cmp_ai_task_t;

#define PERCEPTION_INBOX_CAP  32

typedef struct {
    perception_event_t events[PERCEPTION_INBOX_CAP];
    uint16_t head;     /* pop index */
    uint16_t tail;     /* push index */
    uint16_t count;
    uint16_t dropped;  /* overflow drops (debug/telemetry) */
    perception_event_t last_pushed_event;
    bool               has_last_pushed_event;
} cmp_perception_inbox_t;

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
    float heat;
    float max_heat;
    float drain_rate;
    float regen_rate;
    float heat_drain_rate;
    float heat_cool_rate;
    float eject_timer;
    bool overheated;
    bool toast_pending;
} cmp_grav_gun_t;

typedef struct {
    ecs_entity_t stored_gun;
    float flash_timer;
} cmp_gun_charger_t;

typedef struct {
    float disabled_timer;
    float flash_timer;
    float static_fx_timer_sec;
} cmp_empable_t;

typedef enum {
    NOISE_MAKER_STATE_WARMING_UP = 0,
    NOISE_MAKER_STATE_ACTIVE,
    NOISE_MAKER_STATE_DISABLED,
} noise_maker_state_t;

typedef struct {
    float delay_sec;
    float active_sec;
    int room_hops;
    float pulse_interval_sec;
    float state_timer_sec;
    float pulse_timer_sec;
    float pulse_fx_timer_sec;
    noise_maker_state_t state;
} cmp_noise_maker_t;

typedef struct {
    int tx;
    int ty;
    int layer_idx;
    int tileset_idx;
    int base_tile_id;
    uint32_t flip_flags;
} door_tile_info_t;

typedef enum {
    ACID_STATE_IDLE = 0,
    ACID_STATE_WARMUP,
    ACID_STATE_LOCKED,
    ACID_STATE_COOLDOWN,
} acid_emitter_state_t;

typedef struct {
    int room_id;
    acid_emitter_state_t state;
    float state_timer_sec;
    float effect_timer_sec;
} cmp_acid_emitter_t;

typedef enum {
    LEVEL_PORTAL_NEXT = 0,
    LEVEL_PORTAL_RETURN_HUB,
} level_portal_kind_t;

typedef struct {
    level_portal_kind_t kind;
} cmp_level_portal_t;

typedef enum {
    EXTRACTION_ZONE_IDLE = 0,
    EXTRACTION_ZONE_AWAITING_TARDAS,
    EXTRACTION_ZONE_COUNTDOWN,
    EXTRACTION_ZONE_TRIGGERED,
} extraction_zone_state_t;

typedef struct {
    extraction_zone_state_t state;
    float countdown_sec;
    float pulse_phase;
    bool  door_unlocked_notified;
} cmp_extraction_zone_t;

typedef enum {
    ALARM_STATE_PASSIVE = 0,
    ALARM_STATE_WARMUP,
    ALARM_STATE_ACTIVE,
    ALARM_STATE_ALERTED,
    ALARM_STATE_COOLDOWN,
} alarm_state_t;

typedef struct {
    alarm_state_t state;
    float state_timer_sec;
    float warmup_sec;
    float active_sec;
    float cooldown_sec;
    float velocity_threshold;
    ecs_entity_t base;
    bool reported_this_activation;
    bool cooldown_from_alert;
} cmp_movement_alarm_t;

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
    int item_counts[ITEM_TYPE_COUNT];
    int capacity;
} cmp_storage_t;

typedef struct {
    float output_x;
    float output_y;
} cmp_item_recycler_t;

typedef struct {
    float warmup_duration;
    float warmup_remaining;
    bool  refining;
    resource_type_t queued;
    float output_x;
    float output_y;
    float running_tail_remaining;
    float running_tail_phase;
} cmp_refiner_t;

typedef struct {
    resource_type_t type;
} cmp_recycle_bin_t;

typedef struct {
    char            objective_name[32];
    bool            fixed;
    float           repair_progress;
    float           spark_timer;
    float           green_flash_timer;
    bool            targeted_this_frame;
    resource_type_t cost_type;
    int             cost_count;
} cmp_repairable_objective_t;

typedef struct {
    int last_fixed_count;
} cmp_objective_tracker_t;

typedef enum {
    UPGRADE_KIND_ENERGY = 0,
    UPGRADE_KIND_COOLING,
} upgrade_kind_t;

typedef struct {
    upgrade_kind_t kind;
} cmp_upgrade_station_t;

typedef enum {
    AI_LOG_FACT_CHANGES   = 1u << 0, /* can_see_target, target changes, etc. */
    AI_LOG_TRANSITION     = 1u << 1, /* FSM state/timer changes */
    AI_LOG_INTERRUPT      = 1u << 2, /* arbitration decisions */
    AI_LOG_TASK           = 1u << 3, /* task lifecycle (RUNNING/SUSPENDED/COMPLETED) */
    AI_LOG_POLICY         = 1u << 4, /* policy changes */
    AI_LOG_ACTION         = 1u << 5, /* action triggering/completion */
    AI_LOG_ALL            = (1u << 6) - 1u,
} ai_log_flags_t;

// ===== Game component ids =====
extern ecs_component_t CMP_NAV_INTENT;
extern ecs_component_t CMP_NAV_PLAN;
extern ecs_component_t CMP_AI_FACTS;
extern ecs_component_t CMP_AI_SIGHT;
extern ecs_component_t CMP_AI_HEARING;
extern ecs_component_t CMP_AI_PATROL;
extern ecs_component_t CMP_ROLE;
extern ecs_component_t CMP_AI_TASK;
extern ecs_component_t CMP_SECURITY_NODE;
extern ecs_component_t CMP_SECURITY_SYSTEM;
extern ecs_component_t CMP_MECH_ACTION;
extern ecs_component_t CMP_TARDAS;
extern ecs_component_t CMP_RESOURCE;
extern ecs_component_t CMP_ITEM;
extern ecs_component_t CMP_STORAGE;
extern ecs_component_t CMP_RECYCLE_BIN;
extern ecs_component_t CMP_REPAIRABLE_OBJECTIVE;
extern ecs_component_t CMP_OBJECTIVE_TRACKER;
extern ecs_component_t CMP_UPGRADE_STATION;
extern ecs_component_t CMP_ITEM_RECYCLER;
extern ecs_component_t CMP_REFINER;
extern ecs_component_t CMP_LIFTABLE;
extern ecs_component_t CMP_CONVEYOR;
extern ecs_component_t CMP_CONVEYOR_RIDER;
extern ecs_component_t CMP_DOOR;
extern ecs_component_t CMP_GRAV_GUN;
extern ecs_component_t CMP_GUN_CHARGER;
extern ecs_component_t CMP_EMPABLE;
extern ecs_component_t CMP_NOISE_MAKER;
extern ecs_component_t CMP_UNPACKER;
extern ecs_component_t CMP_UNLOADER;
extern ecs_component_t CMP_OPENS_DOOR;
extern ecs_component_t CMP_PERCEPTION_INBOX;
extern ecs_component_t CMP_ACID_EMITTER;
extern ecs_component_t CMP_LEVEL_PORTAL;
extern ecs_component_t CMP_MOVEMENT_ALARM;
extern ecs_component_t CMP_EXTRACTION_ZONE;

// ===== Game component storage =====
extern cmp_nav_intent_t cmp_nav_intent[ECS_MAX_ENTITIES];
extern cmp_nav_plan_t cmp_nav_plan[ECS_MAX_ENTITIES];
extern cmp_ai_facts_t cmp_ai_facts[ECS_MAX_ENTITIES];
extern cmp_ai_sight_t cmp_ai_sight[ECS_MAX_ENTITIES];
extern cmp_ai_hearing_t cmp_ai_hearing[ECS_MAX_ENTITIES];
extern cmp_ai_patrol_t cmp_ai_patrol[ECS_MAX_ENTITIES];
extern cmp_role_t cmp_role[ECS_MAX_ENTITIES];
extern cmp_security_node_t cmp_security_node[ECS_MAX_ENTITIES];
extern cmp_security_system_t cmp_security_system[ECS_MAX_ENTITIES];
extern cmp_mech_action_t cmp_mech_action[ECS_MAX_ENTITIES];
extern cmp_ai_task_t cmp_ai_task[ECS_MAX_ENTITIES];
extern cmp_conveyor_t cmp_conveyor[ECS_MAX_ENTITIES];
extern cmp_conveyor_rider_t cmp_conveyor_rider[ECS_MAX_ENTITIES];
extern cmp_liftable_t cmp_liftable[ECS_MAX_ENTITIES];
extern cmp_grav_gun_t cmp_grav_gun[ECS_MAX_ENTITIES];
extern cmp_gun_charger_t cmp_gun_charger[ECS_MAX_ENTITIES];
extern cmp_empable_t cmp_empable[ECS_MAX_ENTITIES];
extern cmp_noise_maker_t cmp_noise_maker[ECS_MAX_ENTITIES];
extern cmp_door_t cmp_door[ECS_MAX_ENTITIES];
extern cmp_unloader_t cmp_unloader[ECS_MAX_ENTITIES];
extern cmp_unpacker_t cmp_unpacker[ECS_MAX_ENTITIES];
extern resource_type_t cmp_resource_type[ECS_MAX_ENTITIES];
extern bool cmp_resource_refined[ECS_MAX_ENTITIES];
extern item_type_t cmp_item_type[ECS_MAX_ENTITIES];
extern cmp_storage_t cmp_storage[ECS_MAX_ENTITIES];
extern cmp_recycle_bin_t cmp_recycle_bin[ECS_MAX_ENTITIES];
extern cmp_repairable_objective_t cmp_repairable_objective[ECS_MAX_ENTITIES];
extern cmp_objective_tracker_t cmp_objective_tracker[ECS_MAX_ENTITIES];
extern cmp_upgrade_station_t cmp_upgrade_station[ECS_MAX_ENTITIES];
extern cmp_item_recycler_t cmp_item_recycler[ECS_MAX_ENTITIES];
extern cmp_refiner_t cmp_refiner[ECS_MAX_ENTITIES];
extern cmp_perception_inbox_t cmp_perception_inbox[ECS_MAX_ENTITIES];
extern cmp_acid_emitter_t cmp_acid_emitter[ECS_MAX_ENTITIES];
extern cmp_level_portal_t cmp_level_portal[ECS_MAX_ENTITIES];
extern cmp_movement_alarm_t cmp_movement_alarm[ECS_MAX_ENTITIES];
extern cmp_extraction_zone_t cmp_extraction_zone[ECS_MAX_ENTITIES];

void ecs_game_shutdown(void);

void cmp_add_nav_intent(ecs_entity_t e);
void cmp_nav_intent_clear(ecs_entity_t e);
bool cmp_nav_intent_set_goal_world(ecs_entity_t e, float goal_x, float goal_y, float move_speed);
void cmp_add_nav_plan(ecs_entity_t e, float move_speed);
void cmp_nav_plan_set_goal(ecs_entity_t e, location_point_t goal);
void cmp_nav_plan_set_goal_with_rule(ecs_entity_t e, location_point_t goal, nav_goal_rule_t rule);
void cmp_nav_plan_clear(ecs_entity_t e);
void cmp_add_ai_facts(ecs_entity_t e);
void cmp_add_ai_sight(ecs_entity_t e, float sight_range, float sight_fov_deg, bool room_chase, ComponentMask target_mask);
void cmp_add_ai_hearing(ecs_entity_t e, float hearing_range, bool hear_doors,
                        float hear_doors_radius, uint32_t hear_door_source_mask);
void cmp_add_ai_patrol(ecs_entity_t e, int patrol_hops, float patrol_pause_min_sec, float patrol_pause_max_sec);
void cmp_add_role(ecs_entity_t e, role_t role);
void cmp_add_ai_task(ecs_entity_t e);
void cmp_add_security_node(ecs_entity_t e);
void cmp_add_security_system(ecs_entity_t e);
void cmp_add_mech_action(ecs_entity_t e);
void cmp_add_tardas(ecs_entity_t e);
void cmp_add_conveyor(ecs_entity_t e, facing_t direction, float speed, bool block_player_input);
void cmp_add_liftable(ecs_entity_t e);
void cmp_add_grav_gun(ecs_entity_t e);
void cmp_add_gun_charger(ecs_entity_t e);
void cmp_add_empable(ecs_entity_t e);
void cmp_add_noise_maker(ecs_entity_t e, float delay_sec, float active_sec,
                         int room_hops, float pulse_interval_sec,
                         noise_maker_state_t initial_state);
void cmp_add_unpacker(ecs_entity_t e);
void cmp_add_unloader(ecs_entity_t e, ecs_entity_t unpacker_handle);
void cmp_add_door(ecs_entity_t e, float prox_radius, int tile_count, const door_tile_xy_t* tile_xy);
void cmp_add_resource(ecs_entity_t e, resource_type_t type);
void cmp_add_resource_refined(ecs_entity_t e, resource_type_t type);
void cmp_add_item(ecs_entity_t e, item_type_t type);
void cmp_add_storage(ecs_entity_t e, int capacity);
void cmp_add_recycle_bin(ecs_entity_t e, resource_type_t type);
void cmp_add_repairable_objective(ecs_entity_t e, const char* objective_name,
                                  resource_type_t cost_type, int cost_count);
void cmp_add_objective_tracker(ecs_entity_t e);
void cmp_add_upgrade_station(ecs_entity_t e, upgrade_kind_t kind);
void cmp_add_item_recycler(ecs_entity_t e, float output_x, float output_y);
void cmp_add_refiner(ecs_entity_t e, float warmup_duration, float output_x, float output_y);
void cmp_add_opens_door(ecs_entity_t e);
void cmp_add_perception_inbox(ecs_entity_t e);
void cmp_add_acid_emitter(ecs_entity_t e, int room_id);
void cmp_add_level_portal(ecs_entity_t e, level_portal_kind_t kind);
void cmp_add_extraction_zone(ecs_entity_t e);
void cmp_add_movement_alarm(ecs_entity_t e, float warmup_sec, float active_sec,
                            float cooldown_sec, float velocity_threshold);
bool cmp_perception_inbox_push(int listener_idx, const perception_event_t* ev);
bool cmp_perception_inbox_pop(int listener_idx, perception_event_t* out_ev);

// ===== AI hearing noise events (game-side, tick-scoped) =====
void ai_hearing_emit_noise(float x, float y, location_area_t source_area,
                           int noise_room_hops);
void ai_hearing_emit_door_event(int connector_id, ecs_entity_t source_entity);

static inline bool ecs_empable_is_disabled_idx(int idx)
{
    return idx >= 0 &&
           (ecs_mask[idx] & CMP_MASK(CMP_EMPABLE)) != 0 &&
           cmp_empable[idx].disabled_timer > 0.0f;
}

static inline bool ecs_role_is_player_idx(int idx)
{
    return idx >= 0 && idx < ECS_MAX_ENTITIES &&
           (ecs_mask[idx] & CMP_MASK(CMP_ROLE)) != 0 &&
           cmp_role[idx].role == ROLE_PLAYER;
}

static inline bool ecs_role_is_player_entity(ecs_entity_t e)
{
    return ecs_role_is_player_idx(ent_index_checked(e));
}

static inline role_player_transient_t* ecs_player_state_mut(int idx)
{
    if (!ecs_role_is_player_idx(idx)) return NULL;
    return &cmp_role[idx].transient.player;
}

// ===== AI debug logging (sight + FSM + nav_plan, toggled together) =====
#if DEBUG_BUILD
void ai_debug_set_logging(bool v);
bool ai_debug_get_logging(void);
void direction_test_set_logging(bool v);
bool direction_test_get_logging(void);
#else
static inline void ai_debug_set_logging(bool v) { (void)v; }
static inline bool ai_debug_get_logging(void) { return false; }
static inline void direction_test_set_logging(bool v) { (void)v; }
static inline bool direction_test_get_logging(void) { return false; }
#endif
