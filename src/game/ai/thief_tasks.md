# Thief AI Task Design

This document describes the thief's task system, data structures, and state transitions. The thief is unique in having **two distinct phases**: a **patrol phase** (interruptible by sounds) and a **steal phase** (locked in once a TARDAS is spotted).

---

## Overview

The thief's behavior follows a **two-phase model**:

### Phase 1: Patrol Mode (Interruptible)
- `THIEF_PATROL` — wander the map
- `GO_TO_NOISE` — if sound heard while patrolling, navigate to noise source
- `INVESTIGATE_NOISE` — arrive at noise source, look around briefly

If **sound heard again** during any Phase 1 task, interrupt and go to the new noise location.

### Phase 2: Steal Mode (Locked In)
- `SPOT_TARDAS` — sees a TARDAS container; pause, flash red (like drone pulsing)
- `APPROACH_TARDAS` — navigate to the TARDAS
- `STEAL` — when close, shake the TARDAS, steal resources from it into thief inventory
- `RUNAWAY` — flee to dead-end room; drop stolen resources on arrival

Once the thief enters Phase 2 (spots TARDAS), **it cannot be interrupted** by new sounds or sightings. It completes the steal sequence, then returns to Phase 1 patrol.

---

## Role Transient State

The thief's **mission memory** persists across task transitions within a phase.

```c
typedef struct {
    // Phase 1 state: sound pursuit
    ecs_entity_t noise_source_entity;     // entity that made the sound (or null)
    location_point_t noise_location;      // where the sound came from
    float noise_heard_time_sec;           // when the sound was detected (for age-out)
    
    // Phase 2 state: steal mission (locked in once set)
    bool steal_mission_active;            // true from SPOT_TARDAS until RUNAWAY completes
    ecs_entity_t tardas_target;           // the TARDAS being stolen from
    location_point_t tardas_location;     // cached TARDAS position at mission start
    
    // Runaway details
    int dead_end_room_id;                 // where to flee (set during STEAL)
    location_point_t hideout_location;    // target room for RUNAWAY
    bool resources_dropped;               // did we drop stolen resources at hideout?
} ai_role_thief_transient_t;
```

### Ownership Rules
- **Phase 1 state** (`noise_*`): owned by **task selection**
  - Selection updates when new sound heard
  - Selection clears when returning to PATROL after noise investigation
  
- **Phase 2 state** (`steal_mission_active`, `tardas_target`, `hideout_*`): owned by **task selection**
  - Selection sets when SPOT_TARDAS is triggered
  - Selection clears when RUNAWAY completes
  - Execution reads but never writes

---

## Task Types & Structures

### Phase 1 Tasks

#### `THIEF_PATROL`
```c
typedef struct {
    ai_task_type_t type;        // AI_TASK_THIEF_PATROL
    room_id_t goal_room;        // current patrol destination room
    float goal_x, goal_y;       // current patrol destination point
    bool goal_active;           // pursuing this goal?
    room_id_t prev_room;        // last room patrolled (avoid ping-pong)
    float pause_timer;          // rest between goals
    float search_x, search_y;   // in-room search point during pause
    bool search_active;         // searching?
} ai_task_thief_patrol_t;
```

**Selection Rules**:
- Return to PATROL when:
  - In Phase 2 and RUNAWAY completes
  - Sound heard transition to GO_TO_NOISE
  - (No TARDAS in sight during Phase 1)

**Execution**:
- Similar to drone PATROL: wander within patrol area, pause and search
- If `facts.hearing.heard_now == true` and not in steal mission:
  - Execution doesn't change task (selection does)
  - Set completion flag to signal selection

---

#### `GO_TO_NOISE`
```c
typedef struct {
    ai_task_type_t type;        // AI_TASK_GO_TO_NOISE
    ecs_entity_t source_entity; // cached from transient.noise_source_entity
    location_point_t source_loc;// navigation target
    bool arrived;               // set when within arrival radius
} ai_task_go_to_noise_t;
```

**Selection Rules**:
- From THIEF_PATROL (or INVESTIGATE_NOISE):
  - If `facts.hearing.heard_now == true` and not in steal mission
  - Cache sound location in transient
  - Transition to GO_TO_NOISE
  - If new sound heard during GO_TO_NOISE (different location), update and stay in GO_TO_NOISE

