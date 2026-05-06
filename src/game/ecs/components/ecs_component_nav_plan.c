#include "game/ecs/ecs_game.h"
#include "game/services/navigation/location_point.h"

ecs_component_t CMP_NAV_PLAN;
cmp_nav_plan_t cmp_nav_plan[ECS_MAX_ENTITIES];

#define NAV_PLAN_MOVING_GOAL_REPATH_PX 32.0f

static bool nav_plan_route_still_targets_goal_area(const cmp_nav_plan_t* plan,
                                                   const location_point_t* goal)
{
    if (!plan || !goal) return false;
    if (!plan->route_valid || !plan->strategic_route.reachable)
        return false;
    if (plan->strategic_route.count <= 0)
        return false;

    room_id_t goal_room = location_area_room_for_graph(&goal->area);
    const room_graph_step_t* last =
        &plan->strategic_route.steps[plan->strategic_route.count - 1];
    return last->room_id == (int)goal_room;
}

static void ecs_nav_plan_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_nav_plan[idx] = (cmp_nav_plan_t){0};
    cmp_nav_plan[idx].strategic_goal = location_point_invalid();
    cmp_nav_plan[idx].two_phase_door = true;
    cmp_nav_plan[idx].goal_rule = NAV_GOAL_EXACT_POINT;
}

void ecs_component_nav_plan_register(void)
{
    CMP_NAV_PLAN = ecs_component_register("NAV_PLAN");
    ecs_register_component_destroy_hook(CMP_NAV_PLAN, ecs_nav_plan_on_destroy);
}

void cmp_add_nav_plan(ecs_entity_t e, float move_speed)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    cmp_nav_plan[idx] = (cmp_nav_plan_t){
        .strategic_goal = location_point_invalid(),
        .strategic_step_index = 0,
        .route_valid = false,
        .segment_goal_active = false,
        .move_speed = move_speed,
        .two_phase_door = true,
        .goal_rule = NAV_GOAL_EXACT_POINT,
    };
    ecs_mask[idx] |= CMP_MASK(CMP_NAV_PLAN);
}

void cmp_nav_plan_set_goal(ecs_entity_t e, location_point_t goal)
{
    cmp_nav_plan_set_goal_with_rule(e, goal, NAV_GOAL_EXACT_POINT);
}

void cmp_nav_plan_set_goal_with_rule(ecs_entity_t e, location_point_t goal, nav_goal_rule_t rule)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAV_PLAN)) == 0) return;

    cmp_nav_plan_t* plan = &cmp_nav_plan[idx];
    if (location_point_equals(&plan->strategic_goal, &goal)
        && plan->goal_rule == rule)
        return;

    bool preserve_route = false;
    if (plan->goal_rule == rule
        && location_area_equals(&plan->strategic_goal.area, &goal.area)
        && nav_plan_route_still_targets_goal_area(plan, &goal)) {
        preserve_route = true;
    }

    plan->strategic_goal = goal;
    plan->goal_rule = rule;
    if (!preserve_route) {
        plan->route_valid = false;
        plan->segment_goal_active = false;
    } else if (plan->segment_goal_active && goal.has_position) {
        float dx = goal.x - plan->segment_goal_x;
        float dy = goal.y - plan->segment_goal_y;
        float repath_sq = NAV_PLAN_MOVING_GOAL_REPATH_PX * NAV_PLAN_MOVING_GOAL_REPATH_PX;
        if (dx * dx + dy * dy >= repath_sq) {
            plan->segment_goal_active = false;
        }
    }
}

void cmp_nav_plan_clear(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAV_PLAN)) == 0) return;

    cmp_nav_plan[idx].strategic_goal = location_point_invalid();
    cmp_nav_plan[idx].route_valid = false;
    cmp_nav_plan[idx].segment_goal_active = false;
    cmp_nav_plan[idx].goal_rule = NAV_GOAL_EXACT_POINT;
}
