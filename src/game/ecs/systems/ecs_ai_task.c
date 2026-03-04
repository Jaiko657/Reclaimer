#include "game/ecs/ecs_game.h"
#include "game/ecs/helpers/ecs_resource_helpers.h"
#include "game/ecs/helpers/ecs_storage_helpers.h"
#include "game/navigation/location_point.h"
#include "game/ai/ai_debug.h"
#include "game/awareness_indicator/awareness_indicator.h"
#include "game/debug/debug_handle_ref.h"

#include "engine/ecs/ecs_core.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/prefab/loading/pf_loading.h"
#include "engine/services/effects/effects.h"
#include "engine/services/effects/fx_anim_library.h"
#include "game/game_fx_ids.h"
#include "engine/services/room_graph/room_graph.h"
#include "engine/world/world_areas.h"

#include <math.h>

/* ── Policy helpers ────────────────────────────────────────────────────── */

#if DEBUG_BUILD
static const char* policy_action_str(task_policy_action_t action)
{
    return action == TASK_POLICY_DROP ? "DROP" : "DEFER";
}
#endif

static void task_set_policy(int idx, perception_event_mask_t blocked,
                             task_policy_action_t action)
{
    const ai_task_policy_t prev = cmp_ai_task_meta[idx].policy;

    /* No-op update: avoid log spam from reapplying the same policy every tick. */
    if (prev.active && prev.blocked_mask == blocked && prev.blocked_action == action) {
        return;
    }

    cmp_ai_task_meta[idx].policy = (ai_task_policy_t){
        .blocked_mask   = blocked,
        .blocked_action = action,
        .active         = true,
    };

    if (prev.active) {
        AI_LOG(AI_LOG_POLICY,
               "[%d] policy updated (blocked=0x%x/%s -> 0x%x/%s)",
               idx,
               (unsigned)prev.blocked_mask, policy_action_str(prev.blocked_action),
               (unsigned)blocked, policy_action_str(action));
    } else {
        AI_LOG(AI_LOG_POLICY, "[%d] policy set (blocked=0x%x action=%s)",
               idx, (unsigned)blocked, policy_action_str(action));
    }
}

static void task_clear_policy(int idx)
{
    const ai_task_policy_t prev = cmp_ai_task_meta[idx].policy;

    /* Already clear: avoid log spam from steady-state task ticks. */
    if (!prev.active) return;

    cmp_ai_task_meta[idx].policy.active = false;
    AI_LOG(AI_LOG_POLICY, "[%d] policy cleared (was blocked=0x%x action=%s)",
           idx, (unsigned)prev.blocked_mask, policy_action_str(prev.blocked_action));
}

static ecs_entity_t spawn_resource_prefab(resource_type_t type, float x, float y)
{
    const char* path =
        (type == RESOURCE_TYPE_METAL) ? "assets/prefabs/metal.ent" : "assets/prefabs/plastic.ent";
    ecs_entity_t spawned = pf_spawn_entity_from_path(path, NULL);
    int spawned_idx = ent_index_checked(spawned);
    if (spawned_idx < 0) return ecs_null();
    cmp_add_position(spawned, x, y);
    return spawned;
}

static void emit_thief_drop_impact(ecs_entity_t dropped)
{
    int idx = ent_index_checked(dropped);
    if (idx < 0) return;
    if ((ecs_mask[idx] & CMP_MASK(CMP_POS)) == 0) return;

    float mass = 1.0f;
    if ((ecs_mask[idx] & CMP_MASK(CMP_PHYS_BODY)) != 0) {
        mass = cmp_phys_body[idx].mass;
        if (mass < 0.0f) mass = 0.0f;
    }

    const float hops_per_mass = 0.35f;
    const int hops_max = 4;
    int noise_hops = 1 + (int)(mass * hops_per_mass);
    if (noise_hops < 0) noise_hops = 0;
    if (noise_hops > hops_max) noise_hops = hops_max;

    gfx_vec2 feet = { .x = cmp_pos[idx].x, .y = cmp_pos[idx].y };
    (void)ecs_get_feet_position(dropped, &feet);
    location_area_t area = world_areas_location_at_point(feet.x, feet.y);
    ai_hearing_emit_noise(feet.x, feet.y, area, noise_hops);
    (void)fx_anim_library_spawn(GAME_FX_DROP_DUST, feet);
}

static void facing_to_vector(facing_t dir, float* out_x, float* out_y)
{
    static const float k = 0.70710678118f;
    static const gfx_vec2 dirs[] = {
        [DIR_NORTH]     = { 0.0f, -1.0f },
        [DIR_NORTHEAST] = { k,    -k    },
        [DIR_EAST]      = { 1.0f,  0.0f },
        [DIR_SOUTHEAST] = { k,     k    },
        [DIR_SOUTH]     = { 0.0f,  1.0f },
        [DIR_SOUTHWEST] = { -k,    k    },
        [DIR_WEST]      = { -1.0f, 0.0f },
        [DIR_NORTHWEST] = { -k,   -k    },
    };
    int i = (int)dir;
    if (i < 0 || i >= (int)(sizeof(dirs) / sizeof(dirs[0]))) {
        *out_x = 0.0f;
        *out_y = 1.0f;
        return;
    }
    *out_x = dirs[i].x;
    *out_y = dirs[i].y;
}