**Execution**:
- Navigate to `source_loc` via `cmp_nav_intent_set_goal_*`
- When arrived: set `arrived = true`, clear nav
- Execution doesn't change task; selection will move to INVESTIGATE_NOISE

---

#### `INVESTIGATE_NOISE`
```c
typedef struct {
    ai_task_type_t type;        // AI_TASK_INVESTIGATE_NOISE
    location_point_t noise_loc; // where we arrived
    float investigation_timer;  // how long to pause and look
    float investigation_duration_sec;  // typically 2-3 seconds
    bool investigation_done;    // set when timer expires
} ai_task_investigate_noise_t;
```

**Selection Rules**:
- From GO_TO_NOISE when `go_to_noise.arrived == true`
- Stay for a brief pause to "investigate"
- If **new sound heard during investigation** (different location):
  - Update transient noise location
  - Transition back to GO_TO_NOISE (same room or different room)

**Execution**:
- Stop navigation, clear nav goals
- Run timer; when expires, set `investigation_done = true`
- Selection will return to PATROL next frame

---

### Phase 2 Tasks (Locked In)

#### `SPOT_TARDAS`
```c
typedef struct {
    ai_task_type_t type;        // AI_TASK_SPOT_TARDAS
    ecs_entity_t tardas;        // the TARDAS entity
    location_point_t tardas_loc;// cached position
    float spot_timer;           // pause duration
    float spot_duration_sec;    // typically 1.5 seconds
    bool flashing_on;           // for red flash effect
    float flash_phase;          // phase of the flash cycle
    bool spot_done;             // set when timer expires
} ai_task_spot_tardas_t;
```

**Selection Rules**:
- From any Phase 1 task (PATROL, GO_TO_NOISE, INVESTIGATE_NOISE):
  - If `facts.sight.visible_now == true` and visible entity is a TARDAS (check STORAGE component)
  - Set `transient.steal_mission_active = true`
  - Cache tardas entity and location
  - Transition to SPOT_TARDAS
- **Cannot be interrupted** once `steal_mission_active` is true

**Execution**:
- Stop moving (clear nav)
- Run timer; on timer expiry, set `spot_done = true`
- **Visual effect**: flash red (like drone pulsing in SPOT)
  - Use `cmp_spr[idx].fx.tint` or similar red highlight
  - Sync with flash_phase for pulsing effect

---

#### `APPROACH_TARDAS`
```c
typedef struct {
    ai_task_type_t type;        // AI_TASK_APPROACH_TARDAS
    ecs_entity_t tardas;        // cached from transient
    location_point_t target_loc;// navigation target
    float approach_distance;    // stop this close (e.g., 4 pixels)
    bool can_steal;             // set when within approach_distance
} ai_task_approach_tardas_t;
```

**Selection Rules**:
- From SPOT_TARDAS when `spot_tardas.spot_done == true`
- Transition to APPROACH_TARDAS

**Execution**:
- Navigate to TARDAS via nav intent
- Check distance each frame; when within `approach_distance`, set `can_steal = true`
- Selection moves to STEAL when flag is set

---

#### `STEAL`
```c
typedef struct {
    ai_task_type_t type;        // AI_TASK_STEAL
    ecs_entity_t tardas;        // cached TARDAS
    float steal_timer;          // current time in steal animation
    float steal_shake_duration_sec;  // e.g., 0.5 seconds
    bool steal_shake_started;   // have we shaken yet?
    float shake_amplitude_px;   // e.g., 1.35 pixels
    float shake_frequency_hz;   // e.g., 22 Hz
    bool steal_complete;        // resources transferred?
    bool runaway_ready;         // execution set this when steal is done
} ai_task_steal_t;
```

**Selection Rules**:
- From APPROACH_TARDAS when `approach_tardas.can_steal == true`
- Transition to STEAL

