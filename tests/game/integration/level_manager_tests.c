#include "harness.h"
#include "unity.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *level_manager_tests_group_name(void)
{
    return "level_manager_tests";
}

static HarnessRunConfig cfg(void)
{
    HarnessRunConfig c = {
        .map_path = "assets/maps/small.tmx",
        .max_seconds = 60,
        .head_mode = harness_get_default_head_mode(),
        .time_scale = 1.0f,
    };
    return c;
}

/* -------- Full run cycle: start → generate ahead → go_next → return → next gen -------- */

void test_level_manager_full_run_generates_levels_ahead_and_after_consume(void)
{
    TestScript s;
    HarnessResult r = {0};
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run level_start_run fullcycle 2"));
    /* Block until the worker has finished generating both ahead-levels.
       Avoids racing the async worker against the test's tick budget. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run map_gen_wait_idle"));
    /* In hub: level=0, next=1 ready, ahead=2 ready. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get level_status"));

    /* Visit level 1; consuming it should trigger generation of level 3. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run level_go_next"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 30"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run level_return_hub"));
    /* Consuming the previous level triggers generation of the next one;
       wait for that to finish before checking ready state. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run map_gen_wait_idle"));
    /* Now level=1, next=2 ready, ahead=3 ready. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get level_status"));

    /* Visit level 2; consuming it should trigger generation of level 4. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run level_go_next"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 30"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run level_return_hub"));
    /* Consuming the previous level triggers generation of the next one;
       wait for that to finish before checking ready state. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run map_gen_wait_idle"));
    /* Now level=2, next=3 ready, ahead=4 ready. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get level_status"));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "level manager full cycle test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r,
            "level_status: scene=hub level=0 next=1 ready=true ahead=2 ready=true"),
        "expected hub/level=0 with both next and ahead ready");
    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r,
            "level_status: scene=hub level=1 next=2 ready=true ahead=3 ready=true"),
        "expected hub/level=1 with next=2 ready and ahead=3 ready");
    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r,
            "level_status: scene=hub level=2 next=3 ready=true ahead=4 ready=true"),
        "expected hub/level=2 with next=3 ready and ahead=4 ready");

    harness_result_free(&r);
    test_script_free(&s);
}

/* -------- Player walks into hub load portal → level transition fires --------
 *
 * Exercises the level manager via real player input + scene transition path
 * (no debug commands force the transition). Holds ACT_UP, the player walks
 * into the load portal, level_portal_next system requests go-to-next-level,
 * the fade transition runs, and we end up on level 1.
 */
void test_level_manager_player_walks_into_hub_portal_loads_level(void)
{
    TestScript s;
    HarnessResult r = {0};
    HarnessRunConfig run_cfg = cfg();
    run_cfg.map_path = "assets/maps/start (new).tmx";
    run_cfg.max_seconds = 60;
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));

    /* Wait until the auto-startup run's level 1 is on disk before walking. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run map_gen_wait_idle"));

    /* Walk north into the load portal at the top of the hub. */
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run input_replay_start assets/inputs/level_tests/holdup"));
    /* Time for player to reach the portal + fade-out + load + fade-in. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 600"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run input_replay_stop"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get level_status"));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "hub-portal walk test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    /* Walking into the load portal should transition us to level 1. */
    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "level_status: scene=map level=1"),
        "expected to reach level 1 after walking into hub load portal");

    harness_result_free(&r);
    test_script_free(&s);
}

/* -------- Player walks → level → extraction zone returns to hub --------
 *
 * Full end-to-end via real systems (no debug-command shortcuts for transitions):
 *   1. Player walks into hub load portal → level transition fires.
 *   2. Tardas is teleported onto the extraction zone.
 *   3. extraction_status set ready → unlocks the extraction door.
 *   4. Player walks south through the unlocked door into the zone.
 *   5. Both player + tardas in zone → extraction-zone countdown → return-to-hub.
 *   6. Verify scene=hub.
 */
void test_level_manager_player_walks_to_level_and_extraction_returns_to_hub(void)
{
    TestScript s;
    HarnessResult r = {0};
    HarnessRunConfig run_cfg = cfg();
    run_cfg.map_path = "assets/maps/start (new).tmx";
    run_cfg.max_seconds = 60;
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));

    /* Wait until the auto-startup run's level 1 is on disk before walking. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run map_gen_wait_idle"));

    /* Walk north into the hub load portal. */
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run input_replay_start assets/inputs/level_tests/holdup"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 600"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run input_replay_stop"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get level_status"));

    /* Drop tardas onto the extraction zone (zone is 64x32 centred at (352, 560))
       and unlock the extraction door so the player can walk south into it. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set entity_pos tardas 352 560"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set extraction_status ready"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 30"));

    /* Walk south through the now-open door into the zone. */
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run input_replay_start assets/inputs/level_tests/holddown"));
    /* Time to walk to zone + 5s countdown + return-to-hub fade. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 600"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run input_replay_stop"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get level_status"));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "player-walk extraction cycle test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "level_status: scene=map level=1"),
        "expected to reach level 1 after walking into hub load portal");
    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "extraction_status: EXTRACTION_READY"),
        "extraction_status was not acknowledged");
    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "level_status: scene=hub"),
        "expected to be back in hub after extraction-zone countdown");

    harness_result_free(&r);
    test_script_free(&s);
}

/* -------- Game-over → retry returns to hub --------
 *
 * Walks the player into a level (so we have somewhere non-hub to die from),
 * triggers game_over, waits past the 5s retry delay, then sends a movement
 * keypress (via the holddown recording's +ACT_DOWN edge) which is the real
 * retry-trigger path the running game uses. Verifies the engine ends back in
 * the hub.
 */
void test_level_manager_game_over_retry_returns_to_hub(void)
{
    TestScript s;
    HarnessResult r = {0};
    HarnessRunConfig run_cfg = cfg();
    run_cfg.map_path = "assets/maps/start (new).tmx";
    run_cfg.max_seconds = 60;
    test_script_init(&s);

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "clear_log"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "set visibility_culling 0"));

    /* Wait until the auto-startup run's level 1 is on disk before walking. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run map_gen_wait_idle"));

    /* Get to a level first. */
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run input_replay_start assets/inputs/level_tests/holdup"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 600"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run input_replay_stop"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get level_status"));

    /* Trigger game over. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run game_over"));
    /* Retry delay is 5s = 300 ticks; allow some margin. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 360"));

    /* Send a fresh ACT_DOWN press; game_manager_retry_pressed picks it up. */
    TEST_ASSERT_TRUE(test_script_add_cmd(
        &s, "run input_replay_start assets/inputs/level_tests/holddown"));
    /* Time for retry path: reset_run reloads hub + fade-in. */
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run engine_run_ticks 120"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run input_replay_stop"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get level_status"));

    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "run platform_exit"));

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "game-over retry test timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "level_status: scene=map level=1"),
        "should have walked into level 1 before triggering game over");
    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "game_over: triggered"),
        "expected game_over command to fire");
    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "level_status: scene=hub"),
        "expected retry to return to hub after game over");

    harness_result_free(&r);
    test_script_free(&s);
}

int run_level_manager_tests_suite(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_level_manager_full_run_generates_levels_ahead_and_after_consume);
    RUN_TEST(test_level_manager_player_walks_into_hub_portal_loads_level);
    RUN_TEST(test_level_manager_player_walks_to_level_and_extraction_returns_to_hub);
    RUN_TEST(test_level_manager_game_over_retry_returns_to_hub);
    return UNITY_END();
}