/* True once the thief has a defined "away from TARDAS" direction and either
 * smoothed facing or velocity points that way (8-way facing is coarse, so dot threshold is lenient). */
static bool thief_turned_away_from_tardas(int idx, int tardas_idx)
{
    if (tardas_idx < 0 || !ecs_alive_idx(tardas_idx) ||
        (ecs_mask[tardas_idx] & CMP_MASK(CMP_POS)) == 0) {
        return true;
    }

    float dx = cmp_pos[idx].x - cmp_pos[tardas_idx].x;
    float dy = cmp_pos[idx].y - cmp_pos[tardas_idx].y;
    float len2 = dx * dx + dy * dy;
    const float min_sep2 = 3.0f * 3.0f;
    if (len2 < min_sep2) return false;

    float invl = 1.0f / sqrtf(len2);
    float ax = dx * invl;
    float ay = dy * invl;

    const float k_face_dot = 0.38f;

    if ((ecs_mask[idx] & CMP_MASK(CMP_VEL)) == 0) return false;

    float fx = 0.0f, fy = 1.0f;
    facing_to_vector(cmp_vel[idx].facing.facingDir, &fx, &fy);
    if (fx * ax + fy * ay > k_face_dot) return true;

    float vx = cmp_vel[idx].x;
    float vy = cmp_vel[idx].y;
    float v2 = vx * vx + vy * vy;
    if (v2 > 4.0f) {
        float invv = 1.0f / sqrtf(v2);
        float vxu = vx * invv;
        float vyu = vy * invv;
        if (vxu * ax + vyu * ay > 0.32f) return true;
    }

    return false;
}

