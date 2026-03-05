#include "unity.h"

#include "game/ecs/ecs_game.h"
#include "game/navigation/location_point.h"
#include "game/ecs/ecs_components_game_register_all.h"
#include "engine/ecs/ecs_engine_components.h"
#include "engine/ecs/ecs_core.h"
#include "engine/ecs/ecs_physics.h"
#include "engine/core/input/input.h"
#include "game/game_actions.h"

void sys_player_controller(float dt, const input_t* in);
void sys_nav_intent_update(float dt);
void sys_nav_follow_path(float dt);
void sys_ai_sight_impl(float dt);
void sys_perception_process(float dt);
void sys_ai_task_selection(float dt);
void sys_ai_task_execution(float dt);
void sys_nav_plan_strategic(float dt);
void sys_nav_plan_segment(float dt);
void sys_physics_integrate_impl(float dt);

void ecs_system_domains_stub_reset(void);
extern bool g_world_has_los;
extern bool g_world_walkable;
extern int g_world_resolve_axis_calls;
extern ecs_entity_t g_player;
extern nav_result_t g_nav_stub_result;
extern nav_path_t g_nav_stub_path;
extern int g_forced_room_at_point;
extern bool g_force_no_door_at_point;

static void ai_pipeline_tick(float dt)
{
    sys_ai_sight_impl(dt);
    sys_perception_process(dt);
    sys_ai_task_selection(dt);
    sys_ai_task_execution(dt);
    sys_nav_plan_strategic(dt);
    sys_nav_plan_segment(dt);
    sys_nav_intent_update(dt);
}

void setUp(void)
{
    ecs_system_domains_stub_reset();
    ecs_init();
    ecs_engine_register_components();
    ecs_components_game_register_all();
    input_actions_game_register();
}

void tearDown(void)
{
}

void test_sys_player_controller_updates_velocity_and_facing(void)
{
    ecs_gen[0] = 1;
    ecs_mask[0] = CMP_MASK(CMP_PLAYER) | CMP_MASK(CMP_VEL);
    cmp_vel[0].facing = (smoothed_facing_t){
        .rawDir = DIR_SOUTH,
        .facingDir = DIR_SOUTH,
        .candidateDir = DIR_SOUTH,
        .candidateTime = 0.0f
    };

    input_t in = {0};
    in.down = (1ull << ACT_RIGHT);

    sys_player_controller(0.05f, &in);

    TEST_ASSERT_FLOAT_WITHIN(0.001f, 120.0f, cmp_vel[0].x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, cmp_vel[0].y);
    TEST_ASSERT_EQUAL_INT(DIR_EAST, cmp_vel[0].facing.rawDir);
    TEST_ASSERT_EQUAL_INT(DIR_EAST, cmp_vel[0].facing.facingDir);
}

void test_sys_physics_integrate_applies_velocity_and_clears(void)
{
    ecs_gen[0] = 1;
    ecs_mask[0] = CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL) | CMP_MASK(CMP_COL) | CMP_MASK(CMP_PHYS_BODY);
    cmp_pos[0] = (cmp_position_t){ 0.0f, 0.0f };
    cmp_vel[0] = (cmp_velocity_t){ 10.0f, 0.0f, {0} };
    cmp_col[0] = (cmp_collider_t){ 1.0f, 1.0f };
    cmp_phys_body[0] = (cmp_phys_body_t){ .type = PHYS_DYNAMIC, .mass = 1.0f, .inv_mass = 1.0f, .created = true };

    sys_physics_integrate_impl(1.0f);

    TEST_ASSERT_FLOAT_WITHIN(0.001f, 10.0f, cmp_pos[0].x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, cmp_pos[0].y);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, cmp_vel[0].x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, cmp_vel[0].y);
    TEST_ASSERT_EQUAL_INT(1, g_world_resolve_axis_calls);
}

void test_sys_physics_integrate_creates_missing_body(void)
{
    ecs_gen[0] = 1;
    ecs_mask[0] = CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL) | CMP_MASK(CMP_PHYS_BODY);
    cmp_pos[0] = (cmp_position_t){ 0.0f, 0.0f };
    cmp_col[0] = (cmp_collider_t){ 1.0f, 1.0f };
    cmp_phys_body[0] = (cmp_phys_body_t){ .type = PHYS_DYNAMIC, .mass = 1.0f, .inv_mass = 1.0f, .created = false };

    sys_physics_integrate_impl(0.1f);

    TEST_ASSERT_TRUE(cmp_phys_body[0].created);
}

