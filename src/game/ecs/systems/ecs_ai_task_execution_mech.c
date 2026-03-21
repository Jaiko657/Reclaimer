#include "game/ecs/ecs_game.h"
#include "game/ecs/systems/ecs_ai_task_internal.h"
#include "game/services/navigation/location_point.h"

#include "engine/ecs/core/ecs_core.h"
#include "engine/world/world_areas.h"

#include <math.h>

#define MECH_ARRIVAL_RADIUS_PX       30.0f
#define MECH_SEARCH_ROOM_INSET       24.0f
#define MECH_SEARCH_NAV_FAIL_GIVE_UP 10
#define MECH_ENGAGE_STOP_RANGE_PX    40.0f

static void mech_stop(ecs_entity_t e, int idx)
{
    cmp_nav_plan_clear(e);
    cmp_nav_intent_clear(e);
    if ((ecs_mask[idx] & CMP_MASK(CMP_VEL)) != 0) {
        cmp_vel[idx].x = 0.0f;
        cmp_vel[idx].y = 0.0f;
    }
}

static void ai_mech_sleep_tick(int idx, ecs_entity_t e)
{
    mech_stop(e, idx);
}

static void ai_mech_go_to_report_tick(int idx, ecs_entity_t e,
                                       ai_task_mech_go_to_report_t* task)
{
    if (task->arrived) {
        mech_stop(e, idx);
        return;
    }

    if (!location_point_strategic_valid(&task->report_loc)) {
        mech_stop(e, idx);
        return;
    }

    cmp_nav_plan_set_goal_with_rule(e, task->report_loc, NAV_GOAL_REACHABLE_NEAR_POINT);

    float rx = 0.0f, ry = 0.0f;
    if (!location_point_resolve_for_nav(&task->report_loc, &rx, &ry)) return;

    float dx = rx - cmp_pos[idx].x;
    float dy = ry - cmp_pos[idx].y;
    if (dx * dx + dy * dy < MECH_ARRIVAL_RADIUS_PX * MECH_ARRIVAL_RADIUS_PX) {
        task->arrived = true;
        mech_stop(e, idx);
    }
}

static void ai_mech_search_report_tick(int idx, ecs_entity_t e,
                                        ai_role_global_t* global,
                                        ai_task_mech_search_report_t* task,
                                        float dt)
{
    task->search_timer += dt;
    if (task->search_timer >= task->search_duration_sec) {
        task->search_done = true;
        mech_stop(e, idx);
        return;
    }

    cmp_nav_intent_t* nav = &cmp_nav_intent[idx];
    room_id_t room = (room_id_t)task->search_room;

    if (task->search_active && nav->status == NAV_INTENT_FAILED) {
        if (nav->fail_count >= MECH_SEARCH_NAV_FAIL_GIVE_UP) {
            task->search_active = false;
            mech_stop(e, idx);
        } else {
            nav->status = NAV_INTENT_PENDING;
            nav_path_reset(&nav->path);
        }
        return;
    }

    if (task->search_active) {
        float dx = task->search_x - cmp_pos[idx].x;
        float dy = task->search_y - cmp_pos[idx].y;
        if (dx * dx + dy * dy <= 1.0f) {
            task->search_active = false;
            mech_stop(e, idx);
            return;
        }
        nav->stuck_timeout_sec   = 3.5f;
        nav->repath_cooldown_sec = 0.4f;
        cmp_nav_plan_set_goal_with_rule(
            e,
            location_point_room(room, task->search_x, task->search_y),
            NAV_GOAL_REACHABLE_NEAR_POINT);
        return;
    }

    float sx = 0.0f, sy = 0.0f;
    if (!world_areas_room_random_point(room, &global->rng_state, MECH_SEARCH_ROOM_INSET, &sx, &sy)) {
        mech_stop(e, idx);
        return;
    }

    task->search_x = sx;
    task->search_y = sy;
    task->search_active = true;
    nav->stuck_timeout_sec   = 3.5f;
    nav->repath_cooldown_sec = 0.4f;
    cmp_nav_plan_set_goal_with_rule(
        e,
        location_point_room(room, task->search_x, task->search_y),
        NAV_GOAL_REACHABLE_NEAR_POINT);
}

static void ai_mech_engaging_tick(int idx, ecs_entity_t e,
                                   ai_task_mech_engaging_t* task)
{
    const cmp_ai_facts_t* facts = &cmp_ai_facts[idx];

    if (facts->sight.visible_now && facts->sight.visible_target_loc.has_position) {
        task->target_loc = facts->sight.visible_target_loc;
        task->lost_track = false;

        float rx = 0.0f, ry = 0.0f;
        if (location_point_resolve_for_nav(&task->target_loc, &rx, &ry)) {
            float dx = rx - cmp_pos[idx].x;
            float dy = ry - cmp_pos[idx].y;
            float stop_sq = task->stop_range_px * task->stop_range_px;
            if (dx * dx + dy * dy <= stop_sq) {
                mech_stop(e, idx);
            } else {
                cmp_nav_plan_set_goal_with_rule(e, task->target_loc, NAV_GOAL_REACHABLE_NEAR_POINT);
            }
        } else {
            cmp_nav_plan_set_goal_with_rule(e, task->target_loc, NAV_GOAL_REACHABLE_NEAR_POINT);
        }
        return;
    }

    /* Player not visible — go to last seen location. */
    if (facts->sight.has_last_seen &&
        location_point_strategic_valid(&facts->sight.last_seen_loc)) {

        float rx = 0.0f, ry = 0.0f;
        if (!location_point_resolve_for_nav(&facts->sight.last_seen_loc, &rx, &ry)) {
            task->lost_track = true;
            mech_stop(e, idx);
            return;
        }

        float dx = rx - cmp_pos[idx].x;
        float dy = ry - cmp_pos[idx].y;
        if (dx * dx + dy * dy < MECH_ARRIVAL_RADIUS_PX * MECH_ARRIVAL_RADIUS_PX) {
            task->lost_track = true;
            mech_stop(e, idx);
        } else {
            cmp_nav_plan_set_goal_with_rule(
                e, facts->sight.last_seen_loc, NAV_GOAL_REACHABLE_NEAR_POINT);
        }
        return;
    }

    /* No last seen info — give up immediately. */
    task->lost_track = true;
    mech_stop(e, idx);
}

void ai_task_execution_mech_tick(int idx, float dt)
{
    ecs_entity_t e = handle_from_index(idx);
    cmp_ai_task_t* task = &cmp_ai_task[idx];
    ai_role_global_t* global = &cmp_ai_role[idx].global;

    switch (task->type) {
        case AI_TASK_MECH_SLEEP:
            ai_mech_sleep_tick(idx, e);
            break;
        case AI_TASK_MECH_GO_TO_REPORT:
            ai_mech_go_to_report_tick(idx, e, &task->mech_go_to_report);
            break;
        case AI_TASK_MECH_SEARCH_REPORT:
            ai_mech_search_report_tick(idx, e, global, &task->mech_search_report, dt);
            break;
        case AI_TASK_MECH_ENGAGING:
            ai_mech_engaging_tick(idx, e, &task->mech_engaging);
            break;
        default:
            mech_stop(e, idx);
            break;
    }
}