/* ── Thief task logic ──────────────────────────────────────────────────── */
static void ai_task_thief_tick(int idx, cmp_ai_state_t* ai, cmp_ai_facts_t* facts,
                               cmp_ai_task_t* task, cmp_ai_task_meta_t* meta, float dt_sec)
{
    if (!task) return;
    ai_task_thief_t* tt = &task->thief;
    /* TARDAS beat: shake, brief settle (still at machine), then steal + flee. */
    const float k_thief_steal_shake_duration_sec = 0.50f;
    const float k_thief_steal_post_shake_pause_sec = 0.50f;
    const float k_thief_steal_grab_flee_sec =
        k_thief_steal_shake_duration_sec + k_thief_steal_post_shake_pause_sec;
    const float k_thief_steal_shake_amplitude_px = 1.35f;
    const float k_thief_steal_shake_frequency_hz = 22.0f;

    /* Handle suspension — skip execution until resumed. */
    if (meta->status == AI_TASK_STATUS_SUSPENDED) {
        meta->status = AI_TASK_STATUS_RUNNING;
        meta->resume_requested = false;
        AI_LOG(AI_LOG_TASK, "[%d] task THIEF resumed from suspension", idx);
    }

    switch (tt->type) {
        case AI_TASK_THIEF_PATROL:
            meta->status = AI_TASK_STATUS_RUNNING;
            task_clear_policy(idx);
            /* Thief defaults to patrolling whenever idle. */
            if (ai->state == AI_STATE_IDLE) {
                ai->arb.interrupt_pending = true;
                ai->arb.interrupt_from_task = true;
                ai->arb.interrupt_target = AI_STATE_PATROL;
                ai->arb.interrupt_nav_valid = false;
                ai->arb.interrupt_timeout = 0.0f;
            }

            /* If we can see a TARDAS target, switch to approach. */
            if (facts->can_see_target) {
                int seen_idx = ent_index_checked(facts->seen_target);
                if (seen_idx >= 0 && ecs_alive_idx(seen_idx) &&
                    (ecs_mask[seen_idx] & CMP_MASK(CMP_TARDAS)) != 0) {
                    tt->target = facts->seen_target;
                    tt->type = AI_TASK_THIEF_APPROACH;
                    facts->target       = facts->last_seen_loc;
                    facts->target_valid = location_point_strategic_valid(&facts->target);
                    AI_LOG(AI_LOG_TASK, "[%d] task THIEF_PATROL -> THIEF_APPROACH", idx);
                }
            }
            break;

        case AI_TASK_THIEF_APPROACH:
            /* Navigate to target tardas; on arrival, transition to STEAL */
            {
                int target_idx = ent_index_checked(tt->target);
                if (target_idx >= 0 && ecs_alive_idx(target_idx) && (ecs_mask[target_idx] & CMP_MASK(CMP_POS))) {
                    float tx = cmp_pos[target_idx].x;
                    float ty = cmp_pos[target_idx].y;
                    float dx = tx - cmp_pos[idx].x;
                    float dy = ty - cmp_pos[idx].y;
                    float self_hx = 0.0f, self_hy = 0.0f;
                    float tgt_hx = 0.0f, tgt_hy = 0.0f;
                    if ((ecs_mask[idx] & CMP_MASK(CMP_COL)) != 0) {
                        self_hx = cmp_col[idx].hx;
                        self_hy = cmp_col[idx].hy;
                    }
                    if ((ecs_mask[target_idx] & CMP_MASK(CMP_COL)) != 0) {
                        tgt_hx = cmp_col[target_idx].hx;
                        tgt_hy = cmp_col[target_idx].hy;
                    }
                    float gap_x = fabsf(dx) - (self_hx + tgt_hx);
                    float gap_y = fabsf(dy) - (self_hy + tgt_hy);
                    if (gap_x < 0.0f) gap_x = 0.0f;
                    if (gap_y < 0.0f) gap_y = 0.0f;
                    float edge_gap = sqrtf(gap_x * gap_x + gap_y * gap_y);

                    if (edge_gap <= 4.0f) {
                        /* Arrived: enter steal beat. Task owns phase + perception policy;
                         * clear chase goal so facts match "at machine, not navigating".
                         * FSM ENGAGED + AI_TASK_THIEF_STEAL holds nav/vel (ecs_ai_fsm). */
                        tt->type = AI_TASK_THIEF_STEAL;
                        tt->steal_timer_sec = 0.0f;
                        tt->steal_shake_started = false;
                        task_set_policy(idx, PERCEPT_MASK_ALL, TASK_POLICY_DROP);
                        facts->can_see_target = false;
                        facts->target_valid = false;
                    } else {
                        facts->target       = location_point_from_world(tx, ty);
                        facts->target_valid = location_point_strategic_valid(&facts->target);
                    }
                } else {
                    tt->type    = AI_TASK_THIEF_PATROL;
                    tt->target  = ecs_null();
                    task_clear_policy(idx);
                    AI_LOG(AI_LOG_TASK, "[%d] task THIEF_APPROACH lost target -> THIEF_PATROL", idx);
                }
            }
            break;

        case AI_TASK_THIEF_STEAL:
            meta->status = AI_TASK_STATUS_RUNNING;
            if (!tt->steal_shake_started) {
                int target_idx = ent_index_checked(tt->target);
                if (target_idx >= 0 && ecs_alive_idx(target_idx) &&
                    (ecs_mask[target_idx] & CMP_MASK(CMP_SPR)) != 0) {
                    (void)fx_entity_shake_start(tt->target,
                                                k_thief_steal_shake_duration_sec,
                                                k_thief_steal_shake_amplitude_px,
                                                k_thief_steal_shake_frequency_hz);
                }
                tt->steal_shake_started = true;
            }

            tt->steal_timer_sec += dt_sec;
            if (tt->steal_timer_sec < k_thief_steal_grab_flee_sec) {
                break;
            }

            /* Steal one random resource from tardas storage into thief storage. */
            {
                ecs_entity_t tardas = tt->target;
                int tardas_idx = ent_index_checked(tardas);
                if (!(tardas_idx >= 0 && ecs_alive_idx(tardas_idx) &&
                      (ecs_mask[tardas_idx] & CMP_MASK(CMP_STORAGE)))) {
                    tardas = ecs_storage_find_tardas();
                    tardas_idx = ent_index_checked(tardas);
                }

                bool stole = false;
                if (tardas_idx >= 0 && ecs_alive_idx(tardas_idx) &&
                    (ecs_mask[tardas_idx] & CMP_MASK(CMP_STORAGE))) {
                    resource_type_t stolen_type = RESOURCE_TYPE_PLASTIC;
                    if (ecs_storage_take_random(tardas, &stolen_type)) {
                        ecs_entity_t thief_e = handle_from_index(idx);
                        if (ecs_storage_add_resource(thief_e, stolen_type, 1)) {
                            stole = true;
                            AI_LOG(AI_LOG_TASK,
                                   "[%d] task THIEF_STEAL stole %s from tardas",
                                   idx, resource_type_to_string(stolen_type));
                        }
                    }
                }

                /* Stealing is loud; broadcast a noise event. */
                location_area_t source_area =
                    world_areas_location_at_point(cmp_pos[idx].x, cmp_pos[idx].y);
                ai_hearing_emit_noise(cmp_pos[idx].x, cmp_pos[idx].y, source_area, 4);

                if (!stole) {
                    AI_LOG(AI_LOG_TASK,
                           "[%d] task THIEF_STEAL found no stealable tardas resource",
                           idx);
                }
            }

            /* After steal attempt, hide in nearest dead-end room. */
            if (room_graph_ready()) {
                location_area_t ai_loc = world_areas_location_at_point(cmp_pos[idx].x, cmp_pos[idx].y);
                int ai_room = -1;
                if (ai_loc.type == LOCATION_AREA_TYPE_ROOM && ai_loc.room.room_id >= 0) {
                    ai_room = (int)ai_loc.room.room_id;
                } else if (ai_loc.type == LOCATION_AREA_TYPE_DOOR) {
                    ai_room = (int)ai_loc.door.room_a;
                }

                int dead_end_room = -1;
                if (ai_room >= 0) {
                    room_graph_find_nearest_dead_end_room(ai_room, &dead_end_room, NULL);
                }

                if (dead_end_room >= 0) {
                    facts->target       = location_point_room(dead_end_room, 0.0f, 0.0f);
                    facts->target_valid = location_point_strategic_valid(&facts->target);
                    tt->type = AI_TASK_THIEF_HIDE;
                    tt->steal_timer_sec = 0.0f;
                    tt->steal_shake_started = false;
                    tt->hide_drop_done = false;
                    /* Defer sight events while hiding so we can complete relocation. */
                    task_set_policy(idx, PERCEPT_MASK_SIGHT, TASK_POLICY_DEFER);
                    facts->can_see_target = false;
                    AI_LOG(AI_LOG_TASK, "[%d] task THIEF_STEAL -> THIEF_HIDE room=%d",
                           idx, dead_end_room);
                } else {
                    tt->type = AI_TASK_THIEF_PATROL;
                    tt->steal_timer_sec = 0.0f;
                    tt->steal_shake_started = false;
                    task_clear_policy(idx);
                    AI_LOG(AI_LOG_TASK,
                           "[%d] task THIEF_STEAL no dead-end room -> THIEF_PATROL", idx);
                }
            } else {
                tt->type = AI_TASK_THIEF_PATROL;
                tt->steal_timer_sec = 0.0f;
                tt->steal_shake_started = false;
                task_clear_policy(idx);
                AI_LOG(AI_LOG_TASK,
                       "[%d] task THIEF_STEAL room_graph unavailable -> THIEF_PATROL", idx);
            }
            break;

        case AI_TASK_THIEF_HIDE:
            /* Drop behind thief as soon as they face (or move) away from TARDAS — not after a fixed run. */
            if (!tt->hide_drop_done) {
                int tardas_idx = ent_index_checked(tt->target);
                bool ready_drop = thief_turned_away_from_tardas(idx, tardas_idx);

                if (ready_drop) {
                    resource_type_t dropped_type = RESOURCE_TYPE_PLASTIC;
                    ecs_entity_t thief_e = handle_from_index(idx);
                    if (ecs_storage_take_random(thief_e, &dropped_type)) {
                        float fx = 0.0f, fy = 1.0f;
                        if ((ecs_mask[idx] & CMP_MASK(CMP_VEL)) != 0) {
                            facing_to_vector(cmp_vel[idx].facing.facingDir, &fx, &fy);
                        }
                        float drop_back = 10.0f;
                        if ((ecs_mask[idx] & CMP_MASK(CMP_COL)) != 0) {
                            float r = fmaxf(cmp_col[idx].hx, cmp_col[idx].hy);
                            if (r > 0.0f) drop_back = r + 6.0f;
                        }
                        float drop_x = cmp_pos[idx].x - fx * drop_back;
                        float drop_y = cmp_pos[idx].y - fy * drop_back;
                        ecs_entity_t dropped = spawn_resource_prefab(dropped_type, drop_x, drop_y);
                        if (ecs_alive_handle(dropped)) {
                            emit_thief_drop_impact(dropped);
                            AI_LOG(AI_LOG_TASK,
                                   "[%d] task THIEF_HIDE dropped %s behind thief",
                                   idx, resource_type_to_string(dropped_type));
                        } else {
                            AI_LOG(AI_LOG_TASK,
                                   "[%d] task THIEF_HIDE failed to spawn dropped %s entity",
                                   idx, resource_type_to_string(dropped_type));
                        }
                    }
                    tt->hide_drop_done = true;
                }
            }

            /* Navigate to dead-end room; on arrival, resume patrol. */
            if (!facts->target_valid || cmp_nav_intent[idx].status == NAV_INTENT_REACHED ||
                cmp_nav_intent[idx].status == NAV_INTENT_FAILED) {
                tt->type = AI_TASK_THIEF_PATROL;
                tt->target = ecs_null();
                tt->hide_drop_done = false;
                task_clear_policy(idx);
                meta->status = AI_TASK_STATUS_COMPLETED;
                AI_LOG(AI_LOG_TASK, "[%d] task THIEF_HIDE -> THIEF_PATROL (completed)", idx);
            }
            break;

        default:
            tt->type = AI_TASK_THIEF_PATROL;
            break;
    }

    (void)ai;
}

