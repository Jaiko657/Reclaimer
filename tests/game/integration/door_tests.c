#include "harness.h"
#include "unity.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *door_tests_group_name(void)
{
    return "door_tests";
}

static HarnessRunConfig cfg(void)
{
    HarnessRunConfig c = {
        .map_path = "assets/maps/small.tmx",
        .max_seconds = 30,
        .head_mode = harness_get_default_head_mode(),
        .time_scale = 1.5f,
    };
    return c;
}

static bool room_line_contains_player(const char *line, int player_entity_idx)
{
    const char *colon = strchr(line, ':');
    if (!colon) return false;

    const char *p = colon + 1;
    while (*p != '\0' && *p != '\n') {
        while (*p == ' ' || *p == ',') ++p;
        if (*p == '(') return false; /* "(empty)" */
        if (*p < '0' || *p > '9') {
            if (*p == '\n' || *p == '\0') break;
            ++p;
            continue;
        }

        char *end = NULL;
        long value = strtol(p, &end, 10);
        if (end == p) break;
        if ((int)value == player_entity_idx) return true;
        p = end;
    }

    return false;
}

static bool parse_next_room_snapshot(
    const char **cursor,
    int player_entity_idx,
    bool *player_in_room0,
    bool *player_in_room1,
    bool *player_in_room2
)
{
    if (!cursor || !*cursor || !player_in_room0 || !player_in_room1 || !player_in_room2) return false;

    const char *line = strstr(*cursor, "room ");
    if (!line) return false;

    bool seen0 = false;
    bool seen1 = false;
    bool seen2 = false;
    bool in0 = false;
    bool in1 = false;
    bool in2 = false;
    const char *p = line;

    while (*p != '\0') {
        const char *row = strstr(p, "room ");
        if (!row) break;

        int room_id = -1;
        if (sscanf(row, "room %d:", &room_id) != 1) break;

        const char *row_end = strchr(row, '\n');
        if (!row_end) row_end = row + strlen(row);

        size_t row_len = (size_t)(row_end - row);
        char buf[256];
        if (row_len >= sizeof(buf)) row_len = sizeof(buf) - 1;
        memcpy(buf, row, row_len);
        buf[row_len] = '\0';

        bool contains = room_line_contains_player(buf, player_entity_idx);
        if (room_id == 0) {
            seen0 = true;
            in0 = contains;
        } else if (room_id == 1) {
            seen1 = true;
            in1 = contains;
        } else if (room_id == 2) {
            seen2 = true;
            in2 = contains;
        }

        if (seen0 && seen1 && seen2) {
            *player_in_room0 = in0;
            *player_in_room1 = in1;
            *player_in_room2 = in2;
            *cursor = *row_end == '\n' ? (row_end + 1) : row_end;
            return true;
        }

        p = *row_end == '\n' ? (row_end + 1) : row_end;
    }

    return false;
}

static void run_lock_delay_edge_case(
    int lock_delay_ticks,
    bool expect_final_room0,
    bool expect_final_room1,
    const char *failure_message
)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set door_registry_log 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set show_door_state 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run input_replay_start assets/inputs/door_tests/holdupanddown"));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "door_entity_0_1-a CLOSED -> OPENING", 1200));
    TEST_ASSERT_TRUE(test_script_add_cmdf(&s, "run engine_run_ticks %d", lock_delay_ticks));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set show_static_colliders 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_time_scale 0.1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set door_lock door_entity_0_1-a 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 24"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_time_scale 1.0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run room_entity_map_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 180"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run room_entity_map_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);
    TEST_ASSERT_TRUE(harness_output_contains(&r, "door_entity_0_1-a CLOSED -> OPENING"));
    TEST_ASSERT_TRUE(harness_output_contains(&r, "door_lock: door_entity_0_1-a"));

    const char *cursor = r.output;
    bool snap1_room0 = false;
    bool snap1_room1 = false;
    bool snap1_room2 = false;
    bool snap2_room0 = false;
    bool snap2_room1 = false;
    bool snap2_room2 = false;

    TEST_ASSERT_TRUE_MESSAGE(
        parse_next_room_snapshot(&cursor, 2, &snap1_room0, &snap1_room1, &snap1_room2),
        "missing first room_entity_map snapshot"
    );
    TEST_ASSERT_TRUE_MESSAGE(
        parse_next_room_snapshot(&cursor, 2, &snap2_room0, &snap2_room1, &snap2_room2),
        "missing second room_entity_map snapshot"
    );

    (void)snap1_room0;
    (void)snap1_room1;
    (void)snap1_room2;
    (void)snap2_room2;

    TEST_ASSERT_TRUE_MESSAGE(
        snap2_room0 == expect_final_room0 && snap2_room1 == expect_final_room1,
        failure_message
    );

    harness_result_free(&r);
    test_script_free(&s);
}