**Execution**:
- **Stop moving** (clear nav)
- **Shake animation**: apply position offset using `shake_amplitude * sin(timer * 2π * frequency)`
- After `steal_shake_duration_sec`:
  - **Steal resources**: 
    - Get random resource type from TARDAS's storage (if it has any)
    - Remove from TARDAS storage via `ecs_storage_take_random(tardas, &type)`
    - Add to thief's storage via `ecs_storage_add_resource(thief, type, 1)`
  - **Emit noise**: call `ai_hearing_emit_noise(...)` at thief position (so other AIs hear the theft)
  - Set `runaway_ready = true`
- Selection moves to RUNAWAY when flag is set

---

#### `RUNAWAY`
```c
typedef struct {
    ai_task_type_t type;        // AI_TASK_RUNAWAY
    location_point_t hideout;   // dead-end room location (set during STEAL)
    int dead_end_room_id;       // for logging/debugging
    float runaway_distance_threshold;  // e.g., 50 pixels from TARDAS
    bool distance_threshold_met; // set when far enough from TARDAS
    bool resources_dropped;     // dropped stolen goods at hideout?
    bool runaway_complete;      // set when done
} ai_task_runaway_t;
```

**Selection Rules**:
- From STEAL when `steal.runaway_ready == true`
- Query room graph for nearest dead-end room from current location
- Set `hideout` location and `dead_end_room_id` in both task and transient
- Transition to RUNAWAY

**Execution**:
- Navigate to hideout via nav intent
- Check distance from TARDAS location (cached in transient)
- **When far enough** (e.g., 50+ pixels):
  - If not already dropped: drop stolen resources at current location
    - Spawn resource entities (or add to a pile)
    - Set `resources_dropped = true`
- **When arrived at hideout**:
  - Set `runaway_complete = true`
  - Clear nav goals
  - Selection clears `transient.steal_mission_active` and returns to PATROL

---

## State Transition Diagram

```
PHASE 1 (Interruptible):

    THIEF_PATROL
        ↓ (sound heard: facts.hearing.heard_now)
    GO_TO_NOISE
        ↓ (arrived at sound location)
    INVESTIGATE_NOISE
        ↓ (timer done)
    THIEF_PATROL
    
    (or if new sound during GO_TO_NOISE/INVESTIGATE_NOISE)
    GO_TO_NOISE (update to new location)

PHASE 2 (Locked In):

    THIEF_PATROL (or any Phase 1 task)
        ↓ (see TARDAS: facts.sight.visible_now + is TARDAS)
        └─ set transient.steal_mission_active = true
    SPOT_TARDAS (flash red, pause)
        ↓ (timer done)
    APPROACH_TARDAS (navigate close)
        ↓ (close enough)
    STEAL (shake, transfer resources, emit noise)
        ↓ (steal animation done)
    RUNAWAY (flee to dead-end, drop resources)
        ↓ (arrived at hideout)
        └─ clear transient.steal_mission_active
    THIEF_PATROL

```

---

## Selection Logic Pseudocode

