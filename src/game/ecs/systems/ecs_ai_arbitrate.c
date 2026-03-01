#include "game/ecs/ecs_game.h"
#include "game/ai/ai_debug.h"
#include "game/debug/debug_handle_ref.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/ecs/ecs_core.h"

/* ── AI Arbitrator ────────────────────────────────────────────────────────
 *
 * Priority 61 — runs after task tick (60) and before FSM (62).
 *
 * Responsibilities:
 *   1. Convert sound/ally interrupt signals (from perception_process prio 59)
 *      into FSM interrupt requests, respecting the active task policy.
 *   2. Suspend RUNNING tasks when an interrupt is triggered.
 *   3. Flush deferred events when a task phase completes (status COMPLETED).
 *
 * The FSM (prio 62) is the only system that calls ai_fsm_transition and
 * writes ai->state. This system only prepares ai->arb for the FSM to consume.
 *
 * Navigation for ENGAGED is decided in ai_fsm_update_goal (same module as FSM);
 * tasks may clear facts->target_valid and set policy, but plan/intent clearing for
 * task-specific holds (e.g. thief steal beat) is applied there alongside state.
 * ──────────────────────────────────────────────────────────────────────── */

static void sys_ai_arbitrate_impl(float dt)
{
    (void)dt;

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        const ComponentMask req = CMP_MASK(CMP_AI_STATE) | CMP_MASK(CMP_AI_FACTS);
        if ((ecs_mask[idx] & req) != req) continue;
        if (ecs_empable_is_disabled_idx(idx)) continue;

        cmp_ai_state_t*     ai    = &cmp_ai_state[idx];
        cmp_ai_facts_t*     facts = &cmp_ai_facts[idx];
        char self_ref[128] = {0};
        debug_handle_ref_format(handle_from_index(idx), self_ref, sizeof(self_ref));

        bool has_meta = (ecs_mask[idx] & CMP_MASK(CMP_AI_TASK_META)) != 0;
        cmp_ai_task_meta_t* meta  = has_meta ? &cmp_ai_task_meta[idx] : NULL;

        /* ── 1. Task COMPLETED: flush deferred events, clear policy ──────── */
        if (meta && meta->status == AI_TASK_STATUS_COMPLETED) {
            if (meta->policy.active) {
                meta->policy.active = false;
                AI_LOG(AI_LOG_TASK, "[%s] task completed, flushing deferred events", self_ref);
                cmp_perception_inbox_flush_deferred(idx);
            }
            /* Leave status as COMPLETED for one frame so tasks can see it;
               each role's tick resets it (THIEF_HIDE → PATROL, DRONE → PATROL,
               MECH sets IDLE). */
        }

        /* ── 2. Sound/ally interrupt from perception_process ─────────────── */
        if (facts->sound_interrupt_pending) {
            /* If the task already issued an interrupt this frame, sound loses. */
            bool task_already_interrupted = ai->arb.interrupt_pending;

            if (!task_already_interrupted) {
                /* Check policy: if sound events are blocked, skip the interrupt. */
                bool blocked = meta && meta->policy.active &&
                               (meta->policy.blocked_mask & PERCEPT_MASK_SOUND) != 0;

                if (!blocked && ai->state != AI_STATE_ENGAGED) {
                    ai->arb.interrupt_pending    = true;
                    ai->arb.interrupt_from_task  = false;
                    ai->arb.interrupt_target     = AI_STATE_INVESTIGATING;
                    ai->arb.interrupt_nav_target = facts->sound_interrupt_loc;
                    ai->arb.interrupt_nav_valid  = true;
                    ai->arb.interrupt_timeout    = 120.0f;

                    AI_LOG(AI_LOG_INTERRUPT, "[%s] sound interrupt accepted (state=%d)",
                           self_ref, (int)ai->state);
                } else if (blocked) {
                    AI_LOG(AI_LOG_INTERRUPT, "[%s] sound interrupt blocked by policy", self_ref);
                }
            }

            facts->sound_interrupt_pending = false;
        }

        /* ── 3. Suspend RUNNING task when an interrupt is going to the FSM ─ */
        if (ai->arb.interrupt_pending && !ai->arb.interrupt_from_task && meta &&
            meta->status == AI_TASK_STATUS_RUNNING) {
            meta->status = AI_TASK_STATUS_SUSPENDED;
            AI_LOG(AI_LOG_TASK, "[%s] task suspended by interrupt", self_ref);
        }
    }
}

SYSTEMS_ADAPT_DT(sys_ai_arbitrate_adapt, sys_ai_arbitrate_impl)
