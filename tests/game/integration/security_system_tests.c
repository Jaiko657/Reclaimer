#include "harness.h"
#include "unity.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *security_system_tests_group_name(void)
{
    return "security_system_tests";
}

static HarnessRunConfig cfg(void)
{
    HarnessRunConfig c = {
        .map_path = "assets/maps/security_system.tmx",
        .max_seconds = 60,
        .head_mode = harness_get_default_head_mode(),
        .time_scale = 1.0f,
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

void test_report_to_node_forwards_through_system_and_wakes_mech(void)
{
    /* Chain under test:
       - ally_report injected directly into security_node's perception inbox.
       - sys_security_node_broadcast forwards into security_system's inbox.
       - sys_security_system_broadcast forwards into mech's inbox (system enabled).
       - mech selection sees report.reported_now -> SLEEP -> GO_TO_REPORT. */
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));
    TEST_ASSERT_TRUE(
        test_script_add_cmd(&s, "set task_selection_log transition,decision 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));

    /* Player room (room 2) coordinates — used as the reported sighting location. */
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event security_node ally_report none none 92 240"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_pause 0"));
    TEST_ASSERT_TRUE(
        test_script_add_wait_log(&s, "mech SLEEP -> GO_TO_REPORT", 600));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "node->system->mech wake test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    const char *cursor = r.output;
    assert_transition_ordered(
        &cursor,
        "mech SLEEP -> GO_TO_REPORT",
        "mech did not wake from SLEEP after node forwarded report through system");

    harness_result_free(&r);
    test_script_free(&s);
}

void test_disabled_system_drops_report_and_mech_stays_asleep(void)
{
    /* Same chain, but the player presses E (replayed input) while standing in
       the security_system's trigger before the report is injected. The
       disabled system drains its inbox without forwarding to the mech, so the
       mech must remain in MECH_SLEEP. */
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));
    TEST_ASSERT_TRUE(
        test_script_add_cmd(&s, "set task_selection_log transition,decision 1"));

    /* Start replay: idles until tick 100, then +ACT_INTERACT for ~10 ticks. */
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run input_replay_start assets/inputs/press_e"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_pause 0"));

    /* Advance past the press; system disables once E lands at tick 100. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 130"));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event security_node ally_report none none 92 240"));

    /* Plenty of time for the chain to fire if it were going to. The enabled
       test wakes the mech in well under 60 ticks. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 300"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get ai_task mech"));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "disabled-system test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    /* clear_log was called immediately before injecting the report, so any
       wake transition would land in r.output after the clear. */
    TEST_ASSERT_NULL_MESSAGE(
        strstr(r.output, "mech SLEEP -> GO_TO_REPORT"),
        "mech woke up despite security system being disabled");

    const char *cursor = r.output;
    assert_transition_ordered(
        &cursor,
        "ai_task mech: task=MECH_SLEEP",
        "expected mech to remain in MECH_SLEEP after disabled-system drop");

    harness_result_free(&r);
    test_script_free(&s);
}

int run_security_system_tests_suite(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_report_to_node_forwards_through_system_and_wakes_mech);
    RUN_TEST(test_disabled_system_drops_report_and_mech_stays_asleep);
    return UNITY_END();
}
