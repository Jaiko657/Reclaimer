#include "unity.h"

#include "game/services/level/game_level_manager.h"
#include "engine/app/engine_scenes/engine_scenes.h"

#include "level_manager_stubs.h"

#include <string.h>

#define HUB_TMX "assets/maps/start (new).tmx"
#define LEVEL_TRANSITION_FADE_OUT_SEC 0.25f
#define LEVEL_TRANSITION_LOAD_SCREEN_SEC 1.0f

static void prime_run(int ahead_count)
{
    game_level_manager_init();
    game_level_manager_start_run("test_seed", ahead_count);
}

static void tick_until_idle(void)
{
    /* Drive the transition past fade-out + load-screen; then the post-state runs. */
    for (int i = 0; i < 200; ++i) {
        game_level_manager_update(0.016f);
    }
}

void setUp(void)
{
    level_manager_stubs_reset();
    game_level_manager_init();
}

void tearDown(void)
{
    game_level_manager_shutdown();
}

/* -------- init / start_run -------- */

void test_init_starts_in_hub_with_no_active_run(void)
{
    TEST_ASSERT_EQUAL_INT(LEVEL_SCENE_HUB, game_level_manager_current_scene());
    TEST_ASSERT_EQUAL_INT(0, game_level_manager_current_level());
    TEST_ASSERT_FALSE(game_level_manager_is_run_active());
}

void test_hub_path_is_constant(void)
{
    TEST_ASSERT_EQUAL_STRING(HUB_TMX, game_level_manager_hub_tmx_path());
}

void test_start_run_marks_active_and_forwards_to_map_gen(void)
{
    game_level_manager_start_run("seed_1", 2);

    TEST_ASSERT_TRUE(game_level_manager_is_run_active());
    TEST_ASSERT_EQUAL_INT(LEVEL_SCENE_HUB, game_level_manager_current_scene());
    TEST_ASSERT_EQUAL_INT(0, game_level_manager_current_level());

    TEST_ASSERT_EQUAL_INT(1, level_stub_map_gen_start_run_calls());
    TEST_ASSERT_EQUAL_STRING("seed_1", level_stub_map_gen_last_seed());
    TEST_ASSERT_EQUAL_INT(2, level_stub_map_gen_last_ahead());
}

void test_start_run_resets_current_level_to_zero(void)
{
    /* simulate progression (would normally be set by go_to_next_level) */
    prime_run(1);
    level_stub_map_gen_set_ready(1, true);
    game_level_manager_request_go_to_next_level();
    tick_until_idle();
    TEST_ASSERT_EQUAL_INT(1, game_level_manager_current_level());

    /* Start a new run; level resets to 0 */
    game_level_manager_start_run("new_seed", 1);
    TEST_ASSERT_EQUAL_INT(0, game_level_manager_current_level());
    TEST_ASSERT_EQUAL_INT(LEVEL_SCENE_HUB, game_level_manager_current_scene());
}

/* -------- is_next_level_ready -------- */

void test_is_next_level_ready_false_when_no_run(void)
{
    /* No run started: even if the underlying map gen says ready, the
       level manager refuses to peek. */
    level_stub_map_gen_set_ready(1, true);
    TEST_ASSERT_FALSE(game_level_manager_is_next_level_ready());
}

void test_is_next_level_ready_mirrors_map_gen_when_run_active(void)
{
    prime_run(1);

    level_stub_map_gen_set_ready(1, false);
    TEST_ASSERT_FALSE(game_level_manager_is_next_level_ready());

    level_stub_map_gen_set_ready(1, true);
    TEST_ASSERT_TRUE(game_level_manager_is_next_level_ready());
}

/* -------- request_go_to_next_level -------- */

void test_request_go_to_next_with_no_run_is_ignored(void)
{
    /* No start_run called. */
    game_level_manager_request_go_to_next_level();
    tick_until_idle();

    TEST_ASSERT_EQUAL_INT(0, level_stub_scenes_transition_calls());
    TEST_ASSERT_EQUAL_INT(0, game_level_manager_current_level());
    TEST_ASSERT_EQUAL_INT(LEVEL_SCENE_HUB, game_level_manager_current_scene());
}

