#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/ecs/ecs_engine.h"
#include "engine/ecs/ecs_registry.h"
#include "engine/services/navigation/navigation.h"
#include "engine/services/room_graph/room_graph.h"
#include "engine/world/door_tiles.h"
#include "engine/world/world_areas.h"
#include "game/navigation/location_point.h"
#include "game/perception/perception_events.h"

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
    AI_STATE_IDLE = 0,
    AI_STATE_PATROL,
    AI_STATE_SUSPICIOUS,
    AI_STATE_INVESTIGATING,
    AI_STATE_SEARCHING,
    AI_STATE_ENGAGED,
    AI_STATE_RETURNING,
    AI_STATE_COUNT
} ai_state_t;

typedef enum {
    NAV_INTENT_NONE = 0,
    NAV_INTENT_PENDING,
    NAV_INTENT_ACTIVE,
    NAV_INTENT_REACHED,
    NAV_INTENT_FAILED,
} nav_intent_status_t;

typedef enum {
    AI_ROLE_GUARD = 0,
    AI_ROLE_THIEF,
    AI_ROLE_DRONE,
    AI_ROLE_MECH,
} ai_role_t;

typedef enum {
    AI_TASK_NONE = 0,
    AI_TASK_THIEF_PATROL,
    AI_TASK_THIEF_APPROACH,
    AI_TASK_THIEF_STEAL,
    AI_TASK_THIEF_HIDE,
    AI_TASK_DRONE_PATROL,
    AI_TASK_DRONE_SPOT,
    AI_TASK_DRONE_RADIO,
    AI_TASK_DRONE_WAIT,
    AI_TASK_DRONE_RETURN,
    AI_TASK_MECH_WAIT,
    AI_TASK_MECH_HUNT,
} ai_task_type_t;

typedef enum {
    MECH_ACTION_NONE = 0,
    MECH_ACTION_STOMP,
    MECH_ACTION_KNOCKBACK,
} mech_action_type_t;

typedef enum {
    MECH_ATTACK_PHASE_NOTHING = 0,
    MECH_ATTACK_PHASE_BUILDUP = 1,
    MECH_ATTACK_PHASE_ATTACK = 2,
    MECH_ATTACK_PHASE_COOLDOWN = 3,
} mech_attack_phase_t;

// ===== Game component storage types =====
typedef struct {
    ecs_entity_t held_gun;
    ecs_entity_t held_liftable;
} cmp_player_t;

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

/* ── AI facts — perception writes most fields; tasks may clear target_valid or
 *    can_see_target during scripted beats; FSM + arbitrator read and react. ── */
typedef struct {
    bool             can_see_target;
    ecs_entity_t     seen_target;
    location_point_t last_seen_loc;
    float            seen_timer;
    location_point_t target;
    bool             target_valid;
    /* Transient interrupt signals: set by perception_process (prio 59),
       consumed and cleared by arbitrator (prio 61) within the same frame. */
    bool             sound_interrupt_pending;
    location_point_t sound_interrupt_loc;
    /* Ally report signal: set by perception_process on PERCEPT_EVENT_ALLY_REPORT.
       Consumed by task layer (mech task wake-up). */
    bool             ally_report_pending;
    ecs_entity_t     ally_report_reporter;
    ecs_entity_t     ally_report_subject;
    location_point_t ally_report_loc;
} cmp_ai_facts_t;

/* ── Task interrupt policy — owned by task, read by filter + arbitrator ── */
typedef uint32_t perception_event_mask_t;
#define PERCEPT_MASK(t)    (1u << (unsigned)(t))
#define PERCEPT_MASK_SIGHT (PERCEPT_MASK(PERCEPT_EVENT_SIGHT_TARGET_SEEN) | \
                            PERCEPT_MASK(PERCEPT_EVENT_SIGHT_TARGET_LOST))
#define PERCEPT_MASK_SOUND (PERCEPT_MASK(PERCEPT_EVENT_SOUND_NOISE) | \
                            PERCEPT_MASK(PERCEPT_EVENT_SOUND_DOOR))
#define PERCEPT_MASK_ALLY  PERCEPT_MASK(PERCEPT_EVENT_ALLY_REPORT)
#define PERCEPT_MASK_ALL   (PERCEPT_MASK_SIGHT | PERCEPT_MASK_SOUND | PERCEPT_MASK_ALLY)

typedef enum {
    TASK_POLICY_DROP  = 0, /* discard blocked events */
    TASK_POLICY_DEFER = 1, /* save blocked events for replay after task phase ends */
} task_policy_action_t;

typedef struct {
    perception_event_mask_t blocked_mask;
    task_policy_action_t    blocked_action;
    bool                    active; /* false = pass everything through */
} ai_task_policy_t;

/* ── Task lifecycle status ───────────────────────────────────────────── */
typedef enum {
    AI_TASK_STATUS_IDLE      = 0, /* no task active */
    AI_TASK_STATUS_RUNNING   = 1,
    AI_TASK_STATUS_SUSPENDED = 2, /* paused by higher-priority interrupt */
    AI_TASK_STATUS_COMPLETED = 3,
    AI_TASK_STATUS_FAILED    = 4,
} ai_task_status_t;

