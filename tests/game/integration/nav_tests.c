#include "harness.h"
#include "unity.h"

#include <stdio.h>

const char *nav_tests_group_name(void)
{
    return "nav_tests";
}

static HarnessRunConfig cfg(void)
{
    HarnessRunConfig c = {
        .map_path = "assets/maps/loop.tmx",
        .max_seconds = 30,
        .head_mode = harness_get_default_head_mode(),
        .time_scale = 2.0f,
    };
    return c;
}

void setUp(void) {}
void tearDown(void) {}

void test_nav_goal_reach_plus_100px(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_cat_filter clear"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_cat_allow NAV"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set camera_zoom 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set show_nav_plan 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set show_door_state 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set nav_plan_log 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set nav_target ai_nav exact point 200 400"));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "nav_intent ai_nav reached goal", 900));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);
    TEST_ASSERT_TRUE(harness_output_regex(&r, "nav_intent ai_nav reached goal .*goal=\\(200\\.0,400\\.0\\)"));

    harness_result_free(&r);
    test_script_free(&s);
}

void test_nav_close_waypoint_lands_without_overshoot_loop(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_cat_filter clear"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_cat_allow NAV"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set camera_target ai_nav"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set camera_zoom 7"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set show_ecs_colliders 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set show_nav_plan 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set nav_plan_log 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_pause 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set entity_pos ai_nav 272.143 360.701"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 20"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set nav_target ai_nav exact point 272 362"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get entity_pos ai_nav"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 20"));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "nav_intent ai_nav reached_goal_target=(272.0,362.0)", 30));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "close waypoint test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);
    TEST_ASSERT_TRUE(harness_output_regex(&r, "entity_pos: [0-9]+:[0-9]+ -> 272\\.0 362\\.0"));
    TEST_ASSERT_TRUE(harness_output_contains(&r, "nav_intent ai_nav reached_goal_target=(272.0,362.0)"));

    harness_result_free(&r);
    test_script_free(&s);
}

void test_nav_room3_reach(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_cat_filter clear"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_cat_allow NAV"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set camera_zoom 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set show_nav_plan 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set show_door_state 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set nav_plan_log 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set door_registry_log 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set nav_target ai_nav exact point 160 80"));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "nav_intent ai_nav reached_goal_target=(160.0,80.0)", 1200));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);
    TEST_ASSERT_TRUE(harness_output_regex(&r, "nav_intent ai_nav reached goal .*goal=\\(160\\.0,80\\.0\\)"));

    harness_result_free(&r);
    test_script_free(&s);
}

void test_nav_lock_1_3_force_room2(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_cat_filter clear"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_cat_allow NAV"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set camera_zoom 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set show_nav_plan 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set show_door_state 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set nav_plan_log 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set door_registry_log 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set door_lock door_entity_1_3-a 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get door_lock door_entity_1_3-a"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set nav_target ai_nav exact point 160 80"));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "nav_intent ai_nav reached_goal_target=(160.0,80.0)", 1200));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);
    TEST_ASSERT_TRUE(harness_output_regex(&r, "nav_intent ai_nav reached goal .*goal=\\(160\\.0,80\\.0\\)"));
    TEST_ASSERT_TRUE(harness_output_regex(&r, "route_steps ai_nav: room0 -> room2\\(door[0-9]+\\) -> room3"));

    harness_result_free(&r);
    test_script_free(&s);
}

void test_nav_midroute_lock_flip_reroutes(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_cat_filter clear"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_cat_allow NAV"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set camera_zoom 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set show_nav_plan 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set show_door_state 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set nav_plan_log 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set door_registry_log 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set door_lock door_entity_1_3-a 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set door_lock door_entity_2_3-a 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set nav_target ai_nav exact point 160 80"));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "follow ai_nav room_start room2", 1200));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set door_lock door_entity_2_3-a 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set door_lock door_entity_1_3-a 0"));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "nav_intent ai_nav reached_goal_target=(160.0,80.0)", 1200));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);
    TEST_ASSERT_TRUE(harness_output_regex(&r, "nav_intent ai_nav reached goal .*goal=\\(160\\.0,80\\.0\\)"));
    TEST_ASSERT_TRUE(harness_output_regex(&r, "follow ai_nav room_start room2|follow ai_nav room_transition room-1 -> room2"));
    TEST_ASSERT_TRUE(
        harness_output_regex(&r, "route_steps ai_nav: room2 -> room0\\(door[0-9]+\\) -> room1\\(door[0-9]+\\) -> room3") ||
        harness_output_regex(&r, "route_steps ai_nav: room0 -> room1\\(door[0-9]+\\) -> room3")
    );

    harness_result_free(&r);
    test_script_free(&s);
}

void test_nav_open_door_lock_flip_reroutes(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_cat_filter clear"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_cat_allow NAV,DOOR"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set camera_zoom 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set show_nav_plan 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set show_door_state 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set nav_plan_log 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set door_registry_log 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set door_lock door_entity_1_3-a 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set door_lock door_entity_2_3-a 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set nav_target ai_nav exact point 160 80"));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "door_entity_2_3-a OPEN (anim_done)", 1200));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set door_lock door_entity_2_3-a 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set door_lock door_entity_1_3-a 0"));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "nav_intent ai_nav reached_goal_target=(160.0,80.0)", 1200));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);
    TEST_ASSERT_TRUE(harness_output_regex(&r, "door_entity_2_3-a OPEN \\(anim_done\\)"));
    TEST_ASSERT_TRUE(harness_output_regex(&r, "door_lock: door_entity_2_3-a .*locked=1"));
    TEST_ASSERT_TRUE(harness_output_regex(&r, "nav_intent ai_nav reached goal .*goal=\\(160\\.0,80\\.0\\)"));
    TEST_ASSERT_TRUE(
        harness_output_regex(&r, "route_steps ai_nav: room2 -> room0\\(door[0-9]+\\) -> room1\\(door[0-9]+\\) -> room3") ||
        harness_output_regex(&r, "route_steps ai_nav: room0 -> room1\\(door[0-9]+\\) -> room3")
    );

    harness_result_free(&r);
    test_script_free(&s);
}

int run_nav_tests_suite(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_nav_goal_reach_plus_100px);
    RUN_TEST(test_nav_close_waypoint_lands_without_overshoot_loop);
    RUN_TEST(test_nav_room3_reach);
    RUN_TEST(test_nav_lock_1_3_force_room2);
    RUN_TEST(test_nav_midroute_lock_flip_reroutes);
    RUN_TEST(test_nav_open_door_lock_flip_reroutes);
    return UNITY_END();
}