void test_door_opening_player_transitions_room_0_to_1_to_2(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set door_registry_log 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set show_door_state 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run input_replay_start assets/inputs/door_tests/holdup"));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "door_entity_0_1-a CLOSED -> OPENING", 1200));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run room_entity_map_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 60"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run room_entity_map_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 180"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run room_entity_map_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);
    TEST_ASSERT_TRUE(harness_output_contains(&r, "door_entity_0_1-a CLOSED -> OPENING"));

    const char *cursor = r.output;
    bool snap1_room0 = false;
    bool snap1_room1 = false;
    bool snap1_room2 = false;
    bool snap2_room0 = false;
    bool snap2_room1 = false;
    bool snap2_room2 = false;
    bool snap3_room0 = false;
    bool snap3_room1 = false;
    bool snap3_room2 = false;

    TEST_ASSERT_TRUE_MESSAGE(
        parse_next_room_snapshot(&cursor, 2, &snap1_room0, &snap1_room1, &snap1_room2),
        "missing first room_entity_map snapshot"
    );
    TEST_ASSERT_TRUE_MESSAGE(
        parse_next_room_snapshot(&cursor, 2, &snap2_room0, &snap2_room1, &snap2_room2),
        "missing second room_entity_map snapshot"
    );
    TEST_ASSERT_TRUE_MESSAGE(
        parse_next_room_snapshot(&cursor, 2, &snap3_room0, &snap3_room1, &snap3_room2),
        "missing third room_entity_map snapshot"
    );

    TEST_ASSERT_TRUE_MESSAGE(
        snap1_room0 && !snap1_room2,
        "snapshot 1 expected player in room 0 (and not yet in room 2)"
    );
    TEST_ASSERT_TRUE_MESSAGE(
        snap2_room1,
        "snapshot 2 (+60 ticks) expected player in room 1"
    );
    TEST_ASSERT_TRUE_MESSAGE(
        snap3_room2 && !snap3_room0,
        "snapshot 3 (+240 ticks total) expected player in room 2 (and no longer in room 0)"
    );

    harness_result_free(&r);
    test_script_free(&s);
}

void test_door_lock_prevents_return_to_room0(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set door_registry_log 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set show_door_state 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run input_replay_start assets/inputs/door_tests/holdupanddown"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_pause 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run room_entity_map_log"));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "door_entity_0_1-a CLOSED -> OPENING", 1200));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "door_entity_1_2-a CLOSED -> OPENING", 1200));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set door_lock door_entity_0_1-a 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run room_entity_map_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 180"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run room_entity_map_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);
    TEST_ASSERT_TRUE(harness_output_contains(&r, "door_entity_1_2-a CLOSED -> OPENING"));
    TEST_ASSERT_TRUE(harness_output_contains(&r, "door_lock: door_entity_0_1-a"));

    const char *cursor = r.output;
    bool snap1_room0 = false;
    bool snap1_room1 = false;
    bool snap1_room2 = false;
    bool snap2_room0 = false;
    bool snap2_room1 = false;
    bool snap2_room2 = false;
    bool snap3_room0 = false;
    bool snap3_room1 = false;
    bool snap3_room2 = false;

    TEST_ASSERT_TRUE_MESSAGE(
        parse_next_room_snapshot(&cursor, 2, &snap1_room0, &snap1_room1, &snap1_room2),
        "missing first room_entity_map snapshot"
    );
    TEST_ASSERT_TRUE_MESSAGE(
        parse_next_room_snapshot(&cursor, 2, &snap2_room0, &snap2_room1, &snap2_room2),
        "missing second room_entity_map snapshot"
    );
    TEST_ASSERT_TRUE_MESSAGE(
        parse_next_room_snapshot(&cursor, 2, &snap3_room0, &snap3_room1, &snap3_room2),
        "missing third room_entity_map snapshot"
    );

    TEST_ASSERT_TRUE_MESSAGE(
        snap1_room0,
        "snapshot 1 expected player in room 0"
    );
    TEST_ASSERT_TRUE_MESSAGE(
        snap2_room1 && !snap2_room0,
        "snapshot 2 expected player in room 1 immediately after locking door 0<->1"
    );
    TEST_ASSERT_TRUE_MESSAGE(
        snap3_room1 && !snap3_room0,
        "snapshot 3 expected player to remain in room 1 after additional ticks"
    );

    harness_result_free(&r);
    test_script_free(&s);
}

void test_door_lock_delay_32_keeps_player_in_room0(void)
{
    run_lock_delay_edge_case(
        32,
        true,
        false,
        "delay 32 expected player in room 0 and not in room 1 after lock"
    );
}

void test_door_lock_delay_33_allows_player_into_room1(void)
{
    run_lock_delay_edge_case(
        33,
        false,
        true,
        "delay 33 expected player in room 1 and not in room 0 after lock"
    );
}

int run_door_tests_suite(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_door_opening_player_transitions_room_0_to_1_to_2);
    RUN_TEST(test_door_lock_prevents_return_to_room0);
    RUN_TEST(test_door_lock_delay_32_keeps_player_in_room0);
    RUN_TEST(test_door_lock_delay_33_allows_player_into_room1);
    return UNITY_END();
}