/* ── Drone task logic ──────────────────────────────────────────────────── */
static void ai_task_drone_tick(int idx, cmp_ai_state_t* ai, cmp_ai_facts_t* facts,
                               cmp_ai_task_t* task, cmp_ai_task_meta_t* meta, float dt_sec)
{
    const float k_drone_wait_after_report_sec = 20.0f;
    const float k_drone_arrival_radius_px = 20.0f;
    if (!task) return;
    ai_task_drone_t* drone = &task->drone;

    if (meta->status == AI_TASK_STATUS_SUSPENDED) {
        meta->status = AI_TASK_STATUS_RUNNING;
        meta->resume_requested = false;
        AI_LOG(AI_LOG_TASK, "[%d] task DRONE resumed from suspension", idx);
    }

    switch (drone->type) {
        case AI_TASK_DRONE_PATROL:
            meta->status = AI_TASK_STATUS_RUNNING;
            task_clear_policy(idx);
            /* Drone patrol is task-owned, so kick the FSM out of IDLE on spawn. */
            if (ai->state == AI_STATE_IDLE) {
                ai->arb.interrupt_pending = true;
                ai->arb.interrupt_from_task = true;
                ai->arb.interrupt_target = AI_STATE_PATROL;
                ai->arb.interrupt_nav_valid = false;
                ai->arb.interrupt_timeout = 0.0f;
            }
            if (drone->report_cooldown_sec > 0.0f) {
                drone->report_cooldown_sec -= dt_sec;
                if (drone->report_cooldown_sec < 0.0f) drone->report_cooldown_sec = 0.0f;
            }
            if (!facts->can_see_target && drone->report_cooldown_sec <= 0.0f) {
                drone->report_latched = false;
            }
            /* Patrol normally; if we see the player, transition to RADIO */
            if (facts->can_see_target &&
                drone->report_cooldown_sec <= 0.0f &&
                !drone->report_latched) {
                int seen_idx = ent_index_checked(facts->seen_target);
                if (seen_idx >= 0 && ecs_alive_idx(seen_idx)) {
                    drone->sighted     = facts->seen_target;
                    drone->sighted_loc = facts->last_seen_loc;

                    const ComponentMask base_req = CMP_MASK(CMP_AI_BASE) | CMP_MASK(CMP_POS)
                                                 | CMP_MASK(CMP_PERCEPTION_INBOX);
                    int base_idx = ent_index_checked(drone->base);
                    if (base_idx >= 0 && ecs_alive_idx(base_idx)
                        && (ecs_mask[base_idx] & base_req) == base_req) {
                        drone->type           = AI_TASK_DRONE_SPOT;
                        drone->report_latched = true;
                        drone->spot_timer_sec = 0.0f;

                        /* Block all perception during the spot pause — committed to reporting. */
                        task_set_policy(idx, PERCEPT_MASK_ALL, TASK_POLICY_DROP);

                        /* Lock into ENGAGED — the FSM ENGAGED+DRONE_SPOT guard clears
                         * nav and freezes movement each tick, matching the thief STEAL pattern. */
                        ai->arb.interrupt_pending    = true;
                        ai->arb.interrupt_from_task  = true;
                        ai->arb.interrupt_target     = AI_STATE_ENGAGED;
                        ai->arb.interrupt_nav_valid  = false;
                        ai->arb.interrupt_timeout    = 0.0f;

                        AI_LOG(AI_LOG_TASK, "[%d] task DRONE_PATROL -> DRONE_SPOT", idx);
                    } else {
                        char base_ref[128] = {0};
                        debug_handle_ref_format(drone->base, base_ref, sizeof(base_ref));
                        AI_LOG(AI_LOG_TASK,
                               "[%d] task DRONE_PATROL saw target but base handle is unavailable (%s)",
                               idx, base_ref);
                    }
                }
            }
            break;

        case AI_TASK_DRONE_SPOT: {
            /* Freeze for ~1 second after first spotting the player.
             * Pulse a red highlight to signal the detection moment visually,
             * then escalate to DRONE_RADIO to go report. */
            const float k_drone_spot_duration_sec  = 1.0f;
            const float k_drone_spot_pulse_rad_sec = 6.0f * 2.0f * 3.14159265f;

            meta->status = AI_TASK_STATUS_RUNNING;
            task_set_policy(idx, PERCEPT_MASK_ALL, TASK_POLICY_DROP);
            facts->can_see_target = false;
            facts->target_valid   = false;

            /* Pulse red outline — set every tick; effects_tick_begin resets it each frame. */
            if ((ecs_mask[idx] & CMP_MASK(CMP_SPR)) != 0) {
                bool pulse_on = sinf(drone->spot_timer_sec * k_drone_spot_pulse_rad_sec) > 0.0f;
                if (pulse_on) {
                    cmp_spr[idx].fx.highlighted         = true;
                    cmp_spr[idx].fx.highlight_color     = (gfx_color){ .r=1.0f, .g=0.1f, .b=0.1f, .a=1.0f };
                    cmp_spr[idx].fx.highlight_thickness = 2;
                }
            }

            drone->spot_timer_sec += dt_sec;
            if (drone->spot_timer_sec < k_drone_spot_duration_sec) break;

            /* Spot pause complete — escalate to RADIO. */
            {
                const ComponentMask base_req = CMP_MASK(CMP_AI_BASE) | CMP_MASK(CMP_POS)
                                             | CMP_MASK(CMP_PERCEPTION_INBOX);
                int base_idx = ent_index_checked(drone->base);
                if (base_idx >= 0 && ecs_alive_idx(base_idx)
                    && (ecs_mask[base_idx] & base_req) == base_req) {
                    drone->type             = AI_TASK_DRONE_RADIO;
                    drone->wait_timer_sec   = 0.0f;
                    drone->return_loc       = location_point_invalid();
                    drone->return_loc_valid = false;
                    location_point_t base_loc = location_point_from_world(
                        cmp_pos[base_idx].x, cmp_pos[base_idx].y);

                    task_set_policy(idx, PERCEPT_MASK_SIGHT | PERCEPT_MASK_ALLY | PERCEPT_MASK_SOUND,
                                    TASK_POLICY_DROP);

                    ai->arb.interrupt_pending    = true;
                    ai->arb.interrupt_from_task  = true;
                    ai->arb.interrupt_target     = AI_STATE_INVESTIGATING;
                    ai->arb.interrupt_nav_target = base_loc;
                    ai->arb.interrupt_nav_valid  = true;
                    ai->arb.interrupt_timeout    = 120.0f;

                    AI_LOG(AI_LOG_TASK, "[%d] task DRONE_SPOT -> DRONE_RADIO", idx);
                } else {
                    drone->type                = AI_TASK_DRONE_PATROL;
                    drone->report_cooldown_sec = 1.0f;
                    task_clear_policy(idx);
                    AI_LOG(AI_LOG_TASK, "[%d] task DRONE_SPOT -> DRONE_PATROL (base unavailable)", idx);
                }
            }
            break;
        }

        case AI_TASK_DRONE_RADIO:
            /* Navigate to base; on arrival, push ALLY_REPORT to the base inbox. */
            meta->status = AI_TASK_STATUS_RUNNING;
            {
                int base_idx = ent_index_checked(drone->base);
                if (base_idx >= 0 && ecs_alive_idx(base_idx) && (ecs_mask[base_idx] & CMP_MASK(CMP_POS))) {
                    float bx = cmp_pos[base_idx].x;
                    float by = cmp_pos[base_idx].y;
                    float dx = bx - cmp_pos[idx].x;
                    float dy = by - cmp_pos[idx].y;
                    float d2 = dx * dx + dy * dy;

                    /* Must physically arrive near base; same-room is not enough. */
                    if (d2 < k_drone_arrival_radius_px * k_drone_arrival_radius_px) {
#if DEBUG_BUILD
                        int reports_sent = 0;
#endif
                        if ((ecs_mask[base_idx] & CMP_MASK(CMP_PERCEPTION_INBOX)) != 0) {
                            perception_event_t ev = {0};
                            ev.ally_report.type     = PERCEPT_EVENT_ALLY_REPORT;
                            ev.ally_report.reporter = handle_from_index(idx);
                            ev.ally_report.subject  = drone->sighted;
                            ev.ally_report.location = drone->sighted_loc;
#if DEBUG_BUILD
                            if (cmp_perception_inbox_push(base_idx, &ev)) {
                                reports_sent = 1;
                            }
#else
                            cmp_perception_inbox_push(base_idx, &ev);
#endif
                        }

                        /* After reporting, enter blind WAIT phase before returning home. */
#if DEBUG_BUILD
                        {
                            char base_ref[128] = {0};
                            debug_handle_ref_format(drone->base, base_ref, sizeof(base_ref));
                            AI_LOG(AI_LOG_TASK,
                                   "[%d] task DRONE_RADIO reached base, queued ally_report to %s count=%d -> DRONE_WAIT",
                                   idx, base_ref, reports_sent);
                        }
#endif
                        drone->type = AI_TASK_DRONE_WAIT;
                        drone->wait_timer_sec = k_drone_wait_after_report_sec;
                        drone->return_loc = location_point_from_world(bx, by);
                        drone->return_loc_valid = location_point_strategic_valid(&drone->return_loc);

                        /* Stay blind/committed after reporting. */
                        task_set_policy(idx, PERCEPT_MASK_SIGHT | PERCEPT_MASK_ALLY | PERCEPT_MASK_SOUND,
                                        TASK_POLICY_DROP);
                        facts->can_see_target = false;

                        /* Keep FSM owned transitions: request INVESTIGATING with the base location. */
                        ai->arb.interrupt_pending    = true;
                        ai->arb.interrupt_from_task  = true;
                        ai->arb.interrupt_target     = AI_STATE_INVESTIGATING;
                        ai->arb.interrupt_nav_target = drone->return_loc;
                        ai->arb.interrupt_nav_valid  = drone->return_loc_valid;
                        ai->arb.interrupt_timeout    = 120.0f;
                    }
                } else {
                    /* Base disappeared: fail safe back to patrol. */
                    drone->report_cooldown_sec = 1.0f;
                    drone->type = AI_TASK_DRONE_PATROL;
                    drone->base = ecs_null();
                    task_clear_policy(idx);
                }
            }
            break;

        case AI_TASK_DRONE_WAIT:
            meta->status = AI_TASK_STATUS_RUNNING;
            task_set_policy(idx, PERCEPT_MASK_SIGHT | PERCEPT_MASK_ALLY | PERCEPT_MASK_SOUND,
                            TASK_POLICY_DROP);
            facts->can_see_target = false;

            if (drone->wait_timer_sec > 0.0f) {
                drone->wait_timer_sec -= dt_sec;
                if (drone->wait_timer_sec < 0.0f) drone->wait_timer_sec = 0.0f;
            }

            if (drone->wait_timer_sec <= 0.0f) {
                int base_idx = ent_index_checked(drone->base);
                if (base_idx >= 0 && ecs_alive_idx(base_idx) && (ecs_mask[base_idx] & CMP_MASK(CMP_POS))) {
                    drone->return_loc = location_point_from_world(cmp_pos[base_idx].x, cmp_pos[base_idx].y);
                    drone->return_loc_valid = location_point_strategic_valid(&drone->return_loc);
                }

                if (drone->return_loc_valid) {
                    drone->type = AI_TASK_DRONE_RETURN;
                    facts->target = drone->return_loc;
                    facts->target_valid = true;
                    ai->arb.interrupt_pending    = true;
                    ai->arb.interrupt_from_task  = true;
                    ai->arb.interrupt_target     = AI_STATE_INVESTIGATING;
                    ai->arb.interrupt_nav_target = drone->return_loc;
                    ai->arb.interrupt_nav_valid  = true;
                    ai->arb.interrupt_timeout    = 120.0f;
                    AI_LOG(AI_LOG_TASK, "[%d] task DRONE_WAIT -> DRONE_RETURN", idx);
                } else {
                    drone->type = AI_TASK_DRONE_PATROL;
                    drone->report_cooldown_sec = 1.0f;
                    task_clear_policy(idx);
                    AI_LOG(AI_LOG_TASK, "[%d] task DRONE_WAIT -> DRONE_PATROL (no return_loc)", idx);
                }
            }
            break;

        case AI_TASK_DRONE_RETURN:
            meta->status = AI_TASK_STATUS_RUNNING;
            task_set_policy(idx, PERCEPT_MASK_SIGHT | PERCEPT_MASK_ALLY | PERCEPT_MASK_SOUND,
                            TASK_POLICY_DROP);
            facts->can_see_target = false;

            if (!drone->return_loc_valid) {
                drone->type = AI_TASK_DRONE_PATROL;
                drone->report_cooldown_sec = 1.0f;
                task_clear_policy(idx);
                AI_LOG(AI_LOG_TASK, "[%d] task DRONE_RETURN -> DRONE_PATROL (invalid return_loc)", idx);
                break;
            }

            facts->target = drone->return_loc;
            facts->target_valid = true;

            {
                float rx = 0.0f, ry = 0.0f;
                if (location_point_resolve_for_nav(&drone->return_loc, &rx, &ry)) {
                    float dx = rx - cmp_pos[idx].x;
                    float dy = ry - cmp_pos[idx].y;
                    float d2 = dx * dx + dy * dy;
                    if (d2 < k_drone_arrival_radius_px * k_drone_arrival_radius_px) {
                        drone->type = AI_TASK_DRONE_PATROL;
                        drone->report_cooldown_sec = 5.0f;
                        drone->wait_timer_sec = 0.0f;
                        drone->return_loc_valid = false;
                        task_clear_policy(idx);
                        meta->status = AI_TASK_STATUS_COMPLETED;
                        AI_LOG(AI_LOG_TASK, "[%d] task DRONE_RETURN -> DRONE_PATROL (completed)", idx);
                    }
                }
            }
            break;

        default:
            drone->type = AI_TASK_DRONE_PATROL;
            break;
    }

    (void)ai;
}

