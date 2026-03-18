#include "unity.h"

#include <stdio.h>
#include <string.h>

#include "engine/core/input/input.h"
#include "engine/core/input/input_engine_actions.h"
#include "engine/core/input/input_trace.h"
#include "game/game_actions.h"
#include "raylib.h"

static const char* k_trace_replay = "build/tests/input_trace_replay.txt";
static const char* k_trace_record = "build/tests/input_trace_record.txt";

static void write_text_file(const char* path, const char* text)
{
    FILE* f = fopen(path, "w");
    TEST_ASSERT_NOT_NULL(f);
    fputs(text, f);
    fclose(f);
}

static void reset_trace_test_state(void)
{
    raylib_stub_reset();
    input_trace_shutdown();
    (void)remove(k_trace_replay);
    (void)remove(k_trace_record);
    input_engine_register_actions();
    input_actions_game_register();
    input_init();
}

void test_input_trace_open_replay_rejects_bad_path(void)
{
    reset_trace_test_state();
    TEST_ASSERT_FALSE(input_trace_open_replay(NULL));
    TEST_ASSERT_FALSE(input_trace_open_replay(""));
    TEST_ASSERT_FALSE(input_trace_open_replay("/definitely/not/a/real/replay/file.txt"));
}

void test_input_trace_read_next_input_parses_actions_and_mouse_tokens(void)
{
    reset_trace_test_state();
    input_t in = {0};
    write_text_file(k_trace_replay, "0 +ACT_INTERACT ACT_LEFT mx 12.5 my -7.0 mw 2.0\n");
    TEST_ASSERT_TRUE(input_trace_open_replay(k_trace_replay));

    TEST_ASSERT_TRUE(input_trace_read_next_input(&in, 0));
    TEST_ASSERT_TRUE(input_down(&in, ACT_INTERACT));
    TEST_ASSERT_TRUE(input_pressed(&in, ACT_INTERACT));
    TEST_ASSERT_TRUE(input_down(&in, ACT_LEFT));
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 12.5f, in.mouse.x);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, -7.0f, in.mouse.y);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 2.0f, in.mouse_wheel);
}

void test_input_trace_read_next_input_rejects_unknown_action(void)
{
    reset_trace_test_state();
    input_t in = {0};
    write_text_file(k_trace_replay, "0 +ACT_UNKNOWN\n");
    TEST_ASSERT_TRUE(input_trace_open_replay(k_trace_replay));
    TEST_ASSERT_FALSE(input_trace_read_next_input(&in, 0));
}

void test_input_trace_read_next_input_rejects_bad_mouse_tokens(void)
{
    reset_trace_test_state();
    input_t in = {0};

    write_text_file(k_trace_replay, "0 ACT_LEFT mx nope\n");
    TEST_ASSERT_TRUE(input_trace_open_replay(k_trace_replay));
    TEST_ASSERT_FALSE(input_trace_read_next_input(&in, 0));
    input_trace_close_replay();

    write_text_file(k_trace_replay, "0 ACT_LEFT my nope\n");
    TEST_ASSERT_TRUE(input_trace_open_replay(k_trace_replay));
    TEST_ASSERT_FALSE(input_trace_read_next_input(&in, 0));
    input_trace_close_replay();

    write_text_file(k_trace_replay, "0 ACT_LEFT mw nope\n");
    TEST_ASSERT_TRUE(input_trace_open_replay(k_trace_replay));
    TEST_ASSERT_FALSE(input_trace_read_next_input(&in, 0));
}

void test_input_trace_read_next_input_accepts_minus_tokens_and_warns_on_tick_mismatch(void)
{
    reset_trace_test_state();
    input_t in = {0};
    write_text_file(k_trace_replay, "3 -ACT_LEFT +ACT_INTERACT\n");
    TEST_ASSERT_TRUE(input_trace_open_replay(k_trace_replay));
    TEST_ASSERT_TRUE(input_trace_read_next_input(&in, 999));
    TEST_ASSERT_TRUE(input_pressed(&in, ACT_INTERACT));
}

