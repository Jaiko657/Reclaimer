#include "harness.h"
#include "unity.h"

#include <stdbool.h>
#include <string.h>

const char *thief_tests_group_name(void)
{
    return "thief_tests";
}

static HarnessRunConfig cfg(void)
{
    HarnessRunConfig c = {
        .map_path = "assets/maps/thief.tmx",
        .max_seconds = 120,
        .head_mode = harness_get_default_head_mode(),
        .time_scale = 1.5f,
    };
    return c;
}

static const char *find_in_order_or_null(const char *start, const char *needle)
{
    if (!start || !needle || needle[0] == '\0') return NULL;
    return strstr(start, needle);
}

static void assert_ordered(const char **cursor, const char *needle, const char *failure_message)
{
    TEST_ASSERT_NOT_NULL_MESSAGE(cursor, "internal error: cursor is null");
    TEST_ASSERT_NOT_NULL_MESSAGE(*cursor, "internal error: cursor points to null text");
    const char *hit = find_in_order_or_null(*cursor, needle);
    TEST_ASSERT_NOT_NULL_MESSAGE(hit, failure_message);
    *cursor = hit + strlen(needle);
}

void test_thief_full_cycle_patrol_to_spot_to_approach_to_steal_to_runaway_to_wait_to_patrol(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set camera_zoom 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set task_selection_log transition,decision 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));

    /* Seed TARDAS with one bottle so the steal has something to take. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run set_storage_count tardas PlasticBottle 1"));

    /* Seed the mission deterministically so the cycle starts immediately. */
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event thief sight_seen tardas 83 411"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_pause 0"));

    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task THIEF_PATROL -> SPOT_TARDAS", 600));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "thief spotted TARDAS, approaching", 600));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task SPOT_TARDAS -> APPROACH_TARDAS", 600));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "thief close to TARDAS, starting steal", 1800));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task APPROACH_TARDAS -> STEAL", 600));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "thief stole PlasticBottle from TARDAS", 1800));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "thief steal complete, running away", 1800));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task STEAL -> RUNAWAY", 600));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "thief dropped 1 stolen items at hideout", 2400));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "thief reached hideout, waiting before patrol", 600));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task RUNAWAY -> THIEF_HIDEOUT_WAIT", 600));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "thief arrived at hideout, returning to patrol", 1800));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task THIEF_HIDEOUT_WAIT -> THIEF_PATROL", 600));

    /* Final state: TARDAS empty, thief inventory empty (dropped at hideout). */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run get_storage_count tardas PlasticBottle"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run get_storage_count thief PlasticBottle"));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "thief full cycle test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    const char *cursor = r.output;
    assert_ordered(&cursor, "task THIEF_PATROL -> SPOT_TARDAS",
                   "missing PATROL -> SPOT_TARDAS transition");
    assert_ordered(&cursor, "task SPOT_TARDAS -> APPROACH_TARDAS",
                   "missing SPOT_TARDAS -> APPROACH_TARDAS transition");
    assert_ordered(&cursor, "task APPROACH_TARDAS -> STEAL",
                   "missing APPROACH_TARDAS -> STEAL transition");
    assert_ordered(&cursor, "thief stole PlasticBottle from TARDAS",
                   "thief did not steal a bottle from TARDAS");
    assert_ordered(&cursor, "task STEAL -> RUNAWAY",
                   "missing STEAL -> RUNAWAY transition");
    assert_ordered(&cursor, "thief dropped 1 stolen items at hideout",
                   "thief did not drop the stolen bottle at hideout");
    assert_ordered(&cursor, "thief reached hideout, waiting before patrol",
                   "missing reached-hideout log");
    assert_ordered(&cursor, "task RUNAWAY -> THIEF_HIDEOUT_WAIT",
                   "missing RUNAWAY -> THIEF_HIDEOUT_WAIT transition");
    assert_ordered(&cursor, "task THIEF_HIDEOUT_WAIT -> THIEF_PATROL",
                   "missing THIEF_HIDEOUT_WAIT -> THIEF_PATROL transition");

    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "get_storage_count:") &&
        harness_output_contains(&r, "PlasticBottle=0"),
        "expected PlasticBottle=0 readout for both TARDAS and thief after drop");

    harness_result_free(&r);
    test_script_free(&s);
}

