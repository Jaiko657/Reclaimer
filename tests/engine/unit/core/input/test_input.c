#include "unity.h"

#include <math.h>

#include "engine/core/input/input.h"
#include "engine/core/input/input_engine_actions.h"
#include "engine/core/input/input_trace.h"
#include "game/game_actions.h"
#include "raylib.h"

static const char* k_replay_path = "build/tests/input_replay_test_input.txt";

static void write_trace_file(const char* path, const char* text)
{
    FILE* f = fopen(path, "w");
    TEST_ASSERT_NOT_NULL(f);
    fputs(text, f);
    fclose(f);
}

static void reset_input_state(void)
{
    raylib_stub_reset();
    input_trace_shutdown();
    (void)remove(k_replay_path);
    input_engine_register_actions();
    input_actions_game_register();
    input_init();
    input_bind(ACT_LEFT,  INPUT_KEY_LEFT);
    input_bind(ACT_RIGHT, INPUT_KEY_RIGHT);
    input_bind(ACT_UP,    INPUT_KEY_UP);
    input_bind(ACT_DOWN,  INPUT_KEY_DOWN);
    input_bind(ACT_INTERACT, INPUT_KEY_E);
    input_bind(ACT_MOUSE_L, INPUT_KEY_MOUSE_LEFT_BUTTON);
}

void setUp(void)
{
    reset_input_state();
}

void tearDown(void)
{
}

void test_input_move_axis_normalizes(void)
{
    raylib_stub_set_key_down(KEY_RIGHT, true);
    raylib_stub_set_key_down(KEY_UP, true);

    input_begin_frame();
    input_t in = input_for_tick();

    TEST_ASSERT_TRUE(input_down(&in, ACT_RIGHT));
    TEST_ASSERT_TRUE(input_down(&in, ACT_UP));

    float move_x = 0.0f;
    float move_y = 0.0f;

    game_input_move_axis(&in, &move_x, &move_y);

    float len = sqrtf(move_x * move_x + move_y * move_y);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.0f, len);
    TEST_ASSERT_TRUE(move_x > 0.0f);
    TEST_ASSERT_TRUE(move_y < 0.0f);
}

void test_input_pressed_edges_are_latched_once(void)
{
    raylib_stub_set_key_down(KEY_E, true);
    raylib_stub_set_key_pressed(KEY_E, true);

    input_begin_frame();

    input_t first = input_for_tick();
    TEST_ASSERT_TRUE(input_pressed(&first, ACT_INTERACT));

    input_t second = input_for_tick();
    TEST_ASSERT_FALSE(input_pressed(&second, ACT_INTERACT));
}

void test_input_mouse_wheel_is_latched_once(void)
{
    raylib_stub_set_mouse_wheel(2.0f);
    input_begin_frame();

    input_t first = input_for_tick();
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 2.0f, first.mouse_wheel);

    input_t second = input_for_tick();
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.0f, second.mouse_wheel);
}

void test_input_bind_adds_custom_key(void)
{
    input_bind(ACT_LEFT, INPUT_KEY_J);
    raylib_stub_set_key_down(KEY_J, true);

    input_begin_frame();
    input_t in = input_for_tick();
    float move_x = 0.0f;

    game_input_move_axis(&in, &move_x, NULL);

    TEST_ASSERT_TRUE(input_down(&in, ACT_LEFT));
    TEST_ASSERT_TRUE(move_x < 0.0f);
}

void test_input_mouse_buttons_and_position(void)
{
    raylib_stub_set_mouse_down(MOUSE_LEFT_BUTTON, true);
    raylib_stub_set_mouse_pos(10.0f, 20.0f);

    input_begin_frame();
    input_t in = input_for_tick();

    TEST_ASSERT_TRUE(input_down(&in, ACT_MOUSE_L));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 10.0f, in.mouse.x);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 20.0f, in.mouse.y);
}

void test_input_sync_frame_from_hardware_refreshes_snapshot(void)
{
    input_begin_frame();
    input_t first = input_for_tick();
    TEST_ASSERT_FALSE(input_down(&first, ACT_INTERACT));

    raylib_stub_set_key_down(KEY_E, true);
    input_sync_frame_from_hardware();

    input_t synced = input_for_tick();
    TEST_ASSERT_TRUE(input_down(&synced, ACT_INTERACT));
}

