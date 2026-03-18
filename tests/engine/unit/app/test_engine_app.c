#include "unity.h"

#include <string.h>

#include "engine/app/engine_manager/engine_manager.h"
#include "engine/app/engine_scenes/engine_scenes.h"
#include "engine_stubs.h"

void setUp(void)
{
    engine_stub_reset();
    engine_scenes_set_current_path(NULL);
}

void tearDown(void)
{
}

void test_engine_load_world_success_calls_world_loader_and_renderer_bind(void)
{
    g_world_load_results[0] = true;
    g_world_load_result_count = 1;
    g_renderer_bind_result = true;

    TEST_ASSERT_TRUE(engine_load_world("maps/start.tmx"));
    TEST_ASSERT_EQUAL_INT(1, g_world_load_from_tmx_calls);
    TEST_ASSERT_EQUAL_STRING("maps/start.tmx", g_world_load_last_path);
    TEST_ASSERT_EQUAL_INT(1, g_renderer_bind_calls);
}

void test_engine_load_world_fails_when_world_load_fails(void)
{
    g_world_load_results[0] = false;
    g_world_load_result_count = 1;

    TEST_ASSERT_FALSE(engine_load_world("maps/fail.tmx"));
    TEST_ASSERT_EQUAL_INT(1, g_world_load_from_tmx_calls);
    TEST_ASSERT_EQUAL_INT(0, g_renderer_bind_calls);
}

void test_engine_load_world_fails_when_renderer_bind_fails(void)
{
    g_world_load_results[0] = true;
    g_world_load_result_count = 1;
    g_renderer_bind_result = false;

    TEST_ASSERT_FALSE(engine_load_world("maps/bind_fail.tmx"));
    TEST_ASSERT_EQUAL_INT(1, g_world_load_from_tmx_calls);
    TEST_ASSERT_EQUAL_INT(1, g_renderer_bind_calls);
}

void test_engine_set_world_tmx_path_accepts_non_empty_paths(void)
{
    TEST_ASSERT_TRUE(engine_set_world_tmx_path("maps/start.tmx"));
    TEST_ASSERT_TRUE(engine_has_startup_world_tmx_path());
}

void test_engine_set_world_tmx_path_rejects_empty_or_null(void)
{
    TEST_ASSERT_FALSE(engine_set_world_tmx_path(NULL));
    TEST_ASSERT_FALSE(engine_set_world_tmx_path(""));
}

void test_engine_get_world_tmx_path_returns_current_scene_path(void)
{
    engine_scenes_set_current_path("maps/current_scene.tmx");
    TEST_ASSERT_EQUAL_STRING("maps/current_scene.tmx", engine_get_world_tmx_path());
}

void test_engine_shutdown_calls_teardown_subsystems(void)
{
    engine_shutdown();

    TEST_ASSERT_EQUAL_INT(1, g_ecs_phys_destroy_all_calls);
    TEST_ASSERT_EQUAL_INT(1, g_ecs_engine_shutdown_calls);
    TEST_ASSERT_EQUAL_INT(1, g_ecs_shutdown_calls);
    TEST_ASSERT_EQUAL_INT(1, g_asset_shutdown_calls);
    TEST_ASSERT_EQUAL_INT(1, g_renderer_shutdown_calls);
    TEST_ASSERT_EQUAL_INT(1, g_camera_shutdown_calls);
    TEST_ASSERT_EQUAL_INT(1, g_world_shutdown_calls);
}

void test_engine_init_fails_when_renderer_init_fails_and_cleans_up(void)
{
    TEST_ASSERT_TRUE(engine_set_world_tmx_path("maps/start.tmx"));
    g_renderer_init_result = false;

    TEST_ASSERT_FALSE(engine_init("test", 0, NULL));
    TEST_ASSERT_EQUAL_INT(1, g_platform_init_calls);
    TEST_ASSERT_EQUAL_INT(1, g_renderer_init_calls);
    TEST_ASSERT_EQUAL_INT(0, g_world_load_from_tmx_calls);

    // engine_init should invoke engine_shutdown on failure.
    TEST_ASSERT_EQUAL_INT(1, g_ecs_engine_shutdown_calls);
    TEST_ASSERT_EQUAL_INT(1, g_ecs_shutdown_calls);
    TEST_ASSERT_EQUAL_INT(1, g_asset_shutdown_calls);
    TEST_ASSERT_EQUAL_INT(1, g_renderer_shutdown_calls);
    TEST_ASSERT_EQUAL_INT(1, g_world_shutdown_calls);
}

void test_engine_init_fails_when_bootstrap_world_load_fails_and_cleans_up(void)
{
    TEST_ASSERT_TRUE(engine_set_world_tmx_path("maps/start.tmx"));
    g_renderer_init_result = true;
    g_world_load_results[0] = false;
    g_world_load_result_count = 1;

    TEST_ASSERT_FALSE(engine_init("test", 0, NULL));
    TEST_ASSERT_EQUAL_INT(1, g_renderer_init_calls);
    TEST_ASSERT_EQUAL_INT(1, g_world_load_from_tmx_calls);
    TEST_ASSERT_EQUAL_STRING("maps/start.tmx", g_world_load_last_path);
    TEST_ASSERT_EQUAL_INT(0, g_renderer_bind_calls);

    TEST_ASSERT_EQUAL_INT(1, g_ecs_engine_shutdown_calls);
    TEST_ASSERT_EQUAL_INT(1, g_ecs_shutdown_calls);
    TEST_ASSERT_EQUAL_INT(1, g_asset_shutdown_calls);
    TEST_ASSERT_EQUAL_INT(1, g_renderer_shutdown_calls);
    TEST_ASSERT_EQUAL_INT(1, g_world_shutdown_calls);
}

void test_engine_shutdown_is_safe_to_call_twice(void)
{
    engine_shutdown();
    engine_shutdown();

    TEST_ASSERT_EQUAL_INT(2, g_ecs_phys_destroy_all_calls);
    TEST_ASSERT_EQUAL_INT(2, g_ecs_engine_shutdown_calls);
    TEST_ASSERT_EQUAL_INT(2, g_ecs_shutdown_calls);
    TEST_ASSERT_EQUAL_INT(2, g_asset_shutdown_calls);
    TEST_ASSERT_EQUAL_INT(2, g_renderer_shutdown_calls);
    TEST_ASSERT_EQUAL_INT(2, g_camera_shutdown_calls);
    TEST_ASSERT_EQUAL_INT(2, g_world_shutdown_calls);
}