/* ── Task meta component: policy + lifecycle (parallel to cmp_ai_task_t) */
typedef struct {
    ai_task_policy_t policy;
    ai_task_status_t status;
    bool             resume_requested; /* set by arbitrator to wake SUSPENDED task */
} cmp_ai_task_meta_t;

/* ── Arbitration result — written by task+arbitrator, consumed by FSM ── */
typedef struct {
    bool             interrupt_pending;
    bool             interrupt_from_task; /* true when issued by task layer */
    ai_state_t       interrupt_target;
    location_point_t interrupt_nav_target;
    bool             interrupt_nav_valid;
    float            interrupt_timeout; /* override investigate_timeout if > 0 */
} ai_arbitration_t;

typedef struct {
    ai_state_t state;
    ai_state_t prev_state;
    float state_timer;

    float home_x;
    float home_y;
    room_id_t home_room;
    bool  home_initialized;

    float search_goal_x;
    float search_goal_y;
    bool  search_goal_active;
    int   search_point_index;

    room_id_t patrol_goal_room;
    float patrol_goal_x;
    float patrol_goal_y;
    bool  patrol_goal_active;
    room_id_t patrol_prev_room;
    float patrol_pause_timer;

    uint32_t rng_state;

    float spot_delay_sec;
    float suspicious_timeout;
    float investigate_timeout;
    float search_timeout;

    /* Written by task tick (prio 60) or arbitrator (prio 61), consumed by FSM (prio 62). */
    ai_arbitration_t arb;
} cmp_ai_state_t;

typedef struct {
    /* Sight detection parameters */
    float sight_range;
    float sight_fov_deg;       /* 360 = full circle */
    bool  room_chase;           /* only pursue if player in same room/door */
    float sight_grace_timer;   /* extends FOV grace after losing sight */
    ComponentMask target_mask;  /* which entities to look for (e.g. CMP_MASK(CMP_PLAYER)) */
} cmp_ai_sight_t;

typedef struct {
    /* Hearing detection parameters */
    float hearing_range;        /* 0 = unlimited */
    bool  hear_doors;
    float hear_doors_radius;    /* 0 = unlimited */
} cmp_ai_hearing_t;

typedef struct {
    /* Patrol behavior configuration */
    int patrol_hops;
    float patrol_pause_min_sec;
    float patrol_pause_max_sec;
} cmp_ai_patrol_t;

typedef struct {
    ai_role_t role;
} cmp_ai_role_t;

typedef struct {
    ecs_entity_t mech_handle;
} cmp_ai_base_t;

/* ── Mech action system — runs after FSM to override nav ── */
typedef struct {
    mech_action_type_t action_type;
    mech_attack_phase_t attack_phase;  /* current phase of knockback attack */
    float phase_timer;                 /* countdown for current phase */
    bool is_acting;                    /* true if phase != NOTHING */
} cmp_mech_action_t;

/* Task variants — tagged union for multi-step objectives */
typedef struct {
    ai_task_type_t type; /* must be first */
    ecs_entity_t target;
    float seek_timer;
    float steal_timer_sec;
    bool steal_shake_started;
    bool hide_drop_done;
} ai_task_thief_t;

typedef struct {
    ai_task_type_t type; /* must be first */
    ecs_entity_t sighted;
    location_point_t sighted_loc;
    ecs_entity_t base;
    bool report_latched; /* true after reporting current continuous sighting */
    float report_cooldown_sec; /* minimum delay before another report cycle */
    float wait_timer_sec;
    float spot_timer_sec; /* countdown for the DRONE_SPOT pause phase */
    location_point_t return_loc;
    bool return_loc_valid;
} ai_task_drone_t;

typedef struct {
    ai_task_type_t type; /* must be first */
    location_point_t hunt_loc;
    ecs_entity_t reporter;
} ai_task_mech_t;

typedef union {
    ai_task_type_t type; /* overlap field for quick switch */
    ai_task_thief_t thief;
    ai_task_drone_t drone;
    ai_task_mech_t mech;
} cmp_ai_task_t;

#define PERCEPTION_INBOX_CAP  32
#define PERCEPTION_DEFER_CAP   8  /* deferred events saved by TASK_POLICY_DEFER */

