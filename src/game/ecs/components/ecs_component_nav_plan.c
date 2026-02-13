#include "game/ecs/ecs_game.h"
#include "game/navigation/nav_location.h"

ecs_component_t CMP_NAV_PLAN;
cmp_nav_plan_t cmp_nav_plan[ECS_MAX_ENTITIES];

static void ecs_nav_plan_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_nav_plan[idx] = (cmp_nav_plan_t){0};
    cmp_nav_plan[idx].strategic_goal = nav_location_invalid();
    cmp_nav_plan[idx].two_phase_door = true;
}

void ecs_component_nav_plan_register(void)
{
    CMP_NAV_PLAN = ecs_component_register("NAV_PLAN");
    ecs_register_component_destroy_hook(CMP_NAV_PLAN, ecs_nav_plan_on_destroy);
}

void cmp_add_nav_plan(ecs_entity_t e, float move_speed, float arrival_radius)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    cmp_nav_plan[idx] = (cmp_nav_plan_t){
        .strategic_goal = { .room_id = -1, .has_position = false },
        .strategic_step_index = 0,
        .route_valid = false,
        .segment_goal_active = false,
        .move_speed = move_speed,
        .arrival_radius = arrival_radius,
        .two_phase_door = true,
    };
    ecs_mask[idx] |= CMP_MASK(CMP_NAV_PLAN);
}

void cmp_nav_plan_set_goal(ecs_entity_t e, nav_location_t goal)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAV_PLAN)) == 0) return;

    cmp_nav_plan_t* plan = &cmp_nav_plan[idx];
    if (nav_location_equals(&plan->strategic_goal, &goal))
        return;

    plan->strategic_goal = goal;
    plan->route_valid = false;
}

void cmp_nav_plan_clear(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAV_PLAN)) == 0) return;

    cmp_nav_plan[idx].strategic_goal = nav_location_invalid();
    cmp_nav_plan[idx].route_valid = false;
    cmp_nav_plan[idx].segment_goal_active = false;
}
