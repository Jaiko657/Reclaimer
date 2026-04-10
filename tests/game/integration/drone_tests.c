#include "harness.h"
#include "unity.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *drone_tests_group_name(void)
{
    return "drone_tests";
}

static HarnessRunConfig cfg(void)
{
    HarnessRunConfig c = {
        .map_path = "assets/maps/drone.tmx",
        .max_seconds = 90,
        .head_mode = harness_get_default_head_mode(),
        .time_scale = 4.0f,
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

static bool parse_next_entity_pos(const char **cursor, float *out_x, float *out_y)
{
    if (!cursor || !*cursor || !out_x || !out_y) return false;
    const char *hit = strstr(*cursor, "entity_pos:");
    if (!hit) return false;

    unsigned idx = 0;
    unsigned gen = 0;
    float x = 0.0f;
    float y = 0.0f;
    if (sscanf(hit, "entity_pos: %u:%u -> %f %f", &idx, &gen, &x, &y) != 4) {
        return false;
    }

    const char *next = strchr(hit, '\n');
    *cursor = next ? next + 1 : hit + strlen(hit);
    *out_x = x;
    *out_y = y;
    return true;
}

void test_drone_full_cycle_patrol_spot_radio_wait_return_patrol(void)
{
    /* Integration scenario covering the full drone task loop in drone.tmx:
       1) Drone starts in PATROL (ai_default_task_for_role(DRONE)).
       2) A sight_seen perception event is injected for the player, driving the
          policy layer to enter DRONE_SPOT.
       3) DRONE_SPOT holds for ~1s then transitions to DRONE_RADIO.
       4) DRONE_RADIO navigates the drone to the base entity and, once inside
          the arrival radius, flips to DRONE_WAIT (ally_report pushed).
       5) DRONE_WAIT counts down ~20s (game-time) then transitions to
          DRONE_RETURN.
       6) DRONE_RETURN drives the drone back to the room where it spotted the
          player, then completes to PATROL.
       7) PATROL runs for a short deterministic window and the drone's position
          changes, proving it resumed patrol movement after returning.

       Notes on log usage:
       - Only the `transition` category of task_selection_log is enabled. The
         `execution` category emits `task=X` every tick (2x per AI entity) and
         quickly overflows the 32KB debug log ring buffer, which can cause
         wait_log's forward-cursor to skip past matching lines when the buffer
         wraps.
       - `clear_log` is used between phases to reset both the log buffer and
         wait_log's search cursor so each phase waits against a clean slate.
    */
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set show_nav_plan 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set camera_zoom 1.5"));
    
    /* `transition` covers SPOT->RADIO, RADIO->WAIT, WAIT->RETURN,
       RETURN->PATROL. The PATROL->SPOT hop is logged under the `decision`
       category (it's a policy decision, not an in-task transition), so we
       enable both. `execution` is deliberately left off to keep the 32KB log
       ring buffer from wrapping too aggressively. */
    TEST_ASSERT_TRUE(
        test_script_add_cmd(&s, "set task_selection_log transition,decision 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));

    /* Phase 1: inject sight_seen -> drone enters DRONE_SPOT. The drone is in
       its default PATROL state from spawn; ai_apply_state_for_task only emits
       a transition log line on an actual task-type change, so we drive the
       next transition directly rather than waiting for a per-tick marker. */
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event drone sight_seen player 12 358"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_pause 0"));
    TEST_ASSERT_TRUE(
        test_script_add_wait_log(&s, "drone patrol -> spot", 600));

    /* Phase 2: DRONE_SPOT holds ~1s (63 ticks) then -> DRONE_RADIO. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "drone SPOT -> RADIO", 600));

    /* Phase 3: DRONE_RADIO navigates to the base (room 0 -> room 1 through a
       door). Allow generous time for pathing / door opening. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(
        test_script_add_wait_log(&s, "drone RADIO -> WAIT", 3600));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get ai_task drone"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get entity_anim drone"));

    /* Phase 4: DRONE_WAIT runs a 20s game-time countdown (20 / 0.016 = 1250
       ticks) then -> DRONE_RETURN. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(
        test_script_add_wait_log(&s, "drone WAIT -> RETURN", 3600));

    /* Phase 5: DRONE_RETURN -> PATROL after navigating back into room 0. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(
        test_script_add_wait_log(&s, "drone RETURN -> PATROL", 600));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get ai_task drone"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get entity_anim drone"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get entity_pos drone"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 60"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get ai_task drone"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get entity_pos drone"));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "drone full cycle test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    /* Final behavior assertions: transitions must appear in the expected order.
       This validates progression, not just "string exists somewhere". */
    const char *cursor = r.output;
    assert_transition_ordered(
        &cursor,
        "drone patrol -> spot",
        "missing transition 'drone patrol -> spot' in captured output");
    assert_transition_ordered(
        &cursor,
        "drone SPOT -> RADIO",
        "missing or out-of-order transition 'drone SPOT -> RADIO'");
    assert_transition_ordered(
        &cursor,
        "drone RADIO -> WAIT",
        "missing or out-of-order transition 'drone RADIO -> WAIT'");
    assert_transition_ordered(
        &cursor,
        "drone WAIT -> RETURN",
        "missing or out-of-order transition 'drone WAIT -> RETURN'");
    assert_transition_ordered(
        &cursor,
        "drone RETURN -> PATROL",
        "missing or out-of-order transition 'drone RETURN -> PATROL'");

    const char *state_cursor = r.output;
    assert_transition_ordered(
        &state_cursor,
        "ai_task drone: task=DRONE_WAIT",
        "missing ai_task snapshot after RADIO -> WAIT");
    assert_transition_ordered(
        &state_cursor,
        "room=1",
        "drone did not reach room 1 when reporting to base");
    assert_transition_ordered(
        &state_cursor,
        "entity_anim:",
        "missing entity_anim snapshot during DRONE_WAIT");
    assert_transition_ordered(
        &state_cursor,
        "hover_red_",
        "drone should be red while in report pipeline (DRONE_WAIT)");
    assert_transition_ordered(
        &state_cursor,
        "ai_task drone: task=PATROL",
        "missing ai_task snapshot after RETURN -> PATROL");
    assert_transition_ordered(
        &state_cursor,
        "room=0",
        "drone did not return to room 0 before resuming patrol");
    assert_transition_ordered(
        &state_cursor,
        "entity_anim:",
        "missing entity_anim snapshot after RETURN -> PATROL");
    assert_transition_ordered(
        &state_cursor,
        "hover_blue_",
        "drone should be blue after returning to patrol");
    float patrol_start_x = 0.0f;
    float patrol_start_y = 0.0f;
    TEST_ASSERT_TRUE_MESSAGE(
        parse_next_entity_pos(&state_cursor, &patrol_start_x, &patrol_start_y),
        "missing drone position snapshot immediately after RETURN -> PATROL");
    assert_transition_ordered(
        &state_cursor,
        "ai_task drone: task=PATROL",
        "drone did not remain in PATROL after advancing patrol ticks");
    float patrol_after_x = 0.0f;
    float patrol_after_y = 0.0f;
    TEST_ASSERT_TRUE_MESSAGE(
        parse_next_entity_pos(&state_cursor, &patrol_after_x, &patrol_after_y),
        "missing drone position snapshot after patrol ticks");

    const float patrol_dx = patrol_after_x - patrol_start_x;
    const float patrol_dy = patrol_after_y - patrol_start_y;
    TEST_ASSERT_TRUE_MESSAGE(
        patrol_dx * patrol_dx + patrol_dy * patrol_dy > 4.0f,
        "drone did not move after resuming PATROL");

    harness_result_free(&r);
    test_script_free(&s);
}

void test_drone_returning_spot_event_restarts_spot_radio_pipeline(void)
{
    /* Regression scenario:
       - Drive the drone into DRONE_RETURN.
       - While it is returning, inject another sight_seen event.
       - Verify RETURNING reacts like PATROL and re-enters SPOT->RADIO->WAIT. */
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    run_cfg.max_seconds = 150;
    test_script_init(&s);
    
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set show_nav_plan 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set camera_zoom 1.5"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    
    TEST_ASSERT_TRUE(
        test_script_add_cmd(&s, "set task_selection_log transition,decision 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));

    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event drone sight_seen player 12 358"));
    TEST_ASSERT_TRUE(
        test_script_add_wait_log(&s, "drone patrol -> spot", 600));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "drone SPOT -> RADIO", 600));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(
        test_script_add_wait_log(&s, "drone RADIO -> WAIT", 3600));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(
        test_script_add_wait_log(&s, "drone WAIT -> RETURN", 3600));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 30"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get ai_task drone"));

    /* Freeze right after WAIT -> RETURN, queue the event, then resume so we
       deterministically test RETURN state's reaction path. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_pause 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event drone sight_seen player 12 358"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_pause 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 360"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get ai_task drone"));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "drone returning re-spot test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    const char *cursor = r.output;
    assert_transition_ordered(
        &cursor,
        "drone patrol -> spot",
        "missing transition 'drone patrol -> spot' in captured output");
    assert_transition_ordered(
        &cursor,
        "drone SPOT -> RADIO",
        "missing transition 'drone SPOT -> RADIO' in first cycle");
    assert_transition_ordered(
        &cursor,
        "drone RADIO -> WAIT",
        "missing transition 'drone RADIO -> WAIT' in first cycle");
    assert_transition_ordered(
        &cursor,
        "drone WAIT -> RETURN",
        "missing transition 'drone WAIT -> RETURN' before re-spot");
    assert_transition_ordered(
        &cursor,
        "task DRONE_WAIT -> DRONE_RETURN",
        "missing transition DRONE_WAIT -> DRONE_RETURN before re-spot");
    assert_transition_ordered(
        &cursor,
        "task DRONE_RETURN -> DRONE_SPOT",
        "RETURN did not react to sight_seen like PATROL");
    assert_transition_ordered(
        &cursor,
        "drone SPOT -> RADIO",
        "missing transition 'drone SPOT -> RADIO' in re-spot cycle");

    const char *state_cursor = r.output;
    assert_transition_ordered(
        &state_cursor,
        "ai_task drone: task=DRONE_RETURN",
        "drone was not in DRONE_RETURN before re-spot event");

    harness_result_free(&r);
    test_script_free(&s);
}

void test_drone_pipeline_ignores_redundant_sound_and_sight_events(void)
{
    /* Scenario:
       - Start the normal drone report cycle.
       - While SPOT/RADIO/WAIT are active, inject sound+sight again.
       - Verify the current task does not change due those redundant events. */
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    run_cfg.max_seconds = 150;
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set show_nav_plan 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set camera_zoom 1.5"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set log_level debug"));
    TEST_ASSERT_TRUE(
        test_script_add_cmd(&s, "set task_selection_log transition,decision 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));

    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event drone sight_seen player 12 358"));
    TEST_ASSERT_TRUE(
        test_script_add_wait_log(&s, "drone patrol -> spot", 600));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get ai_task drone"));

    /* Redundant events during DRONE_SPOT must not switch task. */
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event drone sound_noise 12 358 2 none"));
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event drone sight_seen player 12 358"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get ai_task drone"));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_pause 0"));
    TEST_ASSERT_TRUE(test_script_add_wait_log(&s, "drone SPOT -> RADIO", 600));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get ai_task drone"));

    /* Redundant events during DRONE_RADIO must not switch task. */
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event drone sound_noise 12 358 2 none"));
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event drone sight_seen player 12 358"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get ai_task drone"));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_pause 0"));
    TEST_ASSERT_TRUE(
        test_script_add_wait_log(&s, "drone RADIO -> WAIT", 3600));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get ai_task drone"));

    /* Redundant events during DRONE_WAIT must not switch task. */
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event drone sound_noise 12 358 2 none"));
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run add_perception_event drone sight_seen player 12 358"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get ai_task drone"));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set engine_pause 0"));
    TEST_ASSERT_TRUE(
        test_script_add_wait_log(&s, "drone WAIT -> RETURN", 3600));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get ai_task drone"));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "drone redundant event pipeline test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    const char *cursor = r.output;
    assert_transition_ordered(
        &cursor,
        "ai_task drone: task=DRONE_SPOT",
        "missing initial DRONE_SPOT snapshot");
    assert_transition_ordered(
        &cursor,
        "ai_task drone: task=DRONE_SPOT",
        "redundant events should not change DRONE_SPOT");
    assert_transition_ordered(
        &cursor,
        "ai_task drone: task=DRONE_RADIO",
        "missing DRONE_RADIO snapshot");
    assert_transition_ordered(
        &cursor,
        "ai_task drone: task=DRONE_RADIO",
        "redundant events should not change DRONE_RADIO");
    assert_transition_ordered(
        &cursor,
        "ai_task drone: task=DRONE_WAIT",
        "missing DRONE_WAIT snapshot");
    assert_transition_ordered(
        &cursor,
        "ai_task drone: task=DRONE_WAIT",
        "redundant events should not change DRONE_WAIT");
    assert_transition_ordered(
        &cursor,
        "ai_task drone: task=DRONE_RETURN",
        "missing DRONE_RETURN snapshot");

    harness_result_free(&r);
    test_script_free(&s);
}

int run_drone_tests_suite(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_drone_full_cycle_patrol_spot_radio_wait_return_patrol);
    RUN_TEST(test_drone_returning_spot_event_restarts_spot_radio_pipeline);
    RUN_TEST(test_drone_pipeline_ignores_redundant_sound_and_sight_events);
    return UNITY_END();
}
