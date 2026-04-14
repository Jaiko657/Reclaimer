#include "harness.h"
#include "unity.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

const char *emp_tests_group_name(void)
{
    return "emp_tests";
}

static HarnessRunConfig cfg(void)
{
    HarnessRunConfig c = {
        .map_path = "assets/maps/emp_test.tmx",
        .max_seconds = 120,
        .head_mode = harness_get_default_head_mode(),
        .time_scale = 5.0f,
    };
    return c;
}

/* Position of the original 'replaceme' marker in emp_test.tmx — about 53 px
 * north of the player. Well within EMP_MAX_RADIUS (128) when fired stationary
 * from the player's spawn. */
#define EMP_TARGET_X 166
#define EMP_TARGET_Y 377

/* A position far outside the maximum EMP radius (128 px) from the player. */
#define EMP_TARGET_X_FAR 166
#define EMP_TARGET_Y_FAR 200

static void add_common_setup(TestScript *s)
{
    TEST_ASSERT_TRUE(test_script_add_cmd(s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(s, "set emp_log 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(s, "clear_log"));
}

static void add_replay_and_quit(TestScript *s)
{
    TEST_ASSERT_TRUE(test_script_add_cmd(
        s, "run input_replay_start assets/inputs/emp_test/fire_emp"));
    TEST_ASSERT_TRUE(test_script_add_cmd(s, "set engine_pause 0"));
    TEST_ASSERT_TRUE(test_script_add_wait_log(
        s, "input_trace: replay EOF", 3600));
    TEST_ASSERT_TRUE(test_script_add_cmd(s, "run engine_run_ticks 30"));
    TEST_ASSERT_TRUE(test_script_add_cmd(s, "run platform_exit"));
}

void test_emp_disables_a_mech(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    add_common_setup(&s);
    TEST_ASSERT_TRUE(test_script_add_cmdf(
        &s, "run spawn_prefab assets/prefabs/enemy_mech.ent pos(%d,%d) name(emp_target)",
        EMP_TARGET_X, EMP_TARGET_Y));
    add_replay_and_quit(&s);

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "mech EMP replay timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "emp_pulse:"),
        "expected emp_pulse log line — pulse never fired");
    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "emp_hit:"),
        "expected emp_hit log line — pulse fired but no entity was hit");

    harness_result_free(&r);
    test_script_free(&s);
}

void test_emp_disables_a_thief(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    add_common_setup(&s);
    TEST_ASSERT_TRUE(test_script_add_cmdf(
        &s, "run spawn_prefab assets/prefabs/enemy_thief.ent pos(%d,%d) name(emp_target)",
        EMP_TARGET_X, EMP_TARGET_Y));
    add_replay_and_quit(&s);

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "thief EMP replay timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "emp_pulse:"),
        "expected emp_pulse log line — pulse never fired");
    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "emp_hit:"),
        "expected emp_hit log line — pulse fired but thief was not hit");

    harness_result_free(&r);
    test_script_free(&s);
}

void test_emp_does_not_hit_target_outside_radius(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    add_common_setup(&s);
    TEST_ASSERT_TRUE(test_script_add_cmdf(
        &s, "run spawn_prefab assets/prefabs/enemy_mech.ent pos(%d,%d) name(emp_target)",
        EMP_TARGET_X_FAR, EMP_TARGET_Y_FAR));
    add_replay_and_quit(&s);

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "out-of-radius replay timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "emp_pulse:"),
        "expected emp_pulse log line — pulse never fired");
    TEST_ASSERT_FALSE_MESSAGE(
        harness_output_contains(&r, "emp_hit:"),
        "did not expect any emp_hit — target was placed outside the radius");

    harness_result_free(&r);
    test_script_free(&s);
}

int run_emp_tests_suite(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_emp_disables_a_mech);
    RUN_TEST(test_emp_disables_a_thief);
    RUN_TEST(test_emp_does_not_hit_target_outside_radius);
    return UNITY_END();
}
