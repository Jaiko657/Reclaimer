#include "game/ecs/ecs_game.h"
#include "game/navigation/location_point.h"
#include "game/ai/ai_debug.h"
#include "game/debug/debug_handle_ref.h"

#include "engine/ecs/ecs_core.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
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

/* ── Thief task logic ──────────────────────────────────────────────────── */
static void ai_task_thief_tick(int idx, cmp_ai_state_t* ai, cmp_ai_facts_t* facts,
                               cmp_ai_task_t* task, cmp_ai_task_meta_t* meta)
{
    if (!task) return;
    ai_task_thief_t* tt = &task->thief;

    /* Handle suspension — skip execution until resumed. */
    if (meta->status == AI_TASK_STATUS_SUSPENDED) {
        meta->status = AI_TASK_STATUS_RUNNING;
        meta->resume_requested = false;
        AI_LOG(AI_LOG_TASK, "[%d] task THIEF resumed from suspension", idx);
    }

    switch (tt->type) {
        case AI_TASK_THIEF_SEEK:
            meta->status = AI_TASK_STATUS_RUNNING;
            task_clear_policy(idx);
            /* Look for TARDAS in sight range using target_mask */
            if (facts->can_see_target) {
                int seen_idx = ent_index_checked(facts->seen_target);
                if (seen_idx >= 0 && ecs_alive_idx(seen_idx)) {
                    tt->target = facts->seen_target;
                    tt->type = AI_TASK_THIEF_APPROACH;
                    facts->target       = facts->last_seen_loc;
                    facts->target_valid = location_point_strategic_valid(&facts->target);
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
                    float d2 = dx * dx + dy * dy;

                    if (d2 < 50.0f * 50.0f) {
                        /* Arrived — lock perception during steal */
                        tt->type = AI_TASK_THIEF_STEAL;
                        task_set_policy(idx, PERCEPT_MASK_ALL, TASK_POLICY_DROP);
                        facts->can_see_target = false;
                    } else {
                        facts->target       = location_point_from_world(tx, ty);
                        facts->target_valid = location_point_strategic_valid(&facts->target);
                    }
                } else {
                    tt->type    = AI_TASK_THIEF_SEEK;
                    tt->target  = ecs_null();
                    task_clear_policy(idx);
                }
            }
            break;

        case AI_TASK_THIEF_STEAL:
            /* Find nearest dead-end room to carry stolen goods to */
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
                    tt->type = AI_TASK_THIEF_RELOCATE;
                    /* DEFER sight events during relocation — replay them when done. */
                    task_set_policy(idx, PERCEPT_MASK_SIGHT, TASK_POLICY_DEFER);
                    facts->can_see_target = false;
                } else {
                    tt->type = AI_TASK_THIEF_DROP;
                    task_clear_policy(idx);
                }
            } else {
                tt->type = AI_TASK_THIEF_DROP;
                task_clear_policy(idx);
            }
            break;

        case AI_TASK_THIEF_RELOCATE:
            /* Navigate to dead-end room; on arrival, drop */
            if (!facts->target_valid) {
                tt->type = AI_TASK_THIEF_DROP;
                /* Policy clears and deferred events flush via arbitrator on COMPLETED. */
                meta->status = AI_TASK_STATUS_COMPLETED;
                AI_LOG(AI_LOG_TASK, "[%d] task THIEF_RELOCATE -> THIEF_DROP (completed)", idx);
            }
            break;

        case AI_TASK_THIEF_DROP:
            /* Drop stolen resource, back to SEEK */
            tt->type   = AI_TASK_THIEF_SEEK;
            tt->target = ecs_null();
            task_clear_policy(idx);
            meta->status = AI_TASK_STATUS_COMPLETED;
            AI_LOG(AI_LOG_TASK, "[%d] task THIEF_DROP -> THIEF_SEEK (completed)", idx);
            break;

        default:
            tt->type = AI_TASK_THIEF_SEEK;
            break;
    }

    (void)ai;
}