void test_request_go_to_next_when_ready_transitions_and_consumes(void)
{
    prime_run(1);
    level_stub_map_gen_set_ready(1, true);

    game_level_manager_request_go_to_next_level();
    tick_until_idle();

    TEST_ASSERT_EQUAL_INT(1, game_level_manager_current_level());
    TEST_ASSERT_EQUAL_INT(LEVEL_SCENE_MAP, game_level_manager_current_scene());
    TEST_ASSERT_EQUAL_INT(1, level_stub_scenes_transition_calls());
    TEST_ASSERT_EQUAL_STRING("assets/maps/stub_level_01.tmx",
                             level_stub_scenes_last_transition_path());
    /* consume() fires twice now: once eagerly at begin_transition for prefetch,
       and once again at the end of go_to_next_level as a defensive backstop. */
    TEST_ASSERT_EQUAL_INT(2, level_stub_map_gen_consume_calls());
    TEST_ASSERT_EQUAL_INT(1, level_stub_map_gen_last_consumed_level());
    TEST_ASSERT_EQUAL_INT(1, level_stub_grav_gun_force_equip_calls());
    TEST_ASSERT_EQUAL_INT(1, level_stub_noisemaker_gather_calls());
}

void test_request_go_to_next_when_not_ready_holds_in_waiting_state(void)
{
    prime_run(1);
    level_stub_map_gen_set_ready(1, false);

    game_level_manager_request_go_to_next_level();
    tick_until_idle();

    /* No transition fired; level stayed at 0; waiting_for_ready surfaces in view. */
    TEST_ASSERT_EQUAL_INT(0, level_stub_scenes_transition_calls());
    TEST_ASSERT_EQUAL_INT(0, game_level_manager_current_level());

    level_transition_view_t view = {0};
    TEST_ASSERT_TRUE(game_level_manager_transition_view(&view));
    TEST_ASSERT_TRUE(view.waiting_for_ready);
}

void test_waiting_state_resolves_when_level_becomes_ready(void)
{
    prime_run(1);
    level_stub_map_gen_set_ready(1, false);

    game_level_manager_request_go_to_next_level();
    tick_until_idle(); /* lands in waiting_for_ready */

    level_stub_map_gen_set_ready(1, true);
    /* Once ready, the next update tick finishes the transition. */
    game_level_manager_update(0.016f);

    TEST_ASSERT_EQUAL_INT(1, game_level_manager_current_level());
    TEST_ASSERT_EQUAL_INT(LEVEL_SCENE_MAP, game_level_manager_current_scene());
}

void test_request_during_active_transition_is_ignored(void)
{
    prime_run(1);
    level_stub_map_gen_set_ready(1, true);

    game_level_manager_request_go_to_next_level();
    /* one tick: transition begins (timer set), but not yet finished */
    game_level_manager_update(0.016f);

    /* second request mid-transition is dropped */
    game_level_manager_request_return_to_hub();
    tick_until_idle();

    /* The first transition (go-next) wins; the return-to-hub never fires. */
    TEST_ASSERT_EQUAL_INT(1, game_level_manager_current_level());
    TEST_ASSERT_EQUAL_INT(LEVEL_SCENE_MAP, game_level_manager_current_scene());
    TEST_ASSERT_EQUAL_INT(1, level_stub_scenes_transition_calls());
}

/* -------- request_return_to_hub -------- */

void test_request_return_to_hub_keeps_level_progression(void)
{
    /* Start in MAP scene at level 1 */
    prime_run(1);
    level_stub_map_gen_set_ready(1, true);
    game_level_manager_request_go_to_next_level();
    tick_until_idle();
    TEST_ASSERT_EQUAL_INT(LEVEL_SCENE_MAP, game_level_manager_current_scene());
    TEST_ASSERT_EQUAL_INT(1, game_level_manager_current_level());

    int transitions_before = level_stub_scenes_transition_calls();

    game_level_manager_request_return_to_hub();
    tick_until_idle();

    TEST_ASSERT_EQUAL_INT(LEVEL_SCENE_HUB, game_level_manager_current_scene());
    /* current_level intentionally NOT reset on return */
    TEST_ASSERT_EQUAL_INT(1, game_level_manager_current_level());
    TEST_ASSERT_EQUAL_INT(transitions_before + 1, level_stub_scenes_transition_calls());
    TEST_ASSERT_EQUAL_STRING(HUB_TMX, level_stub_scenes_last_transition_path());
}