```c
void ai_task_selection_thief(int idx, cmp_ai_facts_t* facts, 
                              cmp_ai_task_t* task, ai_role_global_t* global,
                              ai_role_thief_transient_t* transient)
{
    // If in steal mission, don't interrupt
    if (transient->steal_mission_active) {
        switch (task->type) {
            case AI_TASK_SPOT_TARDAS:
                if (task->spot_tardas.spot_done) {
                    // Move to approach
                    ai_task_transition(..., AI_TASK_APPROACH_TARDAS, ...);
                }
                break;
            case AI_TASK_APPROACH_TARDAS:
                if (task->approach_tardas.can_steal) {
                    // Move to steal
                    ai_task_transition(..., AI_TASK_STEAL, ...);
                }
                break;
            case AI_TASK_STEAL:
                if (task->steal.runaway_ready) {
                    // Query room graph for dead-end, move to runaway
                    ai_task_transition(..., AI_TASK_RUNAWAY, ...);
                }
                break;
            case AI_TASK_RUNAWAY:
                if (task->runaway.runaway_complete) {
                    // Mission done, back to patrol
                    transient->steal_mission_active = false;
                    ai_task_transition(..., AI_TASK_THIEF_PATROL, ...);
                }
                break;
        }
        return;  // Don't check for phase 1 transitions
    }
    
    // Phase 1: patrol mode (interruptible)
    
    // Check for TARDAS sighting (locks into phase 2)
    if (facts->sight.visible_now && is_tardas(facts->sight.visible_target)) {
        transient->steal_mission_active = true;
        transient->tardas_target = facts->sight.visible_target_entity;
        transient->tardas_location = facts->sight.visible_target_loc;
        ai_task_transition(..., AI_TASK_SPOT_TARDAS, ...);
        return;
    }
    
    // Check for sound (interrupt current phase 1 task)
    if (facts->hearing.heard_now) {
        transient->noise_location = facts->hearing.heard_loc;
        transient->noise_heard_time_sec = get_current_time();
        
        if (task->type == AI_TASK_THIEF_PATROL || 
            task->type == AI_TASK_INVESTIGATE_NOISE) {
            // Transition to go_to_noise
            ai_task_transition(..., AI_TASK_GO_TO_NOISE, ...);
        } else if (task->type == AI_TASK_GO_TO_NOISE) {
            // Update location but stay in go_to_noise
            task->go_to_noise.source_loc = facts->hearing.heard_loc;
        }
        return;
    }
    
    // No sound, no tardas: stay in current phase 1 task or patrol
    switch (task->type) {
        case AI_TASK_GO_TO_NOISE:
            if (task->go_to_noise.arrived) {
                ai_task_transition(..., AI_TASK_INVESTIGATE_NOISE, ...);
            }
            break;
        case AI_TASK_INVESTIGATE_NOISE:
            if (task->investigate_noise.investigation_done) {
                ai_task_transition(..., AI_TASK_THIEF_PATROL, ...);
            }
            break;
        case AI_TASK_THIEF_PATROL:
            // Stay in patrol (execution handles movement)
            break;
    }
}
```

---

## Key Differences from Drone

| Aspect | Drone | Thief |
|--------|-------|-------|
| **Phase 1 tasks** | PATROL, RETURN | PATROL, GO_TO_NOISE, INVESTIGATE_NOISE |
| **Phase 1 interrupt** | Sight of target | Sound (hearing) |
| **Phase 2 trigger** | Sight of target | Sight of TARDAS |
| **Phase 2 lock-in** | Mission active; can abort if target lost | Steal mission active; **cannot interrupt** |
| **Phase 2 tasks** | SPOT, RADIO, WAIT, RETURN | SPOT_TARDAS, APPROACH, STEAL, RUNAWAY |
| **Completion** | Return home | Drop stolen goods at hideout |

The key insight: **Thief Phase 2 is "harder locked"** than drone. Once a drone spots a target, it can abort the mission if conditions change. The thief, once locked into a steal, will complete the sequence even if other stimuli occur.

---

## Enums to Add (in `ecs_game.h`)

```c
// Add to ai_role_t enum:
typedef enum {
    AI_ROLE_NONE = 0,
    AI_ROLE_DRONE,
    AI_ROLE_THIEF,
} ai_role_t;

// Add to ai_task_type_t enum:
typedef enum {
    AI_TASK_NONE = 0,
    AI_TASK_PATROL,
    AI_TASK_DRONE_SPOT,
    AI_TASK_DRONE_RADIO,
    AI_TASK_DRONE_WAIT,
    AI_TASK_DRONE_RETURN,
    
    // Thief tasks
    AI_TASK_THIEF_PATROL,
    AI_TASK_GO_TO_NOISE,
    AI_TASK_INVESTIGATE_NOISE,
    AI_TASK_SPOT_TARDAS,
    AI_TASK_APPROACH_TARDAS,
    AI_TASK_STEAL,
    AI_TASK_RUNAWAY,
} ai_task_type_t;
```

---

## Summary

The thief's task system uses a **phase-based architecture** with clear boundaries:

- **Phase 1 (Patrol)**: Sound-driven, can be interrupted by new noises
- **Phase 2 (Steal)**: TARDAS-locked, cannot be interrupted, completes the full steal-and-hide sequence

This mirrors the drone's two-phase structure but with different triggers and behaviors. The transient state holds mission memory across task transitions, and task selection owns all phase decisions.