/* ── Mech task logic ───────────────────────────────────────────────────── */
static void ai_task_mech_tick(int idx, cmp_ai_state_t* ai, cmp_ai_facts_t* facts,
                              cmp_ai_task_t* task, cmp_ai_task_meta_t* meta, float dt)
{
    (void)dt;
#if !DEBUG_BUILD
    (void)idx;
#endif
    if (!task) return;
    ai_task_mech_t* mt = &task->mech;

    switch (mt->type) {
        case AI_TASK_MECH_WAIT:
            meta->status = AI_TASK_STATUS_IDLE;
            if (facts->ally_report_pending &&
                location_point_strategic_valid(&facts->ally_report_loc)) {
                mt->type     = AI_TASK_MECH_HUNT;
                mt->hunt_loc = facts->ally_report_loc;
                mt->reporter = facts->ally_report_reporter;
                facts->ally_report_pending = false;
                awareness_indicator_push_mech_report(handle_from_index(idx));

                meta->status = AI_TASK_STATUS_RUNNING;
                ai->arb.interrupt_pending    = true;
                ai->arb.interrupt_from_task  = true;
                ai->arb.interrupt_target     = AI_STATE_INVESTIGATING;
                ai->arb.interrupt_nav_target = mt->hunt_loc;
                ai->arb.interrupt_nav_valid  = true;
                ai->arb.interrupt_timeout    = 120.0f;

                AI_LOG(AI_LOG_TASK, "[%d] task MECH_WAIT -> MECH_HUNT (ally_report)", idx);
            }
            break;

        case AI_TASK_MECH_HUNT:
            /* FSM signals COMPLETED when hunt ends. We just wait for that signal here. */
            if (meta->status == AI_TASK_STATUS_COMPLETED) {
                mt->type     = AI_TASK_MECH_WAIT;
                meta->status = AI_TASK_STATUS_IDLE;
                AI_LOG(AI_LOG_TASK, "[%d] task MECH_HUNT -> MECH_WAIT (hunt completed)", idx);
            }
            break;

        default:
            mt->type = AI_TASK_MECH_WAIT;
            break;
    }
}