/* -------- transition_view -------- */

void test_transition_view_inactive_when_idle(void)
{
    level_transition_view_t view = {0};
    TEST_ASSERT_FALSE(game_level_manager_transition_view(&view));
    TEST_ASSERT_FALSE(view.active);
}

void test_transition_view_progress_advances(void)
{
    prime_run(1);
    level_stub_map_gen_set_ready(1, true);
    game_level_manager_request_go_to_next_level();

    /* First update applies the request and sets timer = FADE_OUT + LOAD_SCREEN
       (1.25s) without consuming dt. Subsequent updates consume dt. */
    game_level_manager_update(0.0f);
    /* Now tick past the fade-out so timer drops below LOAD_SCREEN_SEC
       and the view is visible. */
    game_level_manager_update(LEVEL_TRANSITION_FADE_OUT_SEC + 0.001f);

    level_transition_view_t view = {0};
    TEST_ASSERT_TRUE(game_level_manager_transition_view(&view));
    TEST_ASSERT_TRUE(view.active);
    TEST_ASSERT_TRUE(view.progress >= 0.0f && view.progress <= 1.0f);
    TEST_ASSERT_FALSE(view.waiting_for_ready);

    /* Tick further; progress should monotonically increase. */
    float prev = view.progress;
    game_level_manager_update(0.1f);
    TEST_ASSERT_TRUE(game_level_manager_transition_view(&view));
    TEST_ASSERT_TRUE(view.progress >= prev);
}

/* -------- reset_run (game-over flow) -------- */

void test_reset_run_cancels_clears_state_and_reloads_hub(void)
{
    prime_run(1);
    level_stub_map_gen_set_ready(1, true);
    game_level_manager_request_go_to_next_level();
    tick_until_idle();
    TEST_ASSERT_EQUAL_INT(1, game_level_manager_current_level());
    TEST_ASSERT_EQUAL_INT(LEVEL_SCENE_MAP, game_level_manager_current_scene());

    scene_load_err_t err = game_level_manager_reset_run();

    TEST_ASSERT_EQUAL_INT(SCENE_LOAD_ERR_NONE, err);
    TEST_ASSERT_FALSE(game_level_manager_is_run_active());
    TEST_ASSERT_EQUAL_INT(0, game_level_manager_current_level());
    TEST_ASSERT_EQUAL_INT(LEVEL_SCENE_HUB, game_level_manager_current_scene());
    TEST_ASSERT_EQUAL_INT(1, level_stub_map_gen_cancel_calls());
    TEST_ASSERT_EQUAL_INT(1, level_stub_scenes_reload_fresh_calls());
    TEST_ASSERT_EQUAL_STRING(HUB_TMX, level_stub_scenes_last_reload_path());
}

void test_reset_run_then_start_run_with_new_seed(void)
{
    /* Game-over → retry: reset_run, then start_run with a fresh seed. */
    prime_run(1);

    (void)game_level_manager_reset_run();
    game_level_manager_start_run("retry_seed", 3);

    TEST_ASSERT_TRUE(game_level_manager_is_run_active());
    TEST_ASSERT_EQUAL_INT(LEVEL_SCENE_HUB, game_level_manager_current_scene());
    TEST_ASSERT_EQUAL_INT(0, game_level_manager_current_level());
    TEST_ASSERT_EQUAL_STRING("retry_seed", level_stub_map_gen_last_seed());
    TEST_ASSERT_EQUAL_INT(3, level_stub_map_gen_last_ahead());
    TEST_ASSERT_EQUAL_INT(2, level_stub_map_gen_start_run_calls()); /* prime + retry */
}

/* -------- direct go_to_next_level (bypasses queue) -------- */

