#include "unity.h"

#include "game/ecs/ecs_game.h"
#include "engine/ecs/ecs_physics.h"
#include "engine/core/input/input.h"
#include "game/game_actions.h"

void sys_player_controller(float dt, const input_t* in);
void sys_nav_intent_update(float dt);
void sys_nav_follow_path(float dt);
void sys_ai_chaser_impl(float dt);
void sys_physics_integrate_impl(float dt);

void ecs_system_domains_stub_reset(void);
extern bool g_world_has_los;
extern bool g_world_walkable;
extern int g_world_resolve_axis_calls;
extern int g_phys_create_calls;
extern ecs_entity_t g_player;
extern nav_result_t g_nav_stub_result;
extern nav_path_t g_nav_stub_path;

void setUp(void)
{
    ecs_system_domains_stub_reset();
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

    TEST_ASSERT_EQUAL_INT(1, g_phys_create_calls);
    TEST_ASSERT_TRUE(cmp_phys_body[0].created);
}

void test_sys_ai_chaser_waits_for_visibility_delay_then_chases(void)
{
    ecs_gen[0] = 1;
    ecs_gen[1] = 1;
    ecs_mask[0] = CMP_MASK(CMP_AI_CHASER) | CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL);
    ecs_mask[1] = CMP_MASK(CMP_POS);
    cmp_pos[0] = (cmp_position_t){ 0.0f, 0.0f };
    cmp_pos[1] = (cmp_position_t){ 30.0f, 0.0f };
    cmp_vel[0].facing.facingDir = DIR_EAST;
    g_player = (ecs_entity_t){ 1, 1 };
    cmp_add_ai_chaser((ecs_entity_t){ 0, 1 }, 160.0f, 90.0f, 0.5f, 6.0f);

    sys_ai_chaser_impl(0.25f);
    TEST_ASSERT_EQUAL_INT(AI_CHASER_STATE_IDLE, cmp_ai_chaser[0].state);
    TEST_ASSERT_FALSE((ecs_mask[0] & CMP_MASK(CMP_NAV_INTENT)) != 0 && cmp_nav_intent[0].status != NAV_INTENT_NONE);

    sys_ai_chaser_impl(0.30f);
    TEST_ASSERT_EQUAL_INT(AI_CHASER_STATE_CHASE, cmp_ai_chaser[0].state);
    TEST_ASSERT_TRUE((ecs_mask[0] & CMP_MASK(CMP_NAV_INTENT)) != 0);
    TEST_ASSERT_EQUAL_INT(NAV_INTENT_PENDING, cmp_nav_intent[0].status);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 30.0f, cmp_nav_intent[0].goal_x);
}

void test_sys_ai_chaser_investigates_then_returns_home(void)
{
    ecs_gen[0] = 1;
    ecs_gen[1] = 1;
    ecs_mask[0] = CMP_MASK(CMP_AI_CHASER) | CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL);
    ecs_mask[1] = CMP_MASK(CMP_POS);
    cmp_pos[0] = (cmp_position_t){ 0.0f, 0.0f };
    cmp_pos[1] = (cmp_position_t){ 30.0f, 0.0f };
    cmp_vel[0].facing.facingDir = DIR_EAST;
    g_player = (ecs_entity_t){ 1, 1 };
    cmp_add_ai_chaser((ecs_entity_t){ 0, 1 }, 160.0f, 90.0f, 0.0f, 6.0f);

    sys_ai_chaser_impl(0.01f);
    TEST_ASSERT_EQUAL_INT(AI_CHASER_STATE_CHASE, cmp_ai_chaser[0].state);

    g_world_has_los = false;
    sys_ai_chaser_impl(0.01f);
    TEST_ASSERT_EQUAL_INT(AI_CHASER_STATE_INVESTIGATE, cmp_ai_chaser[0].state);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 30.0f, cmp_ai_chaser[0].last_seen_x);

    cmp_nav_intent[0].status = NAV_INTENT_REACHED;
    sys_ai_chaser_impl(0.01f);
    TEST_ASSERT_EQUAL_INT(AI_CHASER_STATE_RETURN_HOME, cmp_ai_chaser[0].state);

    cmp_nav_intent[0].status = NAV_INTENT_REACHED;
    sys_ai_chaser_impl(0.01f);
    TEST_ASSERT_EQUAL_INT(AI_CHASER_STATE_IDLE, cmp_ai_chaser[0].state);
    TEST_ASSERT_EQUAL_INT(NAV_INTENT_NONE, cmp_nav_intent[0].status);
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
