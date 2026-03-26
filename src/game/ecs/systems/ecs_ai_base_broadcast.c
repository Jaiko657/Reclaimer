#include "game/ecs/ecs_game.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/ecs/core/ecs_core.h"

/* Runs after sys_perception_process (priority 58) and before
   sys_security_system_broadcast (priority 60).
   Reads each security node's ally-report fact and forwards the report into the
   linked security system's perception inbox. */
void sys_security_node_broadcast(float dt)
{
    (void)dt;

    const ComponentMask req = CMP_MASK(CMP_SECURITY_NODE) | CMP_MASK(CMP_AI_FACTS);

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        if ((ecs_mask[idx] & req) != req) continue;

        const cmp_ai_facts_t* facts = &cmp_ai_facts[idx];
        if (!facts->report.reported_now) continue;
        if (!location_point_strategic_valid(&facts->report.report_loc)) continue;

        ecs_entity_t ss = cmp_security_node[idx].security_system_handle;
        int ssidx = ent_index_checked(ss);
        if (ssidx < 0 || !ecs_alive_idx(ssidx)) continue;
        if ((ecs_mask[ssidx] & CMP_MASK(CMP_PERCEPTION_INBOX)) == 0) continue;

        perception_event_t ev = {0};
        ev.ally_report.type     = PERCEPT_EVENT_ALLY_REPORT;
        ev.ally_report.reporter = handle_from_index(idx);
        ev.ally_report.subject  = ecs_null();
        ev.ally_report.location = facts->report.report_loc;
        (void)cmp_perception_inbox_push(ssidx, &ev);
    }
}

SYSTEMS_ADAPT_DT(sys_security_node_broadcast_adapt, sys_security_node_broadcast)