void test_thief_full_cycle_with_empty_tardas_runs_away_and_drops_nothing(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set camera_zoom 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set task_selection_log transition,decision 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));

    /* TARDAS is empty by default for thief.tmx; assert that explicitly. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run set_storage_count tardas PlasticBottle 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run get_storage_count tardas PlasticBottle"));
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event thief sight_seen tardas 83 411"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_pause 0"));

    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task THIEF_PATROL -> SPOT_TARDAS", 600));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task SPOT_TARDAS -> APPROACH_TARDAS", 600));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task APPROACH_TARDAS -> STEAL", 1800));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "thief found TARDAS empty", 1800));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task STEAL -> RUNAWAY", 1800));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "thief dropped 0 stolen items at hideout", 2400));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task RUNAWAY -> THIEF_HIDEOUT_WAIT", 600));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run get_storage_count thief PlasticBottle"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run get_storage_count tardas PlasticBottle"));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task THIEF_HIDEOUT_WAIT -> THIEF_PATROL", 1800));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "thief empty-tardas cycle test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "set_storage_count:"),
        "missing storage override command output");
    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "PlasticBottle=0"),
        "expected PlasticBottle=0 readout for empty tardas and empty thief");
    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "thief found TARDAS empty"),
        "thief should log empty-tardas branch on steal");
    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "thief dropped 0 stolen items at hideout"),
        "thief should drop nothing when tardas was empty");

    const char *cursor = r.output;
    assert_ordered(&cursor, "task THIEF_PATROL -> SPOT_TARDAS",
                   "missing PATROL -> SPOT_TARDAS transition");
    assert_ordered(&cursor, "task SPOT_TARDAS -> APPROACH_TARDAS",
                   "missing SPOT_TARDAS -> APPROACH_TARDAS transition");
    assert_ordered(&cursor, "task APPROACH_TARDAS -> STEAL",
                   "missing APPROACH_TARDAS -> STEAL transition");
    assert_ordered(&cursor, "task STEAL -> RUNAWAY",
                   "missing STEAL -> RUNAWAY transition");
    assert_ordered(&cursor, "task RUNAWAY -> THIEF_HIDEOUT_WAIT",
                   "missing RUNAWAY -> THIEF_HIDEOUT_WAIT transition");
    assert_ordered(&cursor, "task THIEF_HIDEOUT_WAIT -> THIEF_PATROL",
                   "missing THIEF_HIDEOUT_WAIT -> THIEF_PATROL transition");

    harness_result_free(&r);
    test_script_free(&s);
}

void test_thief_patrol_noise_investigation_cycle(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set camera_zoom 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set task_selection_log transition,decision 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event thief sound_noise 72 564 0 none"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_pause 0"));

    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task THIEF_PATROL -> GO_TO_NOISE", 600));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "thief arrived at noise, investigating", 600));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task GO_TO_NOISE -> INVESTIGATE_NOISE", 600));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "thief investigation done, returning to patrol", 1800));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task INVESTIGATE_NOISE -> THIEF_PATROL", 600));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "thief patrol-noise cycle test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);
    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "add_perception_event: pushed sound_noise"),
        "missing injected sound_noise confirmation");

    const char *cursor = r.output;
    assert_ordered(&cursor, "task THIEF_PATROL -> GO_TO_NOISE",
                   "missing PATROL -> GO_TO_NOISE transition");
    assert_ordered(&cursor, "task GO_TO_NOISE -> INVESTIGATE_NOISE",
                   "missing GO_TO_NOISE -> INVESTIGATE_NOISE transition");
    assert_ordered(&cursor, "task INVESTIGATE_NOISE -> THIEF_PATROL",
                   "missing INVESTIGATE_NOISE -> THIEF_PATROL transition");

    harness_result_free(&r);
    test_script_free(&s);
}

void test_thief_ignores_noise_while_steal_mission_active(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set camera_zoom 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set task_selection_log transition,decision 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run set_storage_count tardas PlasticBottle 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event thief sight_seen tardas 83 411"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_pause 0"));

    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task THIEF_PATROL -> SPOT_TARDAS", 600));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task SPOT_TARDAS -> APPROACH_TARDAS", 600));

    /* Inject noise while steal mission is active; thief should stay on mission. */
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event thief sound_noise 96 500 0 none"));

    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task APPROACH_TARDAS -> STEAL", 1800));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task STEAL -> RUNAWAY", 1800));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task RUNAWAY -> THIEF_HIDEOUT_WAIT", 2400));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task THIEF_HIDEOUT_WAIT -> THIEF_PATROL", 1800));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "thief mission-lock noise-ignore test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);
    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "add_perception_event: pushed sound_noise"),
        "missing injected sound_noise confirmation");
    TEST_ASSERT_FALSE_MESSAGE(
        harness_output_contains(&r, "task THIEF_PATROL -> GO_TO_NOISE"),
        "thief diverted to GO_TO_NOISE during steal mission");

    const char *cursor = r.output;
    assert_ordered(&cursor, "task THIEF_PATROL -> SPOT_TARDAS",
                   "missing PATROL -> SPOT_TARDAS transition");
    assert_ordered(&cursor, "task SPOT_TARDAS -> APPROACH_TARDAS",
                   "missing SPOT_TARDAS -> APPROACH_TARDAS transition");
    assert_ordered(&cursor, "task APPROACH_TARDAS -> STEAL",
                   "missing APPROACH_TARDAS -> STEAL transition");
    assert_ordered(&cursor, "task STEAL -> RUNAWAY",
                   "missing STEAL -> RUNAWAY transition");
    assert_ordered(&cursor, "task RUNAWAY -> THIEF_HIDEOUT_WAIT",
                   "missing RUNAWAY -> THIEF_HIDEOUT_WAIT transition");
    assert_ordered(&cursor, "task THIEF_HIDEOUT_WAIT -> THIEF_PATROL",
                   "missing THIEF_HIDEOUT_WAIT -> THIEF_PATROL transition");

    harness_result_free(&r);
    test_script_free(&s);
}

