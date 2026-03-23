#include "unity.h"

#include "engine/core/input/input_backend.h"
#include "engine/core/platform/platform.h"
#include "engine/core/time/time.h"
#include "engine/core/backend/backend_init.h"
#include <stdio.h>
#include <unistd.h>

void setUp(void) {}
void tearDown(void) {}

void test_headless_input_backend_returns_neutral_state(void)
{
    TEST_ASSERT_FALSE(input_backend_is_down(INPUT_KEY_A));
    TEST_ASSERT_FALSE(input_backend_is_pressed(INPUT_KEY_MOUSE_LEFT_BUTTON));

    input_vec2 mouse = input_backend_mouse_pos();
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f, mouse.x);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f, mouse.y);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f, input_backend_mouse_wheel());
}

void test_headless_platform_window_lifecycle_and_exit_flow(void)
{
    platform_window* w = platform_window_create(320, 240, "headless", 60);
    TEST_ASSERT_NOT_NULL(w);
    TEST_ASSERT_TRUE(platform_window_ready(w));
    TEST_ASSERT_EQUAL_INT(320, platform_window_width(w));
    TEST_ASSERT_EQUAL_INT(240, platform_window_height(w));

    platform_headless_set_max_ticks(2);
    platform_on_game_tick();
    TEST_ASSERT_FALSE(platform_window_should_close(w));
    platform_on_game_tick();
    TEST_ASSERT_TRUE(platform_window_should_close(w));

    platform_request_exit();
    TEST_ASSERT_TRUE(platform_should_close());
}

void test_headless_platform_filesystem_helpers_and_fps(void)
{
    const char* dir = "build/tests/tmp_headless_backend_dir";
    const char* file = "build/tests/tmp_headless_backend_file.txt";

    TEST_ASSERT_TRUE(platform_make_dir(dir));
    TEST_ASSERT_TRUE(platform_dir_exists(dir));
    TEST_ASSERT_FALSE(platform_dir_exists("build/tests/does_not_exist_dir"));

    FILE* f = fopen(file, "w");
    TEST_ASSERT_NOT_NULL(f);
    fputs("ok", f);
    fclose(f);
    TEST_ASSERT_TRUE(platform_file_exists(file));
    TEST_ASSERT_FALSE(platform_file_exists("build/tests/does_not_exist.txt"));

    int before = platform_get_target_fps();
    platform_set_target_fps(0);
    TEST_ASSERT_EQUAL_INT(before, platform_get_target_fps());
    platform_set_target_fps(75);
    TEST_ASSERT_EQUAL_INT(75, platform_get_target_fps());

    TEST_ASSERT_FALSE(platform_take_screenshot("build/tests/nope.png"));
}

void test_headless_time_backend_defaults_are_stable(void)
{
    double now = time_now();
    TEST_ASSERT_TRUE(now >= 0.0);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f / 60.0f, time_frame_dt());
    TEST_ASSERT_EQUAL_INT(60, time_fps());
}

void test_headless_backend_init_is_noop(void)
{
    init_backend();
    TEST_PASS();
}

void test_headless_platform_init_runs_and_restores_working_directory(void)
{
    char before[1024] = {0};
    char after[1024] = {0};
    TEST_ASSERT_NOT_NULL(getcwd(before, sizeof(before)));

    platform_init(NULL);
    TEST_ASSERT_NOT_NULL(getcwd(after, sizeof(after)));

    // platform_init may normalize CWD to executable dir; restore for test runner stability.
    TEST_ASSERT_EQUAL_INT(0, chdir(before));
}

void test_headless_platform_window_destroy_is_noop(void)
{
    platform_window* w = platform_window_create(1, 1, "x", 60);
    TEST_ASSERT_NOT_NULL(w);
    platform_window_destroy(w);
    platform_window_destroy(NULL);
}

void test_headless_platform_poll_events_is_noop(void)
{
    platform_poll_events();
}
