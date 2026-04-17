#include "harness.h"
#include "unity.h"

#include <stdbool.h>
#include <string.h>

const char *inventory_tests_group_name(void)
{
    return "inventory_tests";
}

static HarnessRunConfig cfg(void)
{
    HarnessRunConfig c = {
        .map_path = "assets/maps/inventory_test.tmx",
        .max_seconds = 120,
        .head_mode = harness_get_default_head_mode(),
        .time_scale = 5.0f,
    };
    return c;
}

void test_upgrade_cooling_consumes_iron_and_upgrades_grav_gun(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set upgrade_station_log 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));

    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run input_replay_start assets/inputs/inventory_test/upgrade_gun"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_pause 0"));
    TEST_ASSERT_TRUE(test_script_add_wait_log(
        &s, "input_trace: replay EOF", 3600));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 30"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "upgrade_gun replay timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_regex(&r, "upgrade_applied:.*kind=cooling.*cost_type=Iron"),
        "expected an upgrade_applied log for the cooling station with Iron cost");
    TEST_ASSERT_FALSE_MESSAGE(
        harness_output_contains(&r, "upgrade_failed:"),
        "did not expect upgrade_failed during the recording");

    harness_result_free(&r);
    test_script_free(&s);
}

void test_upgrade_fails_when_player_has_insufficient_iron(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set upgrade_station_log 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));

    /* The player prefab starts with `initial_each=1` storage, so they begin
     * with 1 Iron already. Zero it so the only iron they have is what they
     * pick up during the replay. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run set_storage_count player Ferus 0"));

    /* Move the second ingot far off-map before the replay starts. The player
     * will still walk to its original spot and press E, but no ingot will be
     * in pickup range, so they arrive at the upgrade station with only one
     * iron — short of the cost of two. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set entity_pos ingot_b 5000 5000"));

    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run input_replay_start assets/inputs/inventory_test/upgrade_gun"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_pause 0"));
    TEST_ASSERT_TRUE(test_script_add_wait_log(
        &s, "input_trace: replay EOF", 3600));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 30"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "insufficient-iron replay timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_regex(&r,
            "upgrade_failed:.*kind=cooling.*reason=insufficient_currency.*have=1"),
        "expected upgrade_failed log with insufficient_currency and have=1");
    TEST_ASSERT_FALSE_MESSAGE(
        harness_output_contains(&r, "upgrade_applied:"),
        "did not expect any upgrade_applied — should have failed on iron");

    harness_result_free(&r);
    test_script_free(&s);
}

int run_inventory_tests_suite(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_upgrade_cooling_consumes_iron_and_upgrades_grav_gun);
    RUN_TEST(test_upgrade_fails_when_player_has_insufficient_iron);
    return UNITY_END();
}
