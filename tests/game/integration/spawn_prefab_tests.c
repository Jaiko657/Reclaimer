#include "harness.h"
#include "unity.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *spawn_prefab_tests_group_name(void)
{
    return "spawn_prefab_tests";
}

static HarnessRunConfig cfg(void)
{
    HarnessRunConfig c = {
        .map_path = "assets/maps/small.tmx",
        .max_seconds = 30,
        .head_mode = harness_get_default_head_mode(),
        .time_scale = 1.0f,
    };
    return c;
}

// Verifies spawn_prefab loads the prefab and produces a live entity. Uses
// pos(...) to set position, then inspect_entity (which reads debug_str
// providers — the same dump path inspect_tool uses on click) to confirm POS
// applied.
void test_spawn_prefab_position_override(void)
{
    TestScript s;
    HarnessResult r = {0};
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s,
        "run spawn_prefab assets/prefabs/test_position_override.ent pos(150,250)"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 2"));
    // No name override -> the prefab's default NAME ("position_default") is what
    // the entity is registered under.
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run inspect_entity position_default"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "spawn_prefab: spawned"),
        "spawn_prefab did not report success");
    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "[inspect] entity="),
        "inspect_entity dump did not run");
    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "NAME(\"position_default\")"),
        "expected entity to have NAME(\"position_default\")");
    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "POS(x=150.000, y=250.000)"),
        "POS override did not apply");

    harness_result_free(&r);
    test_script_free(&s);
}

// Verifies name(...) override replaces the prefab's default NAME and the
// entity is registered under the new name in name_entity_map.
void test_spawn_prefab_name_override(void)
{
    TestScript s;
    HarnessResult r = {0};
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s,
        "run spawn_prefab assets/prefabs/test_name_override.ent pos(10,20) name(name_overridden)"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 2"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run inspect_entity name_overridden"));
    // Default name should NOT be present in the map anymore.
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run inspect_entity name_default"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "NAME(\"name_overridden\")"),
        "NAME debug_str did not show overridden value (lookup of 'name_overridden' failed?)");
    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "inspect_entity: 'name_default' not found"),
        "default name should no longer be bound");

    harness_result_free(&r);
    test_script_free(&s);
}

// Verifies VEL.* overrides flow through the prefab override path and end up
// on the spawned entity's velocity component.
void test_spawn_prefab_velocity_override(void)
{
    TestScript s;
    HarnessResult r = {0};
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s,
        "run spawn_prefab assets/prefabs/test_velocity_override.ent "
        "pos(0,0) name(vel_target) VEL.x(7) VEL.y(-3) VEL.speed(40)"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 2"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run inspect_entity vel_target"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "NAME(\"vel_target\")"),
        "vel test entity not found by name");
    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "VEL(x=7.000, y=-3.000, spd=40.0"),
        "VEL.x/VEL.y/VEL.speed override did not apply");

    harness_result_free(&r);
    test_script_free(&s);
}

// Verifies bad-path failure path: spawn_prefab must report failure cleanly,
// not crash, and the exec script must continue.
void test_spawn_prefab_missing_path_fails_cleanly(void)
{
    TestScript s;
    HarnessResult r = {0};
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s,
        "run spawn_prefab assets/prefabs/does_not_exist.ent pos(0,0)"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "spawn_prefab: failed to spawn"),
        "expected explicit failure message");

    harness_result_free(&r);
    test_script_free(&s);
}

int run_spawn_prefab_tests_suite(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_spawn_prefab_position_override);
    RUN_TEST(test_spawn_prefab_name_override);
    RUN_TEST(test_spawn_prefab_velocity_override);
    RUN_TEST(test_spawn_prefab_missing_path_fails_cleanly);
    return UNITY_END();
}