typedef struct {
    perception_event_t events[PERCEPTION_INBOX_CAP];
    uint16_t head;     /* pop index */
    uint16_t tail;     /* push index */
    uint16_t count;
    uint16_t dropped;  /* overflow drops (debug/telemetry) */
    /* Events deferred by task policy; replayed when the policy clears. */
    perception_event_t deferred[PERCEPTION_DEFER_CAP];
    uint16_t           deferred_count;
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

typedef enum {
    PERCEPTION_LOG_HEARING_QUEUE = 1u << 0,
    PERCEPTION_LOG_SIGHT_EMIT    = 1u << 1,
    PERCEPTION_LOG_INBOX         = 1u << 2,
    PERCEPTION_LOG_PROCESS       = 1u << 3,
    PERCEPTION_LOG_ALL           = (1u << 4) - 1u,
} perception_log_flags_t;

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
extern ecs_component_t CMP_PLAYER;
extern ecs_component_t CMP_NAV_INTENT;
extern ecs_component_t CMP_NAV_PLAN;
extern ecs_component_t CMP_AI_STATE;
extern ecs_component_t CMP_AI_FACTS;
extern ecs_component_t CMP_AI_TASK_META;
extern ecs_component_t CMP_AI_SIGHT;
extern ecs_component_t CMP_AI_HEARING;
extern ecs_component_t CMP_AI_PATROL;
extern ecs_component_t CMP_AI_ROLE;
extern ecs_component_t CMP_AI_TASK;
extern ecs_component_t CMP_AI_BASE;
extern ecs_component_t CMP_MECH_ACTION;
extern ecs_component_t CMP_TARDAS;
extern ecs_component_t CMP_RESOURCE;
extern ecs_component_t CMP_STORAGE;
extern ecs_component_t CMP_RECYCLE_BIN;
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

// ===== Game component storage =====
extern cmp_player_t cmp_player[ECS_MAX_ENTITIES];
extern cmp_nav_intent_t cmp_nav_intent[ECS_MAX_ENTITIES];
extern cmp_nav_plan_t cmp_nav_plan[ECS_MAX_ENTITIES];
extern cmp_ai_state_t cmp_ai_state[ECS_MAX_ENTITIES];
extern cmp_ai_facts_t cmp_ai_facts[ECS_MAX_ENTITIES];
extern cmp_ai_task_meta_t cmp_ai_task_meta[ECS_MAX_ENTITIES];
extern cmp_ai_sight_t cmp_ai_sight[ECS_MAX_ENTITIES];
extern cmp_ai_hearing_t cmp_ai_hearing[ECS_MAX_ENTITIES];
extern cmp_ai_patrol_t cmp_ai_patrol[ECS_MAX_ENTITIES];
extern cmp_ai_role_t cmp_ai_role[ECS_MAX_ENTITIES];
extern cmp_ai_base_t cmp_ai_base[ECS_MAX_ENTITIES];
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
extern cmp_storage_t cmp_storage[ECS_MAX_ENTITIES];
extern cmp_recycle_bin_t cmp_recycle_bin[ECS_MAX_ENTITIES];
extern cmp_perception_inbox_t cmp_perception_inbox[ECS_MAX_ENTITIES];

void ecs_game_shutdown(void);

void cmp_add_player(ecs_entity_t e);
void cmp_add_nav_intent(ecs_entity_t e);
void cmp_nav_intent_clear(ecs_entity_t e);
bool cmp_nav_intent_set_goal_world(ecs_entity_t e, float goal_x, float goal_y, float move_speed);
void cmp_add_nav_plan(ecs_entity_t e, float move_speed);
void cmp_nav_plan_set_goal(ecs_entity_t e, location_point_t goal);
void cmp_nav_plan_set_goal_with_rule(ecs_entity_t e, location_point_t goal, nav_goal_rule_t rule);
void cmp_nav_plan_clear(ecs_entity_t e);
void cmp_add_ai_state(ecs_entity_t e, float spot_delay_sec,
                      float suspicious_timeout, float investigate_timeout, float search_timeout);
void cmp_ai_state_set_target(ecs_entity_t e, location_point_t point);
void cmp_add_ai_facts(ecs_entity_t e);
void cmp_add_ai_task_meta(ecs_entity_t e);
void cmp_add_ai_sight(ecs_entity_t e, float sight_range, float sight_fov_deg, bool room_chase, ComponentMask target_mask);
void cmp_add_ai_hearing(ecs_entity_t e, float hearing_range, bool hear_doors, float hear_doors_radius);
void cmp_add_ai_patrol(ecs_entity_t e, int patrol_hops, float patrol_pause_min_sec, float patrol_pause_max_sec);
void cmp_add_ai_role(ecs_entity_t e, ai_role_t role);
void cmp_add_ai_task(ecs_entity_t e);
void cmp_add_ai_base(ecs_entity_t e);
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
void cmp_add_storage(ecs_entity_t e, int capacity);
void cmp_add_recycle_bin(ecs_entity_t e, resource_type_t type);
void cmp_add_opens_door(ecs_entity_t e);
void cmp_add_perception_inbox(ecs_entity_t e);
bool cmp_perception_inbox_push(int listener_idx, const perception_event_t* ev);
bool cmp_perception_inbox_pop(int listener_idx, perception_event_t* out_ev);
bool cmp_perception_inbox_push_deferred(int listener_idx, const perception_event_t* ev);
void cmp_perception_inbox_flush_deferred(int listener_idx);

// ===== AI hearing noise events (game-side, tick-scoped) =====
void ai_hearing_emit_noise(float x, float y, location_area_t source_area,
                           int noise_room_hops);
void ai_hearing_emit_door_event(int connector_id);

static inline bool ecs_empable_is_disabled_idx(int idx)
{
    return idx >= 0 &&
           (ecs_mask[idx] & CMP_MASK(CMP_EMPABLE)) != 0 &&
           cmp_empable[idx].disabled_timer > 0.0f;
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