void test_sys_ai_sight_visibility_overrides_patrol_or_idle_immediately(void)
{
    ecs_gen[0] = 1;
    ecs_gen[1] = 1;
    ecs_mask[0] = CMP_MASK(CMP_AI_SIGHT) | CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL);
    ecs_mask[1] = CMP_MASK(CMP_POS);
    cmp_pos[0] = (cmp_position_t){ 0.0f, 0.0f };
    cmp_pos[1] = (cmp_position_t){ 30.0f, 0.0f };
    cmp_vel[0].facing.facingDir = DIR_EAST;
    g_player = (ecs_entity_t){ 1, 1 };
    cmp_add_ai_chaser((ecs_entity_t){ 0, 1 }, 160.0f, 90.0f, 0.5f, 6.0f, 0, 0.75f, 1.5f);
    cmp_add_ai_role((ecs_entity_t){ 0, 1 }, AI_ROLE_GUARD);
    cmp_add_ai_task((ecs_entity_t){ 0, 1 });

    ai_pipeline_tick(0.25f);
    TEST_ASSERT_EQUAL_INT(AI_STATE_ENGAGED, cmp_ai_state[0].state);
    TEST_ASSERT_TRUE((ecs_mask[0] & CMP_MASK(CMP_NAV_INTENT)) != 0);
    /* nav_intent_update runs in the same pipeline and promotes PENDING -> ACTIVE when nav succeeds */
    TEST_ASSERT_EQUAL_INT(NAV_INTENT_ACTIVE, cmp_nav_intent[0].status);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 30.0f, cmp_nav_intent[0].goal_x);
}

void test_sys_ai_fsm_loses_player_then_searches_and_returns_home(void)
{
    ecs_gen[0] = 1;
    ecs_gen[1] = 1;
    ecs_mask[0] = CMP_MASK(CMP_AI_SIGHT) | CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL);
    ecs_mask[1] = CMP_MASK(CMP_POS);
    cmp_pos[0] = (cmp_position_t){ 0.0f, 0.0f };
    cmp_pos[1] = (cmp_position_t){ 40.0f, 0.0f };
    cmp_vel[0].facing.facingDir = DIR_EAST;
    g_player = (ecs_entity_t){ 1, 1 };
    cmp_add_ai_chaser((ecs_entity_t){ 0, 1 }, 160.0f, 90.0f, 0.0f, 6.0f, 0, 0.75f, 1.5f);
    cmp_add_ai_role((ecs_entity_t){ 0, 1 }, AI_ROLE_GUARD);
    cmp_add_ai_task((ecs_entity_t){ 0, 1 });

    ai_pipeline_tick(0.01f);
    TEST_ASSERT_EQUAL_INT(AI_STATE_ENGAGED, cmp_ai_state[0].state);

    g_world_has_los = false;
    ai_pipeline_tick(0.01f);
    TEST_ASSERT_EQUAL_INT(AI_STATE_SUSPICIOUS, cmp_ai_state[0].state);
    cmp_ai_state[0].suspicious_timeout = 0.001f;

    ai_pipeline_tick(0.01f);
    TEST_ASSERT_EQUAL_INT(AI_STATE_INVESTIGATING, cmp_ai_state[0].state);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 40.0f, cmp_ai_state[0].last_seen_x);
    TEST_ASSERT_EQUAL_INT(1,
                          (int)location_area_room_for_graph(&cmp_nav_plan[0].strategic_goal.area));

    cmp_pos[0] = (cmp_position_t){ 40.0f, 0.0f };
    cmp_nav_intent[0].status = NAV_INTENT_REACHED;
    ai_pipeline_tick(0.01f);
    TEST_ASSERT_EQUAL_INT(AI_STATE_SEARCHING, cmp_ai_state[0].state);

    cmp_ai_state[0].search_timeout = 0.001f;
    ai_pipeline_tick(0.01f);
    TEST_ASSERT_EQUAL_INT(AI_STATE_RETURNING, cmp_ai_state[0].state);

    cmp_pos[0] = (cmp_position_t){ 0.0f, 0.0f };
    cmp_nav_intent[0].status = NAV_INTENT_REACHED;
    ai_pipeline_tick(0.01f);
    TEST_ASSERT_EQUAL_INT(AI_STATE_PATROL, cmp_ai_state[0].state);
    TEST_ASSERT_EQUAL_INT(NAV_INTENT_NONE, cmp_nav_intent[0].status);
}

