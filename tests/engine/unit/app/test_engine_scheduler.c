#include "unity.h"

#include <stdint.h>

#include "engine/app/engine_scheduler/engine_scheduler.h"

static int g_calls[16];
static int g_call_count = 0;

static void record_call(int id)
{
    if (g_call_count < (int)(sizeof(g_calls) / sizeof(g_calls[0]))) {
        g_calls[g_call_count++] = id;
    }
}

static void sys_a(float dt, const input_t* in) { (void)dt; (void)in; record_call(1); }
static void sys_b(float dt, const input_t* in) { (void)dt; (void)in; record_call(2); }
static void sys_c(float dt, const input_t* in) { (void)dt; (void)in; record_call(3); }

void test_engine_scheduler_runs_phase_systems_in_order(void)
{
    engine_scheduler_init();
    g_call_count = 0;
    engine_scheduler_register(PHASE_SIM_PRE, 200, sys_b, "b");
    engine_scheduler_register(PHASE_SIM_PRE, 100, sys_a, "a");
    engine_scheduler_register(PHASE_SIM_PRE, 300, sys_c, "c");

    engine_scheduler_run_phase(PHASE_SIM_PRE, 0.0f, NULL);

    TEST_ASSERT_EQUAL_INT(3, g_call_count);
    TEST_ASSERT_EQUAL_INT(1, g_calls[0]);
    TEST_ASSERT_EQUAL_INT(2, g_calls[1]);
    TEST_ASSERT_EQUAL_INT(3, g_calls[2]);
}

void test_engine_scheduler_get_phase_systems_returns_sorted_list(void)
{
    engine_scheduler_init();
    engine_scheduler_register(PHASE_PHYSICS, 50, sys_b, "b");
    engine_scheduler_register(PHASE_PHYSICS, 10, sys_a, "a");

    const systems_info_t* list = NULL;
    size_t n = 0;
    TEST_ASSERT_TRUE(engine_scheduler_get_phase_systems(PHASE_PHYSICS, &list, &n));

    TEST_ASSERT_EQUAL_UINT32(2, (uint32_t)n);
    TEST_ASSERT_NOT_NULL(list);
    TEST_ASSERT_EQUAL_STRING("a", list[0].name);
    TEST_ASSERT_EQUAL_INT(10, list[0].order);
    TEST_ASSERT_EQUAL_STRING("b", list[1].name);
    TEST_ASSERT_EQUAL_INT(50, list[1].order);
}

void test_engine_scheduler_tolerates_many_registrations(void)
{
    engine_scheduler_init();
    for (int i = 0; i < 200; ++i) {
        int order = 1000 - ((i * 37) % 200);
        engine_scheduler_register(PHASE_RENDER, order, sys_a, "x");
    }

    const systems_info_t* list = NULL;
    size_t n = 0;
    TEST_ASSERT_TRUE(engine_scheduler_get_phase_systems(PHASE_RENDER, &list, &n));
    TEST_ASSERT_EQUAL_UINT32(200, (uint32_t)n);
    TEST_ASSERT_NOT_NULL(list);

    for (size_t i = 1; i < n; ++i) {
        TEST_ASSERT_TRUE(list[i - 1].order <= list[i].order);
    }
}

void test_engine_scheduler_tick_and_present_run_expected_phases(void)
{
    engine_scheduler_init();
    g_call_count = 0;
    engine_scheduler_register(PHASE_INPUT, 10, sys_a, "input");
    engine_scheduler_register(PHASE_SIM_PRE, 20, sys_b, "sim_pre");
    engine_scheduler_register(PHASE_PHYSICS, 30, sys_c, "physics");
    engine_scheduler_register(PHASE_SIM_POST, 40, sys_a, "sim_post");
    engine_scheduler_register(PHASE_DEBUG, 50, sys_b, "debug");
    engine_scheduler_register(PHASE_PRE_RENDER, 60, sys_c, "pre_render");
    engine_scheduler_register(PHASE_RENDER, 70, sys_a, "render");

    engine_scheduler_tick(0.016f, NULL);
    engine_scheduler_present(0.033f);

    TEST_ASSERT_EQUAL_INT(7, g_call_count);
    TEST_ASSERT_EQUAL_INT(1, g_calls[0]);
    TEST_ASSERT_EQUAL_INT(2, g_calls[1]);
    TEST_ASSERT_EQUAL_INT(3, g_calls[2]);
    TEST_ASSERT_EQUAL_INT(1, g_calls[3]);
    TEST_ASSERT_EQUAL_INT(2, g_calls[4]);
    TEST_ASSERT_EQUAL_INT(3, g_calls[5]);
    TEST_ASSERT_EQUAL_INT(1, g_calls[6]);
}

void test_engine_scheduler_rejects_invalid_phase_queries(void)
{
    engine_scheduler_init();
    const systems_info_t* list = (const systems_info_t*)0x1;
    size_t n = 123;
    TEST_ASSERT_FALSE(engine_scheduler_get_phase_systems((systems_phase_t)-1, &list, &n));
    TEST_ASSERT_NULL(list);
    TEST_ASSERT_EQUAL_UINT32(0, (uint32_t)n);
}

void test_engine_scheduler_register_ignores_invalid_phase(void)
{
    engine_scheduler_init();
    engine_scheduler_register((systems_phase_t)-1, 10, sys_a, "bad");

    const systems_info_t* list = NULL;
    size_t n = 0;
    TEST_ASSERT_TRUE(engine_scheduler_get_phase_systems(PHASE_INPUT, &list, &n));
    TEST_ASSERT_EQUAL_UINT32(0, (uint32_t)n);
}

void test_engine_scheduler_empty_phase_runs_without_calls(void)
{
    engine_scheduler_init();
    g_call_count = 0;
    engine_scheduler_run_phase(PHASE_DEBUG, 0.016f, NULL);
    TEST_ASSERT_EQUAL_INT(0, g_call_count);
}

void test_engine_scheduler_register_allows_null_fn_without_executing_it(void)
{
    engine_scheduler_init();
    g_call_count = 0;
    engine_scheduler_register(PHASE_SIM_POST, 10, NULL, "null");
    engine_scheduler_register(PHASE_SIM_POST, 20, sys_a, "real");

    engine_scheduler_run_phase(PHASE_SIM_POST, 0.016f, NULL);
    TEST_ASSERT_EQUAL_INT(1, g_call_count);
    TEST_ASSERT_EQUAL_INT(1, g_calls[0]);
}

void test_engine_scheduler_equal_order_keeps_registration_order(void)
{
    engine_scheduler_init();
    g_call_count = 0;
    engine_scheduler_register(PHASE_RENDER, 100, sys_a, "first");
    engine_scheduler_register(PHASE_RENDER, 100, sys_b, "second");

    engine_scheduler_run_phase(PHASE_RENDER, 0.016f, NULL);
    TEST_ASSERT_EQUAL_INT(2, g_call_count);
    TEST_ASSERT_EQUAL_INT(1, g_calls[0]);
    TEST_ASSERT_EQUAL_INT(2, g_calls[1]);
}