void test_thief_reacts_to_noise_again_after_steal_cycle(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set camera_zoom 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set task_selection_log transition,decision 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run set_storage_count tardas PlasticBottle 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event thief sight_seen tardas 83 411"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_pause 0"));

    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task THIEF_PATROL -> SPOT_TARDAS", 600));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task SPOT_TARDAS -> APPROACH_TARDAS", 600));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task APPROACH_TARDAS -> STEAL", 1800));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task STEAL -> RUNAWAY", 1800));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task RUNAWAY -> THIEF_HIDEOUT_WAIT", 2400));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task THIEF_HIDEOUT_WAIT -> THIEF_PATROL", 1800));

    /* Remove TARDAS from local play space so post-mission noise path isn't
       preempted by a fresh sight lock onto TARDAS. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set entity_pos tardas 5000 5000"));

    /* Once back in patrol, noise should be processed again. */
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event thief sound_noise 72 564 0 none"));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task THIEF_PATROL -> GO_TO_NOISE", 600));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task GO_TO_NOISE -> INVESTIGATE_NOISE", 600));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "task INVESTIGATE_NOISE -> THIEF_PATROL", 1800));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "thief post-mission noise responsiveness test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    const char *cursor = r.output;
    assert_ordered(&cursor, "task THIEF_PATROL -> SPOT_TARDAS",
                   "missing PATROL -> SPOT_TARDAS transition");
    assert_ordered(&cursor, "task SPOT_TARDAS -> APPROACH_TARDAS",
                   "missing SPOT_TARDAS -> APPROACH_TARDAS transition");
    assert_ordered(&cursor, "task APPROACH_TARDAS -> STEAL",
                   "missing APPROACH_TARDAS -> STEAL transition");
    assert_ordered(&cursor, "task STEAL -> RUNAWAY",
                   "missing STEAL -> RUNAWAY transition");
    assert_ordered(&cursor, "task RUNAWAY -> THIEF_HIDEOUT_WAIT",
                   "missing RUNAWAY -> THIEF_HIDEOUT_WAIT transition");
    assert_ordered(&cursor, "task THIEF_HIDEOUT_WAIT -> THIEF_PATROL",
                   "missing THIEF_HIDEOUT_WAIT -> THIEF_PATROL transition");
    assert_ordered(&cursor, "task THIEF_PATROL -> GO_TO_NOISE",
                   "missing post-mission PATROL -> GO_TO_NOISE transition");
    assert_ordered(&cursor, "task GO_TO_NOISE -> INVESTIGATE_NOISE",
                   "missing post-mission GO_TO_NOISE -> INVESTIGATE_NOISE transition");
    assert_ordered(&cursor, "task INVESTIGATE_NOISE -> THIEF_PATROL",
                   "missing post-mission INVESTIGATE_NOISE -> THIEF_PATROL transition");

    harness_result_free(&r);
    test_script_free(&s);
}

int run_thief_tests_suite(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_thief_full_cycle_patrol_to_spot_to_approach_to_steal_to_runaway_to_wait_to_patrol);
    RUN_TEST(test_thief_full_cycle_with_empty_tardas_runs_away_and_drops_nothing);
    RUN_TEST(test_thief_patrol_noise_investigation_cycle);
    RUN_TEST(test_thief_ignores_noise_while_steal_mission_active);
    RUN_TEST(test_thief_reacts_to_noise_again_after_steal_cycle);
    return UNITY_END();
}
