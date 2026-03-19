#include "game/ecs/ecs_game.h"
#include "game/ecs/systems/ecs_ai_task_internal.h"
#include "game/services/navigation/location_point.h"

#include "engine/ecs/core/ecs_core.h"
#include "engine/world/world_areas.h"

#include <math.h>

static void ai_plan_nav_location(ecs_entity_t e, const location_point_t* loc, nav_goal_rule_t rule)
{
    if (!loc || !location_point_strategic_valid(loc)) {
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
        return;
    }
    cmp_nav_plan_set_goal_with_rule(e, *loc, rule);
}

static void ai_task_drone_spot_tick(int idx, ecs_entity_t e, cmp_ai_task_t* task, float dt)
{
    ai_task_drone_spot_pause_t* spot = &task->spot_pause;
    const float k_drone_spot_duration_sec = 1.0f;
    const float k_drone_spot_pulse_rad_sec = 6.0f * 2.0f * 3.14159265f;

    cmp_nav_plan_clear(e);
    cmp_nav_intent_clear(e);
    if ((ecs_mask[idx] & CMP_MASK(CMP_VEL)) != 0) {
        cmp_vel[idx].x = 0.0f;
        cmp_vel[idx].y = 0.0f;
    }

    if ((ecs_mask[idx] & CMP_MASK(CMP_SPR)) != 0) {
        bool pulse_on = sinf(spot->current_time_sec * k_drone_spot_pulse_rad_sec) > 0.0f;
        if (pulse_on) {
            cmp_spr[idx].fx.highlighted = true;
            cmp_spr[idx].fx.highlight_color = (gfx_color){ .r = 1.0f, .g = 0.1f, .b = 0.1f, .a = 1.0f };
            cmp_spr[idx].fx.highlight_thickness = 2;
        }
    }

    if (spot->max_time_sec <= 0.0f) spot->max_time_sec = k_drone_spot_duration_sec;
    if (!spot->done_spot) {
        spot->current_time_sec += dt;
        if (spot->current_time_sec >= spot->max_time_sec) {
            spot->current_time_sec = spot->max_time_sec;
            spot->done_spot = true;
        }
    }
}

static void ai_task_drone_radio_tick(int idx, ecs_entity_t e, cmp_ai_task_t* task,
                                     const ai_role_drone_transient_t* tr)
{
    ai_task_drone_go_to_base_t* radio = &task->go_to_base;
    const float k_drone_arrival_radius_px = 20.0f;

    /* Execution never changes task type. If the base is unreachable, we simply
       stop planning nav and let selection notice and return to PATROL. */
    int base_idx = ent_index_checked(tr->base);
    if (!(base_idx >= 0 && ecs_alive_idx(base_idx) && (ecs_mask[base_idx] & CMP_MASK(CMP_POS)))) {
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
        return;
    }

    /* Already finished the radio hand-off this mission — hold position and let
       selection pick the next task on its tick. */
    if (radio->done_radio) {
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
        return;
    }

    location_point_t base_loc = location_point_from_world(cmp_pos[base_idx].x, cmp_pos[base_idx].y);
    ai_plan_nav_location(e, &base_loc, NAV_GOAL_EXACT_POINT);

    float dx = cmp_pos[base_idx].x - cmp_pos[idx].x;
    float dy = cmp_pos[base_idx].y - cmp_pos[idx].y;
    if (dx * dx + dy * dy >= k_drone_arrival_radius_px * k_drone_arrival_radius_px) return;

    if ((ecs_mask[base_idx] & CMP_MASK(CMP_PERCEPTION_INBOX)) != 0) {
        perception_event_t ev = {0};
        ev.ally_report.type = PERCEPT_EVENT_ALLY_REPORT;
        ev.ally_report.reporter = handle_from_index(idx);
        ev.ally_report.subject = tr->sighted;
        ev.ally_report.location = tr->sighted_loc;
        (void)cmp_perception_inbox_push(base_idx, &ev);
    }

    radio->done_radio = true;
}

static void ai_task_drone_wait_tick(ecs_entity_t e, cmp_ai_task_t* task, float dt)
{
    ai_task_drone_wait_at_base_t* wait = &task->wait_at_base;
    cmp_nav_plan_clear(e);
    cmp_nav_intent_clear(e);

    if (wait->max_time_sec <= 0.0f) wait->max_time_sec = 20.0f;
    if (!wait->done_wait) {
        wait->current_time_sec += dt;
        if (wait->current_time_sec >= wait->max_time_sec) {
            wait->current_time_sec = wait->max_time_sec;
            wait->done_wait = true;
        }
    }
}

static void ai_task_drone_return_tick(int idx, ecs_entity_t e, cmp_ai_task_t* task,
                                      const ai_role_drone_transient_t* tr)
{
    ai_task_drone_return_home_t* ret = &task->return_home;
    const float k_drone_arrival_radius_px = 20.0f;

    /* No valid return target or already arrived: hold position. Selection
       handles the transition back to PATROL on its next tick. */
    if (!tr->return_loc_valid || ret->arrived) {
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
        return;
    }

    ai_plan_nav_location(e, &tr->return_loc, NAV_GOAL_EXACT_POINT);

    float rx = 0.0f, ry = 0.0f;
    if (location_point_resolve_for_nav(&tr->return_loc, &rx, &ry)) {
        float dx = rx - cmp_pos[idx].x;
        float dy = ry - cmp_pos[idx].y;
        if (dx * dx + dy * dy < k_drone_arrival_radius_px * k_drone_arrival_radius_px) {
            ret->arrived = true;
        }
    }
}

void ai_task_execution_drone_tick(int idx, float dt)
{
    ecs_entity_t e = handle_from_index(idx);
    cmp_ai_task_t* task = &cmp_ai_task[idx];
    ai_role_global_t* ai = &cmp_ai_role[idx].global;
    ai_role_drone_transient_t* tr = &cmp_ai_role[idx].transient.drone;
    const cmp_ai_patrol_t* patrol =
        ((ecs_mask[idx] & CMP_MASK(CMP_AI_PATROL)) != 0) ? &cmp_ai_patrol[idx] : NULL;

    switch (task->type) {
        case AI_TASK_PATROL:
            ai_task_patrol_tick(idx, e, ai, patrol, dt);
            break;
        case AI_TASK_DRONE_SPOT:
            ai_task_drone_spot_tick(idx, e, task, dt);
            break;
        case AI_TASK_DRONE_RADIO:
            ai_task_drone_radio_tick(idx, e, task, tr);
            break;
        case AI_TASK_DRONE_WAIT:
            ai_task_drone_wait_tick(e, task, dt);
            break;
        case AI_TASK_DRONE_RETURN:
            ai_task_drone_return_tick(idx, e, task, tr);
            break;
        case AI_TASK_NONE:
        default:
            cmp_nav_plan_clear(e);
            cmp_nav_intent_clear(e);
            break;
    }
}
