#include "harness.h"
#include "unity.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *mech_tests_group_name(void)
{
    return "mech_tests";
}

static HarnessRunConfig cfg(void)
{
    HarnessRunConfig c = {
        .map_path = "assets/maps/mech.tmx",
        .max_seconds = 90,
        .head_mode = harness_get_default_head_mode(),
        .time_scale = 2.0f,
    };
    return c;
}

static const char *find_in_order_or_null(const char *start, const char *needle)
{
    if (!start || !needle || needle[0] == '\0') return NULL;
    return strstr(start, needle);
}

static void assert_transition_ordered(
    const char **cursor,
    const char *needle,
    const char *failure_message
)
{
    TEST_ASSERT_NOT_NULL_MESSAGE(cursor, "internal error: cursor is null");
    TEST_ASSERT_NOT_NULL_MESSAGE(*cursor, "internal error: cursor points to null text");
    const char *hit = find_in_order_or_null(*cursor, needle);
    TEST_ASSERT_NOT_NULL_MESSAGE(hit, failure_message);
    *cursor = hit + strlen(needle);
}

void test_mech_alerted_by_report_approaches_sights_attacks_and_kills_player(void)
{
    /* Map: player in room 0 (y=358), mech in room 1 (y=200).
       Inject ally_report at the player's room. Mech wakes, navigates through
       the door into room 0, sights the stationary player, charges the zap, and
       discharges it within range -> game_over fires. */
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set ai_log 1"));
    TEST_ASSERT_TRUE(
        test_script_add_cmd(&s, "set task_selection_log transition,decision 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));

    /* Player spawn coordinates: (192, 358). Use those as the report location. */
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event mech ally_report none none 192 358"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_pause 0"));

    TEST_ASSERT_TRUE(
        test_script_add_wait_log(&s, "mech SLEEP -> GO_TO_REPORT", 600));
    TEST_ASSERT_TRUE(
        test_script_add_wait_log(&s, "mech spotted player, engaging", 3600));
    TEST_ASSERT_TRUE(
        test_script_add_wait_log(&s, "zap BUILDUP started", 3600));
    TEST_ASSERT_TRUE(
        test_script_add_wait_log(&s, "zap DISCHARGE", 600));

    /* Discharge does not log on hit; query the game manager directly. Allow a
       few ticks for the ATTACK phase tick after DISCHARGE. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 30"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get game_over"));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "mech kill-player test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    const char *cursor = r.output;
    assert_transition_ordered(
        &cursor,
        "mech SLEEP -> GO_TO_REPORT",
        "mech did not wake from SLEEP");
    assert_transition_ordered(
        &cursor,
        "mech spotted player, engaging",
        "mech never sighted the player after approaching");
    assert_transition_ordered(
        &cursor,
        "zap BUILDUP started",
        "mech never started zap buildup in range");
    assert_transition_ordered(
        &cursor,
        "zap DISCHARGE",
        "mech never discharged the zap");
    assert_transition_ordered(
        &cursor,
        "game_over: true",
        "discharge fired but player was not killed");

    harness_result_free(&r);
    test_script_free(&s);
}

void test_mech_misses_when_player_runs_left_on_engage(void)
{
    /* As soon as the mech sights the player (engaging), the player starts
       running left (replayed input). The mech should miss the zap and remain
       chasing — game_over stays false, and the mech does not return to
       MECH_SLEEP. */
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set ai_log 1"));
    TEST_ASSERT_TRUE(
        test_script_add_cmd(&s, "set task_selection_log transition,decision 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));

    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event mech ally_report none none 192 358"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_pause 0"));

    TEST_ASSERT_TRUE(
        test_script_add_wait_log(&s, "mech SLEEP -> GO_TO_REPORT", 600));
    TEST_ASSERT_TRUE(
        test_script_add_wait_log(&s, "mech spotted player, engaging", 3600));
    /* Run only starts when the mech has closed to zap range and begun its
       2-second windup. Mech is held still during BUILDUP, so the player has
       time to break the kill radius before discharge. */
    TEST_ASSERT_TRUE(
        test_script_add_wait_log(&s, "zap BUILDUP started", 3600));
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run input_replay_start assets/inputs/press_left"));

    /* Wait for the discharge of that first windup, then snapshot game state on
       the very next tick. ATTACK phase runs the kill check the tick after
       DISCHARGE logs, so 5 extra ticks is safe. */
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "zap DISCHARGE", 600));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 5"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get game_over"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get ai_task mech"));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "mech miss-and-chase test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    const char *cursor = r.output;
    assert_transition_ordered(
        &cursor,
        "zap DISCHARGE",
        "first zap never discharged");
    assert_transition_ordered(
        &cursor,
        "game_over: false",
        "first zap killed the running player instead of missing");
    assert_transition_ordered(
        &cursor,
        "ai_task mech: task=MECH_ENGAGING",
        "mech is not still chasing after missing");

    harness_result_free(&r);
    test_script_free(&s);
}

void test_mech_loses_player_searches_then_returns_home(void)
{
    /* When the mech engages, teleport the player into a separate room so the
       wall geometry breaks LOS. The mech walks to last_seen, finds nothing,
       searches the room for 8s, then walks home and goes back to sleep. */
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    run_cfg.max_seconds = 120;
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set ai_log 1"));
    TEST_ASSERT_TRUE(
        test_script_add_cmd(&s, "set task_selection_log transition,decision 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));

    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event mech ally_report none none 192 358"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_pause 0"));

    TEST_ASSERT_TRUE(
        test_script_add_wait_log(&s, "mech spotted player, engaging", 3600));

    /* Drop the player into room 2 (the corridor on the other side of the
       walls), where geometry breaks LOS from the mech in room 0. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set entity_pos player 80 240"));

    TEST_ASSERT_TRUE(test_script_add_wait_log(
        &s, "mech ENGAGING -> SEARCH_REPORT", 3600));
    TEST_ASSERT_TRUE(test_script_add_wait_log(
        &s, "mech SEARCH_REPORT -> RETURN_HOME", 3600));
    TEST_ASSERT_TRUE(test_script_add_wait_log(
        &s, "mech RETURN_HOME -> SLEEP", 3600));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get ai_task mech"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get game_over"));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "mech lose-and-return test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    const char *cursor = r.output;
    assert_transition_ordered(
        &cursor,
        "mech ENGAGING -> SEARCH_REPORT",
        "mech did not give up engaging after losing the player");
    assert_transition_ordered(
        &cursor,
        "mech SEARCH_REPORT -> RETURN_HOME",
        "mech did not finish its search and head home");
    assert_transition_ordered(
        &cursor,
        "mech RETURN_HOME -> SLEEP",
        "mech did not return home and resume sleep");
    assert_transition_ordered(
        &cursor,
        "ai_task mech: task=MECH_SLEEP",
        "mech is not in MECH_SLEEP after returning home");
    assert_transition_ordered(
        &cursor,
        "game_over: false",
        "player was killed despite escaping the mech");

    harness_result_free(&r);
    test_script_free(&s);
}

int run_mech_tests_suite(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_mech_alerted_by_report_approaches_sights_attacks_and_kills_player);
    RUN_TEST(test_mech_misses_when_player_runs_left_on_engage);
    RUN_TEST(test_mech_loses_player_searches_then_returns_home);
    return UNITY_END();
}