void test_input_key_from_name_supports_aliases(void)
{
    input_key key = INPUT_KEY_INVALID;
    TEST_ASSERT_TRUE(input_key_from_name("KEY_1", &key));
    TEST_ASSERT_EQUAL_INT(INPUT_KEY_ONE, key);

    TEST_ASSERT_TRUE(input_key_from_name("MOUSE_BUTTON_LEFT", &key));
    TEST_ASSERT_EQUAL_INT(INPUT_KEY_MOUSE_LEFT_BUTTON, key);
}

void test_input_unbind_removes_specific_binding(void)
{
    input_bind(ACT_INTERACT, INPUT_KEY_F);
    TEST_ASSERT_TRUE(input_unbind(ACT_INTERACT, INPUT_KEY_F));

    raylib_stub_set_key_down(KEY_F, true);
    input_begin_frame();
    input_t in = input_for_tick();

    TEST_ASSERT_FALSE(input_down(&in, ACT_INTERACT));
}

void test_input_for_tick_uses_replay_data_when_replay_active(void)
{
    write_trace_file(k_replay_path, "0 +ACT_INTERACT ACT_LEFT mx 3.0 my 4.0 mw 1.5\n");
    TEST_ASSERT_TRUE(input_trace_open_replay(k_replay_path));

    input_begin_frame();
    input_t in = input_for_tick();

    TEST_ASSERT_TRUE(input_down(&in, ACT_INTERACT));
    TEST_ASSERT_TRUE(input_pressed(&in, ACT_INTERACT));
    TEST_ASSERT_TRUE(input_down(&in, ACT_LEFT));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 3.0f, in.mouse.x);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 4.0f, in.mouse.y);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 1.5f, in.mouse_wheel);
}

void test_input_binding_helpers_reject_invalid_inputs(void)
{
    TEST_ASSERT_FALSE(input_unbind(INPUT_ACTION_INVALID, INPUT_KEY_E));
    TEST_ASSERT_FALSE(input_unbind(ACT_LEFT, INPUT_KEY_K));
    TEST_ASSERT_EQUAL_INT(0, input_binding_count(INPUT_ACTION_INVALID));
    TEST_ASSERT_EQUAL_INT(INPUT_KEY_INVALID, input_binding_code(ACT_LEFT, -1));
    TEST_ASSERT_EQUAL_INT(INPUT_KEY_INVALID, input_binding_code(INPUT_ACTION_INVALID, 0));
}

void test_input_key_lookup_handles_invalid_names(void)
{
    input_key key = INPUT_KEY_INVALID;
    TEST_ASSERT_NULL(input_key_name(INPUT_KEY_INVALID));
    TEST_ASSERT_FALSE(input_key_from_name("KEY_DOES_NOT_EXIST", &key));
}

void test_input_engine_bind_defaults_sets_mouse_bindings(void)
{
    input_clear_bindings(ACT_MOUSE_L);
    input_clear_bindings(ACT_MOUSE_R);
    (void)remove("inputs.ini");

    input_engine_bind_defaults();
    input_init();

    TEST_ASSERT_TRUE(input_binding_count(ACT_MOUSE_L) > 0);
    TEST_ASSERT_TRUE(input_binding_count(ACT_MOUSE_R) > 0);
    TEST_ASSERT_EQUAL_INT(INPUT_KEY_MOUSE_LEFT_BUTTON, input_binding_code(ACT_MOUSE_L, 0));
    TEST_ASSERT_EQUAL_INT(INPUT_KEY_MOUSE_RIGHT_BUTTON, input_binding_code(ACT_MOUSE_R, 0));
}

void test_input_unbind_shifts_remaining_keys_and_snapshot_and_save_now(void)
{
    input_clear_bindings(ACT_LEFT);
    input_bind(ACT_LEFT, INPUT_KEY_A);
    input_bind(ACT_LEFT, INPUT_KEY_B);
    input_bind(ACT_LEFT, INPUT_KEY_C);
    TEST_ASSERT_EQUAL_INT(3, input_binding_count(ACT_LEFT));

    TEST_ASSERT_TRUE(input_unbind(ACT_LEFT, INPUT_KEY_B));
    TEST_ASSERT_EQUAL_INT(2, input_binding_count(ACT_LEFT));
    TEST_ASSERT_EQUAL_INT(INPUT_KEY_A, input_binding_code(ACT_LEFT, 0));
    TEST_ASSERT_EQUAL_INT(INPUT_KEY_C, input_binding_code(ACT_LEFT, 1));

    const input_t* snap = input_frame_snapshot();
    TEST_ASSERT_NOT_NULL(snap);

    TEST_ASSERT_TRUE(input_save_bindings_now());
}
