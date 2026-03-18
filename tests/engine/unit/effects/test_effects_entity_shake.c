#include "unity.h"

#include "effects_stubs.h"

#include "engine/services/effects/effects.h"
#include "engine/services/effects/effects_internal.h"

#include <math.h>

static void drain_shakes(void)
{
    fx_entity_shakes_tick(1.0e6f);
}

void test_fx_entity_shake_rejects_invalid(void)
{
    effects_test_ecs_reset();
    drain_shakes();

    ecs_entity_t dead = { 1, 1 };
    TEST_ASSERT_FALSE(fx_entity_shake_start(dead, 1.0f, 4.0f, 8.0f));

    effects_test_ecs_make_alive(1, 1);
    ecs_entity_t live = { 1, 1 };
    TEST_ASSERT_FALSE(fx_entity_shake_start(live, 0.0f, 4.0f, 8.0f));
    TEST_ASSERT_FALSE(fx_entity_shake_start(live, -1.0f, 4.0f, 8.0f));
    TEST_ASSERT_FALSE(fx_entity_shake_start(live, 1.0f, 0.0f, 8.0f));
    TEST_ASSERT_FALSE(fx_entity_shake_start(live, 1.0f, 4.0f, 0.0f));

    float dx = 99.0f, dy = 99.0f;
    TEST_ASSERT_FALSE(fx_entity_shake_offset(live, &dx, &dy));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, dx);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, dy);

    effects_test_ecs_kill(1);
    TEST_ASSERT_FALSE(fx_entity_shake_offset(live, &dx, &dy));

    drain_shakes();
}

void test_fx_entity_shake_start_and_offset(void)
{
    effects_test_ecs_reset();
    drain_shakes();
    effects_test_ecs_make_alive(2, 1);
    ecs_entity_t e = { 2, 1 };

    TEST_ASSERT_TRUE(fx_entity_shake_start(e, 1.0f, 10.0f, 2.0f));
    float dx = 0.0f, dy = 0.0f;
    TEST_ASSERT_TRUE(fx_entity_shake_offset(e, &dx, &dy));
    float omega_t = 6.28318530718f * 2.0f * 0.0f;
    float env = 1.0f;
    TEST_ASSERT_FLOAT_WITHIN(1e-5f, sinf(omega_t) * 10.0f * env, dx);
    TEST_ASSERT_FLOAT_WITHIN(1e-5f, cosf(omega_t * 1.37f) * 10.0f * 0.35f * env, dy);

    TEST_ASSERT_TRUE(fx_entity_shake_offset(e, NULL, NULL));

    drain_shakes();
}

void test_fx_entity_shake_restart_updates_same_slot(void)
{
    effects_test_ecs_reset();
    drain_shakes();
    effects_test_ecs_make_alive(3, 1);
    ecs_entity_t e = { 3, 1 };
    TEST_ASSERT_TRUE(fx_entity_shake_start(e, 1.0f, 10.0f, 2.0f));
    TEST_ASSERT_TRUE(fx_entity_shake_start(e, 2.0f, 20.0f, 4.0f));
    fx_entity_shakes_tick(0.5f);
    float dx = 0.0f, dy = 0.0f;
    TEST_ASSERT_TRUE(fx_entity_shake_offset(e, &dx, &dy));
    float t = 0.5f / 2.0f;
    float envelope = 1.0f - t;
    float age = 0.5f;
    float omega_t = 6.28318530718f * 4.0f * age;
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, sinf(omega_t) * 20.0f * envelope, dx);

    drain_shakes();
}

void test_fx_entity_shake_tick_expires(void)
{
    effects_test_ecs_reset();
    drain_shakes();
    effects_test_ecs_make_alive(4, 1);
    ecs_entity_t e = { 4, 1 };
    TEST_ASSERT_TRUE(fx_entity_shake_start(e, 1.0f, 5.0f, 1.0f));
    fx_entity_shakes_tick(0.5f);
    TEST_ASSERT_TRUE(fx_entity_shake_offset(e, NULL, NULL));
    fx_entity_shakes_tick(0.5f);
    TEST_ASSERT_FALSE(fx_entity_shake_offset(e, NULL, NULL));
}

void test_fx_entity_shake_tick_clamps_negative_dt(void)
{
    effects_test_ecs_reset();
    drain_shakes();
    effects_test_ecs_make_alive(5, 1);
    ecs_entity_t e = { 5, 1 };
    TEST_ASSERT_TRUE(fx_entity_shake_start(e, 10.0f, 5.0f, 1.0f));
    fx_entity_shakes_tick(-5.0f);
    TEST_ASSERT_TRUE(fx_entity_shake_offset(e, NULL, NULL));
    drain_shakes();
}

void test_fx_entity_shake_removes_dead_entity(void)
{
    effects_test_ecs_reset();
    drain_shakes();
    effects_test_ecs_make_alive(6, 1);
    ecs_entity_t e = { 6, 1 };
    TEST_ASSERT_TRUE(fx_entity_shake_start(e, 10.0f, 5.0f, 1.0f));
    effects_test_ecs_kill(6);
    fx_entity_shakes_tick(0.01f);
    TEST_ASSERT_FALSE(fx_entity_shake_offset(e, NULL, NULL));
}
