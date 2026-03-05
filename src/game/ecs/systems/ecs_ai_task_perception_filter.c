#include "game/ecs/ecs_game.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/ecs/ecs_core.h"

/* ── Generic task-policy perception filter ────────────────────────────────
 *
 * Runs at priority 58 — after emitters (sight 55, hearing 57) but before
 * the generic processor (59).  Drains the inbox and routes each event
 * according to the active ai_task_policy_t:
 *
 *   allowed events  → re-pushed to main inbox
 *   blocked + DROP  → discarded
 *   blocked + DEFER → saved in the deferred buffer; replayed by the
 *                     arbitrator when the policy clears
 *
 * Tasks set their policy in ecs_ai_task_execution.c at each phase transition.
 * This system has no knowledge of roles or task types.
 * ──────────────────────────────────────────────────────────────────────── */

static void sys_task_perception_filter_impl(float dt)
{
    (void)dt;

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        const ComponentMask req = CMP_MASK(CMP_AI_TASK_META)
                                | CMP_MASK(CMP_PERCEPTION_INBOX);
        if ((ecs_mask[idx] & req) != req) continue;

        const ai_task_policy_t* pol = &cmp_ai_task_meta[idx].policy;
        if (!pol->active) continue; /* no active policy — pass everything through */

        /* Drain inbox into a local buffer, routing blocked events. */
        perception_event_t buf[PERCEPTION_INBOX_CAP];
        int keep_count = 0;

        perception_event_t ev;
        while (cmp_perception_inbox_pop(idx, &ev)) {
            bool blocked = (pol->blocked_mask & PERCEPT_MASK(ev.type)) != 0;
            if (blocked) {
                if (pol->blocked_action == TASK_POLICY_DEFER)
                    cmp_perception_inbox_push_deferred(idx, &ev);
                /* DROP: event is simply not re-pushed */
            } else {
                if (keep_count < PERCEPTION_INBOX_CAP)
                    buf[keep_count++] = ev;
            }
        }

        /* Re-push allowed events. */
        for (int i = 0; i < keep_count; ++i)
            cmp_perception_inbox_push(idx, &buf[i]);
    }
}

SYSTEMS_ADAPT_DT(sys_task_perception_filter_adapt, sys_task_perception_filter_impl)