/* Base station inbox processor:
 * 1) Consume ALLY_REPORT events in base inbox.
 * 2) Forward each report to the configured mech inbox.
 */
static void sys_ai_base_forward_reports(void)
{
    for (int bidx = 0; bidx < ECS_MAX_ENTITIES; ++bidx) {
        if (!ecs_alive_idx(bidx)) continue;
        const ComponentMask req = CMP_MASK(CMP_AI_BASE) | CMP_MASK(CMP_PERCEPTION_INBOX);
        if ((ecs_mask[bidx] & req) != req) continue;

        perception_event_t ev;
        while (cmp_perception_inbox_pop(bidx, &ev)) {
            if (ev.type != PERCEPT_EVENT_ALLY_REPORT) continue;

            const ComponentMask mech_req = CMP_MASK(CMP_AI_STATE) | CMP_MASK(CMP_AI_ROLE)
                                         | CMP_MASK(CMP_PERCEPTION_INBOX) | CMP_MASK(CMP_POS);
            int mech_idx = ent_index_checked(cmp_ai_base[bidx].mech_handle);
            if (mech_idx < 0 || !ecs_alive_idx(mech_idx)
                || (ecs_mask[mech_idx] & mech_req) != mech_req) {
                char mech_ref[128] = {0};
                debug_handle_ref_format(cmp_ai_base[bidx].mech_handle, mech_ref, sizeof(mech_ref));
                AI_LOG(AI_LOG_TASK,
                       "[%d] base forward ally_report: mech handle unavailable (%s)",
                       bidx, mech_ref);
                continue;
            }
            if (cmp_ai_role[mech_idx].role != AI_ROLE_MECH) {
                char mech_ref[128] = {0};
                debug_handle_ref_format(cmp_ai_base[bidx].mech_handle, mech_ref, sizeof(mech_ref));
                AI_LOG(AI_LOG_TASK,
                       "[%d] base forward ally_report: target handle is not a mech (%s)",
                       bidx, mech_ref);
                continue;
            }

            if (cmp_perception_inbox_push(mech_idx, &ev)) {
                char mech_ref[128] = {0};
                debug_handle_ref_format(cmp_ai_base[bidx].mech_handle, mech_ref, sizeof(mech_ref));
                AI_LOG(AI_LOG_TASK, "[%d] base forwarded ally_report -> %s",
                       bidx, mech_ref);
            } else {
                char mech_ref[128] = {0};
                debug_handle_ref_format(cmp_ai_base[bidx].mech_handle, mech_ref, sizeof(mech_ref));
                AI_LOG(AI_LOG_TASK, "[%d] base failed to forward ally_report -> %s",
                       bidx, mech_ref);
            }
        }
    }
}

