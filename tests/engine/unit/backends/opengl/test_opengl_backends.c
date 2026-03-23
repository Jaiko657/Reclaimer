#include "unity.h"

#include "engine/core/input/input_backend.h"
#include "engine/core/platform/platform.h"
#include "engine/core/time/time.h"
#include "backends/opengl/opengl_ctx.h"

void opengl_stub_reset(void);
void opengl_stub_set_time(double t);
void opengl_stub_set_key(int key, int pressed);
void opengl_stub_set_mouse(int button, int pressed);
void opengl_stub_set_cursor(double x, double y);
struct GLFWwindow* opengl_stub_window(void);
void opengl_stub_set_glfw_init_result(int ok);
void opengl_stub_set_window_should_close(int v);
void opengl_stub_set_framebuffer_size(int w, int h);
void opengl_stub_set_readlink_mode(int mode);
int opengl_stub_swap_interval(void);
int opengl_stub_destroy_calls(void);
int opengl_stub_poll_calls(void);
int opengl_stub_make_current_calls(void);
int opengl_stub_chdir_calls(void);
int opengl_stub_hint_count(void);
int opengl_stub_hint_key(int idx);
int opengl_stub_hint_value(int idx);

void input_backend_scroll_callback(double xoffset, double yoffset);
void input_backend_frame_sync(void);
void time_backend_tick(void);

void setUp(void)
{
    opengl_stub_reset();
    opengl_ctx_set_window(opengl_stub_window());
}

void tearDown(void) {}

void test_opengl_input_backend_key_and_mouse_states(void)
{
    opengl_stub_set_key(65, 1);
    opengl_stub_set_mouse(0, 1);
    input_backend_frame_sync();

    TEST_ASSERT_TRUE(input_backend_is_down(INPUT_KEY_A));
    TEST_ASSERT_TRUE(input_backend_is_pressed(INPUT_KEY_A));
    TEST_ASSERT_TRUE(input_backend_is_down(INPUT_KEY_MOUSE_LEFT_BUTTON));
    TEST_ASSERT_TRUE(input_backend_is_pressed(INPUT_KEY_MOUSE_LEFT_BUTTON));
}

void test_opengl_input_backend_pressed_clears_after_next_sync(void)
{
    opengl_stub_set_key(65, 0);
    input_backend_frame_sync();

    opengl_stub_set_key(65, 1);
    input_backend_frame_sync();
    TEST_ASSERT_TRUE(input_backend_is_pressed(INPUT_KEY_A));

    input_backend_frame_sync();
    TEST_ASSERT_FALSE(input_backend_is_pressed(INPUT_KEY_A));
}

void test_opengl_input_backend_mouse_pos_and_wheel(void)
{
    opengl_stub_set_cursor(12.5, 33.0);
    input_backend_scroll_callback(0.0, 2.5);
    input_backend_scroll_callback(0.0, -0.5);

    input_vec2 m = input_backend_mouse_pos();
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 12.5f, m.x);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 33.0f, m.y);

    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 2.0f, input_backend_mouse_wheel());
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f, input_backend_mouse_wheel());
}

void test_opengl_time_backend_tick_and_fps(void)
{
    opengl_stub_set_time(10.0);
    time_backend_tick();
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 10.0f, time_frame_dt());
    TEST_ASSERT_EQUAL_INT(0, time_fps());

    opengl_stub_set_time(10.1);
    time_backend_tick();
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.1f, time_frame_dt());
    TEST_ASSERT_TRUE(time_fps() >= 9 && time_fps() <= 10);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 10.1f, (float)time_now());
}

void test_opengl_platform_create_and_ordered_glfw_setup(void)
{
    platform_window* w = platform_window_create(640, 480, "x", 60);
    TEST_ASSERT_NOT_NULL(w);
    TEST_ASSERT_TRUE(platform_window_ready(w));
    TEST_ASSERT_TRUE(opengl_stub_hint_count() >= 4);
    TEST_ASSERT_EQUAL_INT(1, opengl_stub_make_current_calls());
    TEST_ASSERT_EQUAL_INT(1, opengl_stub_swap_interval());
    TEST_ASSERT_EQUAL_INT(640, platform_window_width(w));
    TEST_ASSERT_EQUAL_INT(480, platform_window_height(w));

    platform_window_destroy(w);
    TEST_ASSERT_EQUAL_INT(1, opengl_stub_destroy_calls());
}

void test_opengl_platform_should_close_paths_and_poll(void)
{
    platform_window* w = platform_window_create(320, 240, "x", 0);
    TEST_ASSERT_NOT_NULL(w);
    TEST_ASSERT_EQUAL_INT(0, opengl_stub_swap_interval());

    platform_headless_set_max_ticks(2);
    platform_on_game_tick();
    TEST_ASSERT_FALSE(platform_window_should_close(w));
    platform_on_game_tick();
    TEST_ASSERT_TRUE(platform_window_should_close(w));

    platform_request_exit();
    TEST_ASSERT_TRUE(platform_should_close());

    platform_poll_events();
    TEST_ASSERT_EQUAL_INT(1, opengl_stub_poll_calls());
    TEST_ASSERT_FALSE(platform_take_screenshot("dummy.png"));

    platform_window_destroy(w);
}

void test_opengl_platform_init_handles_glfw_failure(void)
{
    opengl_stub_set_glfw_init_result(0);
    platform_init(NULL);
    TEST_PASS();
}

void test_opengl_platform_set_target_fps_updates_swap_interval(void)
{
    platform_window* w = platform_window_create(100, 100, "x", 0);
    TEST_ASSERT_NOT_NULL(w);

    platform_set_target_fps(144);
    TEST_ASSERT_EQUAL_INT(144, platform_get_target_fps());
    TEST_ASSERT_EQUAL_INT(1, opengl_stub_swap_interval());

    platform_set_target_fps(0);
    TEST_ASSERT_EQUAL_INT(0, platform_get_target_fps());
    TEST_ASSERT_EQUAL_INT(0, opengl_stub_swap_interval());

    platform_window_destroy(w);
}