void test_sys_ai_investigate_uses_room_interior_before_exact_point(void)
{
    ecs_gen[0] = 1;
    ecs_mask[0] = CMP_MASK(CMP_AI_SIGHT) | CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL);
    cmp_pos[0] = (cmp_position_t){ 8.0f, 16.0f };
    cmp_add_ai_chaser((ecs_entity_t){ 0, 1 }, 160.0f, 90.0f, 0.0f, 6.0f, 0, 0.75f, 1.5f);
    cmp_add_ai_role((ecs_entity_t){ 0, 1 }, AI_ROLE_GUARD);
    cmp_add_ai_task((ecs_entity_t){ 0, 1 });

    cmp_ai_state_set_target((ecs_entity_t){ 0, 1 }, location_point_room(1, 31.0f, 16.0f));
    cmp_ai_task[0].type = AI_TASK_INVESTIGATE;
    cmp_ai_state[0].state = AI_STATE_INVESTIGATING;

    ai_pipeline_tick(0.01f);

    TEST_ASSERT_EQUAL_INT(AI_STATE_INVESTIGATING, cmp_ai_state[0].state);
    TEST_ASSERT_EQUAL_INT(1,
                          (int)location_area_room_for_graph(&cmp_nav_plan[0].strategic_goal.area));
    TEST_ASSERT_TRUE(cmp_nav_plan[0].strategic_goal.has_position);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 40.0f, cmp_nav_plan[0].strategic_goal.x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 16.0f, cmp_nav_plan[0].strategic_goal.y);
}

void test_sys_ai_patrol_picks_room_goal_within_hops(void)
{
    ecs_gen[0] = 1;
    ecs_mask[0] = CMP_MASK(CMP_AI_SIGHT) | CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL);
    cmp_pos[0] = (cmp_position_t){ 8.0f, 16.0f };
    cmp_add_ai_chaser((ecs_entity_t){ 0, 1 }, 160.0f, 90.0f, 0.5f, 6.0f, 1, 0.1f, 0.1f);
    cmp_add_ai_role((ecs_entity_t){ 0, 1 }, AI_ROLE_GUARD);
    cmp_add_ai_task((ecs_entity_t){ 0, 1 });

    ai_pipeline_tick(0.01f);

    TEST_ASSERT_EQUAL_INT(AI_STATE_PATROL, cmp_ai_state[0].state);
    TEST_ASSERT_EQUAL_INT(1,
                          (int)location_area_room_for_graph(&cmp_nav_plan[0].strategic_goal.area));
    TEST_ASSERT_EQUAL_INT(NAV_INTENT_ACTIVE, cmp_nav_intent[0].status);
}

void test_sys_ai_searching_visibility_interrupts_immediately(void)
{
    ecs_gen[0] = 1;
    ecs_gen[1] = 1;
    ecs_mask[0] = CMP_MASK(CMP_AI_SIGHT) | CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL);
    ecs_mask[1] = CMP_MASK(CMP_POS);
    cmp_pos[0] = (cmp_position_t){ 40.0f, 16.0f };
    cmp_pos[1] = (cmp_position_t){ 52.0f, 16.0f };
    g_player = (ecs_entity_t){ 1, 1 };
    cmp_add_ai_chaser((ecs_entity_t){ 0, 1 }, 160.0f, 90.0f, 0.5f, 6.0f, 1, 0.1f, 0.1f);
    cmp_add_ai_role((ecs_entity_t){ 0, 1 }, AI_ROLE_GUARD);
    cmp_add_ai_task((ecs_entity_t){ 0, 1 });

    cmp_ai_task[0].type = AI_TASK_SEARCH;
    cmp_ai_state[0].state = AI_STATE_SEARCHING;
    cmp_ai_state_set_target((ecs_entity_t){ 0, 1 }, location_point_room(1, 52.0f, 16.0f));

    ai_pipeline_tick(0.01f);

    TEST_ASSERT_EQUAL_INT(AI_STATE_ENGAGED, cmp_ai_state[0].state);
    TEST_ASSERT_EQUAL_INT(1,
                          (int)location_area_room_for_graph(&cmp_nav_plan[0].strategic_goal.area));
    TEST_ASSERT_TRUE(cmp_nav_plan[0].strategic_goal.has_position);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 52.0f, cmp_nav_plan[0].strategic_goal.x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 16.0f, cmp_nav_plan[0].strategic_goal.y);
}

