#include "unity.h"

#include "ecs_registration_stubs.h"
#include "engine/ecs/ecs.h"
#include "engine/ecs/ecs_billboards.h"
#include "engine/app/engine_scheduler/engine_register_systems.h"
#include "game/ecs/schedule_systems_game_register_all.h"
#include <string.h>

static void assert_registration(int idx, systems_phase_t phase, int order, const char* name)
{
    TEST_ASSERT_TRUE(idx < g_systems_registration_call_count);
    TEST_ASSERT_EQUAL_INT(phase, g_systems_registration_calls[idx].phase);
    TEST_ASSERT_EQUAL_INT(order, g_systems_registration_calls[idx].order);
    TEST_ASSERT_EQUAL_STRING(name, g_systems_registration_calls[idx].name);
}

static void assert_registration_exists(systems_phase_t phase, int order, const char* name)
{
    for (int i = 0; i < g_systems_registration_call_count; ++i) {
        if (g_systems_registration_calls[i].phase != phase) continue;
        if (g_systems_registration_calls[i].order != order) continue;
        if (strcmp(g_systems_registration_calls[i].name, name) != 0) continue;
        return;
    }
    TEST_FAIL_MESSAGE("expected scheduler registration not found");
}

void setUp(void)
{
    ecs_registration_stubs_reset();
    ecs_init();
}

void tearDown(void)
{
    ecs_shutdown();
}

static bool registration_test_filter(int trigger_idx, int matched_idx, void* data)
{
    (void)trigger_idx;
    (void)matched_idx;
    (void)data;
    return true;
}

void test_systems_registration_orders_and_hooks(void)
{
    engine_scheduler_init();
    engine_register_systems();
    schedule_systems_game_register_all();

    TEST_ASSERT_TRUE(g_systems_init_seq > 0);

    TEST_ASSERT_EQUAL_INT(59, g_systems_registration_call_count);
    assert_registration_exists(PHASE_INPUT, -100, "game_manager_input");
    assert_registration_exists(PHASE_INPUT, -95, "player_controller");
    assert_registration_exists(PHASE_PHYSICS, 56, "game_manager_tick");
    assert_registration_exists(PHASE_PHYSICS, 56, "security_system_tick");
    assert_registration_exists(PHASE_PHYSICS, 57, "movement_alarm_tick");
    assert_registration_exists(PHASE_PHYSICS, 59, "security_node_broadcast");
    assert_registration_exists(PHASE_PHYSICS, 60, "security_system_broadcast");
    assert_registration_exists(PHASE_PRE_RENDER, 150, "game_manager_present");
    assert_registration_exists(PHASE_SIM_POST, 295, "doors_tick");
    assert_registration_exists(PHASE_SIM_POST, 300, "acid_emitter_tick");
}

void test_ecs_billboards_filter_registry_helpers(void)
{
    ecs_billboards_clear_filters();
    ecs_billboards_add_filter(NULL, NULL);
    ecs_billboards_add_filter(registration_test_filter, NULL);
    ecs_billboards_clear_filters();
}
