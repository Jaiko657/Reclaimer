#include "unity.h"

#include "engine/app/engine_phases/engine_phase.h"
#include "engine/app/engine_phases/engine_phase_engine_hooks.h"
#include "engine_stubs.h"

static int g_phase_calls[8];
static int g_phase_call_count = 0;

static void reset_phase_capture(void)
{
    g_phase_call_count = 0;
    for (size_t i = 0; i < sizeof(g_phase_calls) / sizeof(g_phase_calls[0]); ++i) {
        g_phase_calls[i] = 0;
    }
}

static void capture_phase(engine_phase_t phase, void* data)
{
    (void)data;
    if (g_phase_call_count < (int)(sizeof(g_phase_calls) / sizeof(g_phase_calls[0]))) {
        g_phase_calls[g_phase_call_count++] = (int)phase;
    }
}

static void capture_hook_order(engine_phase_t phase, void* data)
{
    (void)phase;
    (void)data;
    TEST_ASSERT_EQUAL_INT(1, g_world_areas_load_calls);
    TEST_ASSERT_EQUAL_INT(1, g_room_graph_rebuild_calls);
    if (g_phase_call_count < (int)(sizeof(g_phase_calls) / sizeof(g_phase_calls[0]))) {
        g_phase_calls[g_phase_call_count++] = 99;
    }
}

static void capture_hook_skip(engine_phase_t phase, void* data)
{
    (void)phase;
    (void)data;
    TEST_ASSERT_EQUAL_INT(0, g_world_areas_load_calls);
    TEST_ASSERT_EQUAL_INT(0, g_room_graph_rebuild_calls);
    if (g_phase_call_count < (int)(sizeof(g_phase_calls) / sizeof(g_phase_calls[0]))) {
        g_phase_calls[g_phase_call_count++] = 77;
    }
}

static void capture_hook_after_load_failure(engine_phase_t phase, void* data)
{
    (void)phase;
    (void)data;
    TEST_ASSERT_EQUAL_INT(1, g_world_areas_load_calls);
    TEST_ASSERT_EQUAL_INT(0, g_room_graph_rebuild_calls);
    if (g_phase_call_count < (int)(sizeof(g_phase_calls) / sizeof(g_phase_calls[0]))) {
        g_phase_calls[g_phase_call_count++] = 88;
    }
}

void test_engine_phase_runs_callbacks_in_order(void)
{
    engine_phase_shutdown();
    engine_phase_init();
    reset_phase_capture();

    engine_phase_register(ENGINE_PHASE_GAME_INIT, 20, capture_phase, NULL, "b");
    engine_phase_register(ENGINE_PHASE_GAME_INIT, 10, capture_phase, NULL, "a");
    engine_phase_register(ENGINE_PHASE_GAME_INIT, 30, capture_phase, NULL, "c");

    engine_phase_run(ENGINE_PHASE_GAME_INIT);

    TEST_ASSERT_EQUAL_INT(3, g_phase_call_count);
    TEST_ASSERT_EQUAL_INT(ENGINE_PHASE_GAME_INIT, g_phase_calls[0]);
    TEST_ASSERT_EQUAL_INT(ENGINE_PHASE_GAME_INIT, g_phase_calls[1]);
    TEST_ASSERT_EQUAL_INT(ENGINE_PHASE_GAME_INIT, g_phase_calls[2]);
}

void test_engine_phase_ignores_null_and_invalid_callbacks(void)
{
    engine_phase_shutdown();
    engine_phase_init();
    reset_phase_capture();

    engine_phase_register(ENGINE_PHASE_GAME_INIT, 10, NULL, NULL, "null");
    engine_phase_register((engine_phase_t)-1, 0, capture_phase, NULL, "bad");
    engine_phase_register(ENGINE_PHASE_GAME_INIT, 0, capture_phase, NULL, "ok");
    engine_phase_run(ENGINE_PHASE_GAME_INIT);

    TEST_ASSERT_EQUAL_INT(1, g_phase_call_count);
}

void test_engine_phase_shutdown_clears_registry(void)
{
    engine_phase_shutdown();
    engine_phase_init();
    reset_phase_capture();

    engine_phase_register(ENGINE_PHASE_DEBUG_ARGS, 10, capture_phase, NULL, "one");
    engine_phase_shutdown();
    engine_phase_init();
    engine_phase_run(ENGINE_PHASE_DEBUG_ARGS);

    TEST_ASSERT_EQUAL_INT(0, g_phase_call_count);
}

void test_engine_phase_register_engine_hooks_rebuilds_world_services(void)
{
    world_map_t map = {0};
    g_world_get_map_ptr = &map;
    g_world_areas_load_result = true;
    g_room_graph_rebuild_result = true;
    engine_phase_shutdown();
    engine_phase_init();
    reset_phase_capture();

    engine_phase_register_engine_hooks();
    engine_phase_register(ENGINE_PHASE_SCENE_DID_LOAD, 0, capture_hook_order, NULL, "after");
    engine_phase_run(ENGINE_PHASE_SCENE_DID_LOAD);

    TEST_ASSERT_EQUAL_INT(1, g_world_areas_load_calls);
    TEST_ASSERT_EQUAL_INT(1, g_room_graph_rebuild_calls);
    TEST_ASSERT_EQUAL_INT(1, g_phase_call_count);
    TEST_ASSERT_EQUAL_INT(99, g_phase_calls[0]);
}

void test_engine_phase_register_engine_hooks_skips_when_world_missing(void)
{
    g_world_get_map_ptr = NULL;
    engine_phase_shutdown();
    engine_phase_init();
    reset_phase_capture();

    engine_phase_register_engine_hooks();
    engine_phase_register(ENGINE_PHASE_SCENE_DID_LOAD, 0, capture_hook_skip, NULL, "after");
    engine_phase_run(ENGINE_PHASE_SCENE_DID_LOAD);

    TEST_ASSERT_EQUAL_INT(0, g_world_areas_load_calls);
    TEST_ASSERT_EQUAL_INT(0, g_room_graph_rebuild_calls);
    TEST_ASSERT_EQUAL_INT(1, g_phase_call_count);
    TEST_ASSERT_EQUAL_INT(77, g_phase_calls[0]);
}

void test_engine_phase_register_engine_hooks_stops_before_room_graph_on_load_failure(void)
{
    world_map_t map = {0};
    g_world_get_map_ptr = &map;
    g_world_areas_load_result = false;
    g_room_graph_rebuild_result = true;
    engine_phase_shutdown();
    engine_phase_init();
    reset_phase_capture();

    engine_phase_register_engine_hooks();
    engine_phase_register(ENGINE_PHASE_SCENE_DID_LOAD, 0, capture_hook_after_load_failure, NULL, "after");
    engine_phase_run(ENGINE_PHASE_SCENE_DID_LOAD);

    TEST_ASSERT_EQUAL_INT(1, g_world_areas_load_calls);
    TEST_ASSERT_EQUAL_INT(0, g_room_graph_rebuild_calls);
    TEST_ASSERT_EQUAL_INT(1, g_phase_call_count);
    TEST_ASSERT_EQUAL_INT(88, g_phase_calls[0]);
}
