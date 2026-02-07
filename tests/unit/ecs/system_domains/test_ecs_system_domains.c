#include "unity.h"

#include "game/ecs/ecs_game.h"
#include "engine/ecs/ecs_physics.h"
#include "engine/core/input/input.h"
#include "game/game_actions.h"

void sys_player_controller(float dt, const input_t* in);
void sys_physics_integrate_impl(float dt);

void ecs_system_domains_stub_reset(void);
extern bool g_world_has_los;
extern bool g_world_walkable;
extern int g_world_resolve_axis_calls;
extern int g_phys_create_calls;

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
