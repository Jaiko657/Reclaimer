#include "game/ecs/ecs_game.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/ecs/core/ecs_core.h"

/* Runs after sys_perception_process (priority 59) and before sys_ai_task_selection (60).
   Reads each base's ally-report fact and forwards the report into the linked mech's
   perception inbox so the mech can react next frame. */
void sys_ai_base_broadcast(float dt)
{
    (void)dt;

    const ComponentMask req = CMP_MASK(CMP_AI_BASE) | CMP_MASK(CMP_AI_FACTS);

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        if ((ecs_mask[idx] & req) != req) continue;

        const cmp_ai_facts_t* facts = &cmp_ai_facts[idx];
        if (!facts->report.reported_now) continue;
        if (!location_point_strategic_valid(&facts->report.report_loc)) continue;

        ecs_entity_t mech = cmp_ai_base[idx].mech_handle;
        int midx = ent_index_checked(mech);
        if (midx < 0 || !ecs_alive_idx(midx)) continue;
        if ((ecs_mask[midx] & CMP_MASK(CMP_PERCEPTION_INBOX)) == 0) continue;

        perception_event_t ev = {0};
        ev.ally_report.type     = PERCEPT_EVENT_ALLY_REPORT;
        ev.ally_report.reporter = handle_from_index(idx);
        ev.ally_report.subject  = ecs_null();
        ev.ally_report.location = facts->report.report_loc;
        (void)cmp_perception_inbox_push(midx, &ev);
    }
}

SYSTEMS_ADAPT_DT(sys_ai_base_broadcast_adapt, sys_ai_base_broadcast)