/* ── Drone task logic ──────────────────────────────────────────────────── */
static void ai_task_drone_tick(int idx, cmp_ai_state_t* ai, cmp_ai_facts_t* facts,
                               cmp_ai_task_t* task, cmp_ai_task_meta_t* meta, float dt_sec)
{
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
                        drone->type        = AI_TASK_DRONE_RADIO;
                        drone->report_latched = true;
                        location_point_t base_loc =
                            location_point_from_world(cmp_pos[base_idx].x,
                                                      cmp_pos[base_idx].y);
                        char base_ref[128] = {0};
                        debug_handle_ref_format(drone->base, base_ref, sizeof(base_ref));
                        AI_LOG(AI_LOG_TASK, "[%d] task DRONE_PATROL -> DRONE_RADIO (%s)",
                               idx, base_ref);

                        /* Block sight + ally + sound during radio run — committed to reaching base. */
                        task_set_policy(idx, PERCEPT_MASK_SIGHT | PERCEPT_MASK_ALLY | PERCEPT_MASK_SOUND,
                                        TASK_POLICY_DROP);

                        /* Request FSM transition to INVESTIGATING via the arbitrator. */
                        ai->arb.interrupt_pending    = true;
                        ai->arb.interrupt_from_task  = true;
                        ai->arb.interrupt_target     = AI_STATE_INVESTIGATING;
                        ai->arb.interrupt_nav_target = base_loc;
                        ai->arb.interrupt_nav_valid  = true;
                        ai->arb.interrupt_timeout    = 120.0f;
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

        case AI_TASK_DRONE_RADIO:
            /* Navigate to base; on arrival, push ALLY_REPORT to the base inbox. */
            {
                int base_idx = ent_index_checked(drone->base);
                if (base_idx >= 0 && ecs_alive_idx(base_idx) && (ecs_mask[base_idx] & CMP_MASK(CMP_POS))) {
                    float bx = cmp_pos[base_idx].x;
                    float by = cmp_pos[base_idx].y;
                    float dx = bx - cmp_pos[idx].x;
                    float dy = by - cmp_pos[idx].y;
                    float d2 = dx * dx + dy * dy;

                    /* Must physically arrive near base; same-room is not enough. */
                    if (d2 < 20.0f * 20.0f) {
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

                        /* Resume patrol — signal COMPLETED so arbitrator flushes deferred. */
#if DEBUG_BUILD
                        {
                            char base_ref[128] = {0};
                            debug_handle_ref_format(drone->base, base_ref, sizeof(base_ref));
                            AI_LOG(AI_LOG_TASK,
                                   "[%d] task DRONE_RADIO reached base, queued ally_report to %s count=%d",
                                   idx, base_ref, reports_sent);
                        }
#endif
                        drone->report_cooldown_sec = 5.0f;
                        drone->type     = AI_TASK_DRONE_PATROL;
                        meta->status = AI_TASK_STATUS_COMPLETED;
                    }
                } else {
                    drone->report_cooldown_sec = 1.0f;
                    drone->type     = AI_TASK_DRONE_PATROL;
                    drone->base     = ecs_null();
                    meta->status = AI_TASK_STATUS_COMPLETED;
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

        cmp_ai_role_t*      role  = &cmp_ai_role[idx];
        cmp_ai_task_t*      task  = &cmp_ai_task[idx];
        cmp_ai_state_t*     ai    = &cmp_ai_state[idx];
        cmp_ai_facts_t*     facts = &cmp_ai_facts[idx];
        cmp_ai_task_meta_t* meta  = &cmp_ai_task_meta[idx];

        switch (role->role) {
            case AI_ROLE_THIEF:
                if (task->type == AI_TASK_NONE) task->type = AI_TASK_THIEF_SEEK;
                if (task->type >= AI_TASK_THIEF_SEEK && task->type <= AI_TASK_THIEF_DROP)
                    ai_task_thief_tick(idx, ai, facts, task, meta);
                break;

            case AI_ROLE_DRONE:
                if (task->type == AI_TASK_NONE) task->type = AI_TASK_DRONE_PATROL;
                if (task->type >= AI_TASK_DRONE_PATROL && task->type <= AI_TASK_DRONE_RADIO)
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