/* ── System main loop ──────────────────────────────────────────────────── */
static void sys_ai_task_tick_impl(float dt)
{
    (void)dt;

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        const ComponentMask req = CMP_MASK(CMP_AI_TASK) | CMP_MASK(CMP_AI_ROLE)
                                | CMP_MASK(CMP_AI_STATE) | CMP_MASK(CMP_AI_FACTS)
                                | CMP_MASK(CMP_AI_TASK_META) | CMP_MASK(CMP_POS);
        if ((ecs_mask[idx] & req) != req) continue;
        if (ecs_empable_is_disabled_idx(idx)) continue;

        cmp_ai_role_t*      role  = &cmp_ai_role[idx];
        cmp_ai_task_t*      task  = &cmp_ai_task[idx];
        cmp_ai_state_t*     ai    = &cmp_ai_state[idx];
        cmp_ai_facts_t*     facts = &cmp_ai_facts[idx];
        cmp_ai_task_meta_t* meta  = &cmp_ai_task_meta[idx];

        switch (role->role) {
            case AI_ROLE_THIEF:
                if (task->type == AI_TASK_NONE) task->type = AI_TASK_THIEF_PATROL;
                if (task->type >= AI_TASK_THIEF_PATROL && task->type <= AI_TASK_THIEF_HIDE)
                    ai_task_thief_tick(idx, ai, facts, task, meta, dt);
                break;

            case AI_ROLE_DRONE:
                if (task->type == AI_TASK_NONE) task->type = AI_TASK_DRONE_PATROL;
                if (task->type >= AI_TASK_DRONE_PATROL && task->type <= AI_TASK_DRONE_RETURN)
                    ai_task_drone_tick(idx, ai, facts, task, meta, dt);
                break;

            case AI_ROLE_MECH:
                if (task->type == AI_TASK_NONE) task->type = AI_TASK_MECH_WAIT;
                if (task->type >= AI_TASK_MECH_WAIT && task->type <= AI_TASK_MECH_HUNT)
                    ai_task_mech_tick(idx, ai, facts, task, meta, dt);
                break;

            case AI_ROLE_GUARD:
                break;

            default:
                break;
        }
    }

    sys_ai_base_forward_reports();
}

SYSTEMS_ADAPT_DT(sys_ai_task_tick_adapt, sys_ai_task_tick_impl)