void test_input_trace_read_next_input_rejects_empty_plus_action_and_unknown_plain_token(void)
{
    reset_trace_test_state();
    input_t in = {0};

    write_text_file(k_trace_replay, "0 +\n");
    TEST_ASSERT_TRUE(input_trace_open_replay(k_trace_replay));
    TEST_ASSERT_FALSE(input_trace_read_next_input(&in, 0));
    input_trace_close_replay();

    write_text_file(k_trace_replay, "0 totally_unknown_action\n");
    TEST_ASSERT_TRUE(input_trace_open_replay(k_trace_replay));
    TEST_ASSERT_FALSE(input_trace_read_next_input(&in, 0));
}

void test_input_trace_fill_input_for_tick_eof_disables_replay_and_falls_back_live(void)
{
    reset_trace_test_state();
    input_t in = {0};
    write_text_file(k_trace_replay, "# comment only\n");
    TEST_ASSERT_TRUE(input_trace_open_replay(k_trace_replay));

    raylib_stub_set_key_down(KEY_E, true);
    TEST_ASSERT_FALSE(input_trace_fill_input_for_tick(&in));
    TEST_ASSERT_FALSE(input_trace_is_replay_active());

    input_t live = input_for_tick();
    input_action interact = input_action_from_name("ACT_INTERACT");
    TEST_ASSERT_TRUE(input_down(&live, interact));
}

void test_input_trace_write_tick_outputs_pressed_and_held_tokens(void)
{
    reset_trace_test_state();
    input_t in = {0};
    input_action interact = input_action_from_name("ACT_INTERACT");
    input_action left = input_action_from_name("ACT_LEFT");
    uint64_t interact_bit = 1ull << (unsigned)interact;
    uint64_t left_bit = 1ull << (unsigned)left;

    in.down = interact_bit | left_bit;
    in.pressed = interact_bit;
    in.mouse.x = 9.0f;
    in.mouse.y = 4.5f;
    in.mouse_wheel = 0.25f;

    TEST_ASSERT_TRUE(input_trace_open_record(k_trace_record));
    input_trace_write_tick(7, &in);
    input_trace_close_record();

    FILE* f = fopen(k_trace_record, "r");
    TEST_ASSERT_NOT_NULL(f);
    char line[256] = {0};
    TEST_ASSERT_NOT_NULL(fgets(line, sizeof(line), f));
    fclose(f);

    TEST_ASSERT_NOT_NULL(strstr(line, "7"));
    TEST_ASSERT_NOT_NULL(strstr(line, "+ACT_INTERACT"));
    TEST_ASSERT_NOT_NULL(strstr(line, "ACT_LEFT"));
    TEST_ASSERT_NOT_NULL(strstr(line, "mx 9.000000"));
    TEST_ASSERT_NOT_NULL(strstr(line, "my 4.500000"));
    TEST_ASSERT_NOT_NULL(strstr(line, "mw 0.250000"));
}

void test_input_trace_open_record_rejects_unwritable_path(void)
{
    reset_trace_test_state();
    TEST_ASSERT_FALSE(input_trace_open_record(NULL));
    TEST_ASSERT_FALSE(input_trace_open_record(""));
    TEST_ASSERT_FALSE(input_trace_open_record("/definitely/not/a/real/dir/trace.txt"));
}

void test_input_trace_stop_active_closes_replay_and_record(void)
{
    reset_trace_test_state();
    write_text_file(k_trace_replay, "0 ACT_LEFT\n");
    TEST_ASSERT_TRUE(input_trace_open_replay(k_trace_replay));
    TEST_ASSERT_TRUE(input_trace_open_record(k_trace_record));

    TEST_ASSERT_TRUE(input_trace_is_replay_active());
    TEST_ASSERT_TRUE(input_trace_is_record_active());
    input_trace_stop_active();
    TEST_ASSERT_FALSE(input_trace_is_replay_active());
    TEST_ASSERT_FALSE(input_trace_is_record_active());
}
