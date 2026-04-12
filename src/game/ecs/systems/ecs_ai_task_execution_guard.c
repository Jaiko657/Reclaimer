#include "game/ecs/ecs_game.h"
#include "game/ecs/systems/ecs_ai_task_internal.h"
#include "game/services/navigation/location_point.h"

#include "engine/ecs/core/ecs_core.h"

#define GUARD_ENGAGE_STOP_RANGE_PX  32.0f
#define GUARD_ENGAGE_ARRIVAL_PX     30.0f

static void guard_stop(ecs_entity_t e, int idx)
{
    cmp_nav_plan_clear(e);
    cmp_nav_intent_clear(e);
    if ((ecs_mask[idx] & CMP_MASK(CMP_VEL)) != 0) {
        cmp_vel[idx].x = 0.0f;
        cmp_vel[idx].y = 0.0f;
    }
}

static void ai_guard_engaging_tick(int idx, ecs_entity_t e,
                                   ai_task_guard_engaging_t* task)
{
    const cmp_ai_facts_t* facts = &cmp_ai_facts[idx];

    if (facts->sight.visible_now && facts->sight.visible_target_loc.has_position) {
        task->target_loc = facts->sight.visible_target_loc;
        task->lost_track = false;

        float rx = 0.0f, ry = 0.0f;
        if (location_point_resolve_for_nav(&task->target_loc, &rx, &ry)) {
            float dx = rx - cmp_pos[idx].x;
            float dy = ry - cmp_pos[idx].y;
            float stop_sq = GUARD_ENGAGE_STOP_RANGE_PX * GUARD_ENGAGE_STOP_RANGE_PX;
            if (dx * dx + dy * dy <= stop_sq) {
                guard_stop(e, idx);
            } else {
                cmp_nav_plan_set_goal_with_rule(e, task->target_loc, NAV_GOAL_REACHABLE_NEAR_POINT);
            }
        } else {
            cmp_nav_plan_set_goal_with_rule(e, task->target_loc, NAV_GOAL_REACHABLE_NEAR_POINT);
        }
        return;
    }

    if (facts->sight.has_last_seen &&
        location_point_strategic_valid(&facts->sight.last_seen_loc)) {

        float rx = 0.0f, ry = 0.0f;
        if (!location_point_resolve_for_nav(&facts->sight.last_seen_loc, &rx, &ry)) {
            task->lost_track = true;
            guard_stop(e, idx);
            return;
        }

        float dx = rx - cmp_pos[idx].x;
        float dy = ry - cmp_pos[idx].y;
        if (dx * dx + dy * dy < GUARD_ENGAGE_ARRIVAL_PX * GUARD_ENGAGE_ARRIVAL_PX) {
            task->lost_track = true;
            guard_stop(e, idx);
        } else {
            cmp_nav_plan_set_goal_with_rule(
                e, facts->sight.last_seen_loc, NAV_GOAL_REACHABLE_NEAR_POINT);
        }
        return;
    }

    task->lost_track = true;
    guard_stop(e, idx);
}

void ai_task_execution_guard_tick(int idx, float dt)
{
    ecs_entity_t e = handle_from_index(idx);
    cmp_ai_task_t* task = &cmp_ai_task[idx];
    role_global_t* ai = &cmp_role[idx].global;
    const cmp_ai_patrol_t* patrol =
        ((ecs_mask[idx] & CMP_MASK(CMP_AI_PATROL)) != 0) ? &cmp_ai_patrol[idx] : NULL;

    switch (task->type) {
        case AI_TASK_PATROL:
            ai_task_patrol_tick(idx, e, ai, patrol, dt);
            break;
        case AI_TASK_GUARD_ENGAGING:
            ai_guard_engaging_tick(idx, e, &task->guard_engaging);
            break;
        case AI_TASK_NONE:
        default:
            guard_stop(e, idx);
            break;
    }
}