void test_sys_nav_plan_segment_advances_when_entity_enters_doorway(void)
{
    ecs_gen[0] = 1;
    ecs_mask[0] = CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL);
    cmp_pos[0] = (cmp_position_t){ 32.0f, 16.0f };
    cmp_add_nav_intent((ecs_entity_t){ 0, 1 });
    cmp_add_nav_plan((ecs_entity_t){ 0, 1 }, 90.0f, 6.0f);

    cmp_nav_plan[0].route_valid = true;
    cmp_nav_plan[0].strategic_goal = location_point_room(1, 40.0f, 16.0f);
    cmp_nav_plan[0].strategic_route.count = 2;
    cmp_nav_plan[0].strategic_route.reachable = true;
    cmp_nav_plan[0].strategic_route.steps[0] = (room_graph_step_t){ .room_id = 0, .connector_id = -1 };
    cmp_nav_plan[0].strategic_route.steps[1] = (room_graph_step_t){ .room_id = 1, .connector_id = 0 };
    cmp_nav_plan[0].strategic_step_index = 0;
    cmp_nav_plan[0].segment_goal_active = true;
    cmp_nav_plan[0].segment_goal_x = 32.0f;
    cmp_nav_plan[0].segment_goal_y = 16.0f;

    cmp_nav_intent[0].status = NAV_INTENT_ACTIVE;
    cmp_nav_intent[0].goal_x = 32.0f;
    cmp_nav_intent[0].goal_y = 16.0f;

    sys_nav_plan_segment(0.0f);

    TEST_ASSERT_EQUAL_INT(1, cmp_nav_plan[0].strategic_step_index);
    TEST_ASSERT_TRUE(cmp_nav_plan[0].segment_goal_active);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 40.0f, cmp_nav_plan[0].segment_goal_x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 16.0f, cmp_nav_plan[0].segment_goal_y);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 40.0f, cmp_nav_intent[0].goal_x);
}

void test_sys_nav_plan_segment_advances_when_entity_is_already_in_next_room(void)
{
    ecs_gen[0] = 1;
    ecs_mask[0] = CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL);
    cmp_pos[0] = (cmp_position_t){ 40.0f, 16.0f };
    cmp_add_nav_intent((ecs_entity_t){ 0, 1 });
    cmp_add_nav_plan((ecs_entity_t){ 0, 1 }, 90.0f, 6.0f);

    cmp_nav_plan[0].route_valid = true;
    cmp_nav_plan[0].strategic_goal = location_point_room(1, 48.0f, 16.0f);
    cmp_nav_plan[0].strategic_route.count = 2;
    cmp_nav_plan[0].strategic_route.reachable = true;
    cmp_nav_plan[0].strategic_route.steps[0] = (room_graph_step_t){ .room_id = 0, .connector_id = -1 };
    cmp_nav_plan[0].strategic_route.steps[1] = (room_graph_step_t){ .room_id = 1, .connector_id = 0 };
    cmp_nav_plan[0].strategic_step_index = 0;
    cmp_nav_plan[0].segment_goal_active = true;
    cmp_nav_plan[0].segment_goal_x = 32.0f;
    cmp_nav_plan[0].segment_goal_y = 16.0f;

    cmp_nav_intent[0].status = NAV_INTENT_ACTIVE;
    cmp_nav_intent[0].goal_x = 32.0f;
    cmp_nav_intent[0].goal_y = 16.0f;

    sys_nav_plan_segment(0.0f);

    TEST_ASSERT_EQUAL_INT(1, cmp_nav_plan[0].strategic_step_index);
    TEST_ASSERT_TRUE(cmp_nav_plan[0].segment_goal_active);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 48.0f, cmp_nav_plan[0].segment_goal_x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 16.0f, cmp_nav_plan[0].segment_goal_y);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 48.0f, cmp_nav_intent[0].goal_x);
}