void test_go_to_next_level_direct_returns_error_when_not_ready(void)
{
    prime_run(1);
    level_stub_map_gen_set_ready(1, false);

    scene_load_err_t err = game_level_manager_go_to_next_level();
    TEST_ASSERT_EQUAL_INT(SCENE_LOAD_ERR_WORLD_LOAD_FAILED, err);
    TEST_ASSERT_EQUAL_INT(0, game_level_manager_current_level());
    TEST_ASSERT_EQUAL_INT(0, level_stub_scenes_transition_calls());
}

void test_go_to_next_level_rolls_back_state_on_scene_failure(void)
{
    prime_run(1);
    level_stub_map_gen_set_ready(1, true);
    level_stub_scenes_set_transition_result(SCENE_LOAD_ERR_WORLD_LOAD_FAILED);

    scene_load_err_t err = game_level_manager_go_to_next_level();
    TEST_ASSERT_EQUAL_INT(SCENE_LOAD_ERR_WORLD_LOAD_FAILED, err);
    TEST_ASSERT_EQUAL_INT(0, game_level_manager_current_level());
    TEST_ASSERT_EQUAL_INT(LEVEL_SCENE_HUB, game_level_manager_current_scene());
    /* consume() was NOT called for the failed level */
    TEST_ASSERT_EQUAL_INT(0, level_stub_map_gen_consume_calls());
}

void test_return_to_hub_rolls_back_scene_on_failure(void)
{
    prime_run(1);
    level_stub_map_gen_set_ready(1, true);
    game_level_manager_request_go_to_next_level();
    tick_until_idle();
    TEST_ASSERT_EQUAL_INT(LEVEL_SCENE_MAP, game_level_manager_current_scene());

    level_stub_scenes_set_transition_result(SCENE_LOAD_ERR_WORLD_LOAD_FAILED);
    scene_load_err_t err = game_level_manager_return_to_hub();

    TEST_ASSERT_EQUAL_INT(SCENE_LOAD_ERR_WORLD_LOAD_FAILED, err);
    TEST_ASSERT_EQUAL_INT(LEVEL_SCENE_MAP, game_level_manager_current_scene());
}

void test_transition_view_text_when_returning_to_hub(void)
{
    /* Get into MAP scene first. */
    prime_run(1);
    level_stub_map_gen_set_ready(1, true);
    game_level_manager_request_go_to_next_level();
    tick_until_idle();

    /* Now request return-to-hub and tick into the visible window. */
    game_level_manager_request_return_to_hub();
    game_level_manager_update(0.0f);
    game_level_manager_update(LEVEL_TRANSITION_FADE_OUT_SEC + 0.001f);

    level_transition_view_t view = {0};
    TEST_ASSERT_TRUE(game_level_manager_transition_view(&view));
    TEST_ASSERT_EQUAL_STRING("Returning to Hub", view.title);
    TEST_ASSERT_EQUAL_STRING("Recycling route data", view.subtitle);
}

void test_reset_run_logs_error_when_hub_reload_fails(void)
{
    prime_run(1);
    level_stub_scenes_set_reload_fresh_result(SCENE_LOAD_ERR_WORLD_LOAD_FAILED);

    scene_load_err_t err = game_level_manager_reset_run();

    /* reset_run still flips state to HUB even if reload fails — caller
       is expected to handle the error. */
    TEST_ASSERT_EQUAL_INT(SCENE_LOAD_ERR_WORLD_LOAD_FAILED, err);
    TEST_ASSERT_FALSE(game_level_manager_is_run_active());
    TEST_ASSERT_EQUAL_INT(0, game_level_manager_current_level());
    TEST_ASSERT_EQUAL_INT(LEVEL_SCENE_HUB, game_level_manager_current_scene());
    TEST_ASSERT_EQUAL_INT(1, level_stub_scenes_reload_fresh_calls());
}

/* -------- visibility integration -------- */

void test_transition_drives_visibility_fades(void)
{
    prime_run(1);
    level_stub_map_gen_set_ready(1, true);

    game_level_manager_request_go_to_next_level();
    tick_until_idle();

    TEST_ASSERT_EQUAL_INT(1, level_stub_visibility_fade_out_calls());
    TEST_ASSERT_EQUAL_INT(1, level_stub_visibility_fade_in_calls());
}
