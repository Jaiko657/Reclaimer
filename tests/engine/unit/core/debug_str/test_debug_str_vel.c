#include "unity.h"

#include <string.h>

#include "engine/debug/debug_str/debug_str_registry.h"
#include "debug_str_stubs.h"

void debug_str_register_vel(void);

void test_debug_str_vel_formats_expected_values(void)
{
    char out[128] = {0};
    const ecs_entity_t e = { .idx = 7, .gen = 1 };

    cmp_vel[7].x = 1.25f;
    cmp_vel[7].y = -2.5f;
    cmp_vel[7].move_speed = 3.44f;
    cmp_vel[7].facing.rawDir = DIR_EAST;
    cmp_vel[7].facing.facingDir = DIR_SOUTHWEST;

    debug_str_register_vel();
    TEST_ASSERT_TRUE(debug_str_component(CMP_VEL, e, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("VEL(x=1.250, y=-2.500, spd=3.4, raw=2, face=5)", out);
}

void test_debug_str_vel_returns_false_for_null_out_and_zero_cap(void)
{
    char out[16] = {0};
    const ecs_entity_t e = { .idx = 1, .gen = 1 };

    cmp_vel[1].x = 9.0f;
    debug_str_register_vel();

    TEST_ASSERT_FALSE(debug_str_component(CMP_VEL, e, NULL, 16));
    TEST_ASSERT_FALSE(debug_str_component(CMP_VEL, e, out, 0));
}

void test_debug_str_vel_short_cap_truncates_but_returns_true(void)
{
    char out[8];
    const ecs_entity_t e = { .idx = 2, .gen = 1 };

    memset(out, 'Z', sizeof(out));
    cmp_vel[2].x = 12.0f;
    cmp_vel[2].y = 8.0f;
    cmp_vel[2].move_speed = 2.0f;
    debug_str_register_vel();

    TEST_ASSERT_TRUE(debug_str_component(CMP_VEL, e, out, sizeof(out)));
    TEST_ASSERT_EQUAL_CHAR('\0', out[sizeof(out) - 1]);
    TEST_ASSERT_EQUAL_STRING_LEN("VEL(x=1", out, sizeof(out) - 1);
}

void test_debug_str_vel_returns_false_when_entity_index_is_invalid(void)
{
    char out[64] = {0};
    const ecs_entity_t e = { .idx = 3, .gen = 1 };

    debug_str_register_vel();
    debug_str_stub_set_ent_index_result(-1);

    TEST_ASSERT_FALSE(debug_str_component(CMP_VEL, e, out, sizeof(out)));
}