void test_sys_nav_plan_segment_advances_when_entity_reaches_through_door_point(void)
{
    ecs_gen[0] = 1;
    ecs_mask[0] = CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL);
    cmp_pos[0] = (cmp_position_t){ 40.0f, 16.0f };
    cmp_add_nav_intent((ecs_entity_t){ 0, 1 });
    cmp_add_nav_plan((ecs_entity_t){ 0, 1 }, 90.0f, 6.0f);

    cmp_nav_plan[0].route_valid = true;
    cmp_nav_plan[0].strategic_goal = location_point_room(1, 48.0f, 16.0f);
    cmp_nav_plan[0].strategic_route.count = 2;
    cmp_nav_plan[0].strategic_route.reachable = true;
    cmp_nav_plan[0].strategic_route.steps[0] = (room_graph_step_t){ .room_id = 0, .connector_id = -1 };
    cmp_nav_plan[0].strategic_route.steps[1] = (room_graph_step_t){ .room_id = 1, .connector_id = 0 };
    cmp_nav_plan[0].strategic_step_index = 0;
    cmp_nav_plan[0].segment_goal_active = true;
    cmp_nav_plan[0].segment_goal_x = 40.0f;
    cmp_nav_plan[0].segment_goal_y = 16.0f;

    cmp_nav_intent[0].status = NAV_INTENT_ACTIVE;
    cmp_nav_intent[0].goal_x = 40.0f;
    cmp_nav_intent[0].goal_y = 16.0f;
    cmp_nav_intent[0].arrival_radius = 6.0f;

    g_forced_room_at_point = 0;
    g_force_no_door_at_point = true;

    sys_nav_plan_segment(0.0f);

    TEST_ASSERT_EQUAL_INT(1, cmp_nav_plan[0].strategic_step_index);
    TEST_ASSERT_TRUE(cmp_nav_plan[0].segment_goal_active);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 48.0f, cmp_nav_plan[0].segment_goal_x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 16.0f, cmp_nav_plan[0].segment_goal_y);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 48.0f, cmp_nav_intent[0].goal_x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 16.0f, cmp_nav_intent[0].goal_y);
}

void test_sys_nav_plan_segment_rearms_nav_when_next_goal_is_only_a_short_hop(void)
{
    ecs_gen[0] = 1;
    ecs_mask[0] = CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL);
    cmp_pos[0] = (cmp_position_t){ 40.0f, 16.0f };
    cmp_add_nav_intent((ecs_entity_t){ 0, 1 });
    cmp_add_nav_plan((ecs_entity_t){ 0, 1 }, 90.0f, 6.0f);

    cmp_nav_plan[0].route_valid = true;
    cmp_nav_plan[0].strategic_goal = location_point_room(1, 48.0f, 16.0f);
    cmp_nav_plan[0].strategic_route.count = 2;
    cmp_nav_plan[0].strategic_route.reachable = true;
    cmp_nav_plan[0].strategic_route.steps[0] = (room_graph_step_t){ .room_id = 0, .connector_id = -1 };
    cmp_nav_plan[0].strategic_route.steps[1] = (room_graph_step_t){ .room_id = 1, .connector_id = 0 };
    cmp_nav_plan[0].strategic_step_index = 0;
    cmp_nav_plan[0].segment_goal_active = true;
    cmp_nav_plan[0].segment_goal_x = 40.0f;
    cmp_nav_plan[0].segment_goal_y = 16.0f;

    cmp_nav_intent[0].status = NAV_INTENT_ACTIVE;
    cmp_nav_intent[0].goal_x = 40.0f;
    cmp_nav_intent[0].goal_y = 16.0f;
    cmp_nav_intent[0].arrival_radius = 6.0f;

    g_forced_room_at_point = 0;
    g_force_no_door_at_point = true;

    sys_nav_plan_segment(0.0f);

    TEST_ASSERT_EQUAL_INT(1, cmp_nav_plan[0].strategic_step_index);
    TEST_ASSERT_TRUE(cmp_nav_plan[0].segment_goal_active);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 48.0f, cmp_nav_plan[0].segment_goal_x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 48.0f, cmp_nav_intent[0].goal_x);
    TEST_ASSERT_EQUAL_INT(NAV_INTENT_PENDING, cmp_nav_intent[0].status);
}

void test_sys_nav_plan_segment_advances_when_entity_reaches_connector_center(void)
{
    ecs_gen[0] = 1;
    ecs_mask[0] = CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL);
    cmp_pos[0] = (cmp_position_t){ 32.0f, 16.0f };
    cmp_add_nav_intent((ecs_entity_t){ 0, 1 });
    cmp_add_nav_plan((ecs_entity_t){ 0, 1 }, 90.0f, 6.0f);

    cmp_nav_plan[0].route_valid = true;
    cmp_nav_plan[0].strategic_goal = location_point_room(1, 48.0f, 16.0f);
    cmp_nav_plan[0].strategic_route.count = 2;
    cmp_nav_plan[0].strategic_route.reachable = true;
    cmp_nav_plan[0].strategic_route.steps[0] = (room_graph_step_t){ .room_id = 0, .connector_id = -1 };
    cmp_nav_plan[0].strategic_route.steps[1] = (room_graph_step_t){ .room_id = 1, .connector_id = 0 };
    cmp_nav_plan[0].strategic_step_index = 0;
    cmp_nav_plan[0].segment_goal_active = true;
    cmp_nav_plan[0].segment_goal_x = 32.0f;
    cmp_nav_plan[0].segment_goal_y = 16.0f;

    cmp_nav_intent[0].status = NAV_INTENT_ACTIVE;
    cmp_nav_intent[0].goal_x = 32.0f;
    cmp_nav_intent[0].goal_y = 16.0f;
    cmp_nav_intent[0].arrival_radius = 6.0f;

    sys_nav_plan_segment(0.0f);

    TEST_ASSERT_EQUAL_INT(1, cmp_nav_plan[0].strategic_step_index);
    TEST_ASSERT_TRUE(cmp_nav_plan[0].segment_goal_active);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 48.0f, cmp_nav_plan[0].segment_goal_x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 48.0f, cmp_nav_intent[0].goal_x);
}

void test_sys_nav_intent_update_sets_active_path_on_success(void)
{
    ecs_gen[0] = 1;
    ecs_mask[0] = CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL);
    cmp_pos[0] = (cmp_position_t){ 0.0f, 0.0f };
    cmp_add_nav_intent((ecs_entity_t){ 0, 1 });
    TEST_ASSERT_TRUE(cmp_nav_intent_set_goal_world((ecs_entity_t){ 0, 1 }, 40.0f, 0.0f, 90.0f, 6.0f));

    nav_path_reset(&g_nav_stub_path);
    g_nav_stub_result = NAV_RESULT_OK;
    g_nav_stub_path.point_count = 2;
    g_nav_stub_path.points[0] = (nav_point_t){ 16.0f, 0.0f };
    g_nav_stub_path.points[1] = (nav_point_t){ 40.0f, 0.0f };

    sys_nav_intent_update(0.1f);

    TEST_ASSERT_EQUAL_INT(NAV_INTENT_ACTIVE, cmp_nav_intent[0].status);
    TEST_ASSERT_EQUAL_INT(2, cmp_nav_intent[0].path.point_count);
}

void test_sys_nav_follow_path_sets_velocity_and_marks_reached(void)
{
    ecs_gen[0] = 1;
    ecs_mask[0] = CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL);
    cmp_pos[0] = (cmp_position_t){ 0.0f, 0.0f };
    cmp_vel[0].facing.facingDir = DIR_EAST;
    cmp_add_nav_intent((ecs_entity_t){ 0, 1 });

    cmp_nav_intent[0].status = NAV_INTENT_ACTIVE;
    cmp_nav_intent[0].move_speed = 60.0f;
    cmp_nav_intent[0].arrival_radius = 4.0f;
    cmp_nav_intent[0].goal_x = 20.0f;
    cmp_nav_intent[0].goal_y = 0.0f;
    cmp_nav_intent[0].path.point_count = 1;
    cmp_nav_intent[0].path.points[0] = (nav_point_t){ 20.0f, 0.0f };

    sys_nav_follow_path(0.0f);
    TEST_ASSERT_TRUE(cmp_vel[0].x > 0.0f);

    cmp_pos[0] = (cmp_position_t){ 20.0f, 0.0f };
    sys_nav_follow_path(0.0f);
    TEST_ASSERT_EQUAL_INT(NAV_INTENT_REACHED, cmp_nav_intent[0].status);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, cmp_vel[0].x);
}
