#include "harness.h"
#include "unity.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *grav_gun_tests_group_name(void)
{
    return "grav_gun_tests";
}

static HarnessRunConfig cfg(void)
{
    HarnessRunConfig c = {
        .map_path = "assets/maps/grav_gun.tmx",
        .max_seconds = 120,
        .head_mode = harness_get_default_head_mode(),
        .time_scale = 5.0f,
    };
    return c;
}

static void add_common_setup(TestScript *s)
{
    TEST_ASSERT_TRUE(test_script_add_cmd(s, "set log_level debug"));
    TEST_ASSERT_TRUE(test_script_add_cmd(s, "set grav_gun_drop_log 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(s, "clear_log"));
}

static void run_replay_and_quit_with_post(TestScript *s, const char *replay_name,
                                          const char *post_lines)
{
    TEST_ASSERT_TRUE(test_script_add_cmdf(
        s, "run input_replay_start assets/inputs/grav_gun/%s", replay_name));
    TEST_ASSERT_TRUE(test_script_add_cmd(s, "set engine_pause 0"));
    TEST_ASSERT_TRUE(test_script_add_wait_log(
        s, "input_trace: replay EOF", 3600));
    TEST_ASSERT_TRUE(test_script_add_cmd(s, "run engine_run_ticks 60"));

    if (post_lines && post_lines[0]) {
        const char *p = post_lines;
        while (*p) {
            const char *end = strchr(p, '\n');
            size_t n = end ? (size_t)(end - p) : strlen(p);
            if (n > 0) {
                char buf[256];
                if (n >= sizeof(buf)) n = sizeof(buf) - 1;
                memcpy(buf, p, n);
                buf[n] = '\0';
                TEST_ASSERT_TRUE(test_script_add_cmd(s, buf));
            }
            if (!end) break;
            p = end + 1;
        }
    }

    TEST_ASSERT_TRUE(test_script_add_cmd(s, "run platform_exit"));
}

static void run_replay_and_quit(TestScript *s, const char *replay_name)
{
    run_replay_and_quit_with_post(s, replay_name, NULL);
}

void test_grav_gun_out_of_charge_drops_with_noise(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    add_common_setup(&s);
    run_replay_and_quit(&s, "out_of_charge_drops");

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "out-of-charge replay timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_regex(&r, "grav_gun_drop:.*reason=charge_depleted impact=1"),
        "expected charge_depleted drop with impact=1 (noisy)");

    harness_result_free(&r);
    test_script_free(&s);
}

void test_grav_gun_overheat_drops_with_noise(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    add_common_setup(&s);
    run_replay_and_quit(&s, "overheat_drops");

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "overheat replay timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_regex(&r, "grav_gun_drop:.*reason=overheated impact=1"),
        "expected overheated drop with impact=1 (noisy)");

    harness_result_free(&r);
    test_script_free(&s);
}

void test_grav_gun_drop_while_moving_makes_noise(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    add_common_setup(&s);
    run_replay_and_quit(&s, "drop_while_moving_noise");

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "drop-while-moving replay timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_regex(&r, "grav_gun_drop:.*reason=manual impact=1"),
        "expected at least one manual drop with impact=1 (noisy)");

    harness_result_free(&r);
    test_script_free(&s);
}

void test_grav_gun_drop_stationary_is_silent(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    add_common_setup(&s);
    run_replay_and_quit(&s, "drop_stationary_silet");

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "drop-stationary replay timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_regex(&r, "grav_gun_drop:.*reason=manual impact=0"),
        "expected at least one manual drop with impact=0 (silent)");
    TEST_ASSERT_FALSE_MESSAGE(
        harness_output_regex(&r, "grav_gun_drop:.*reason=manual impact=1"),
        "stationary recording produced a noisy manual drop (impact=1)");

    harness_result_free(&r);
    test_script_free(&s);
}

/* Reads the n-th occurrence (1-indexed) of "entity_pos: <idx>:<gen> -> X Y" for
 * the given idx/gen out of captured output. Returns true on success. */
static bool extract_nth_entity_pos(const char *text, int idx, int gen,
                                   int occurrence, float *out_x, float *out_y)
{
    if (!text || occurrence <= 0) return false;

    char prefix[64];
    snprintf(prefix, sizeof(prefix), "entity_pos: %d:%d -> ", idx, gen);
    size_t prefix_len = strlen(prefix);

    const char *cursor = text;
    int seen = 0;
    while ((cursor = strstr(cursor, prefix)) != NULL) {
        seen++;
        const char *vals = cursor + prefix_len;
        if (seen == occurrence) {
            float x = 0.0f, y = 0.0f;
            if (sscanf(vals, "%f %f", &x, &y) != 2) return false;
            *out_x = x;
            *out_y = y;
            return true;
        }
        cursor = vals;
    }
    return false;
}

static float distance_sq(float ax, float ay, float bx, float by)
{
    float dx = ax - bx;
    float dy = ay - by;
    return dx * dx + dy * dy;
}

/* Map entity ids on grav_gun.tmx (stable spawn order):
 *   0:1 = player
 *   1:1 = tardas (non-liftable)
 *   3:1 = broken_screen   (liftable)
 *   4:1 = casing_fragment (liftable)
 */
enum { ENT_PLAYER_IDX = 0, ENT_TARDAS_IDX = 1,
       ENT_BROKEN_SCREEN_IDX = 3, ENT_CASING_FRAGMENT_IDX = 4 };

void test_grav_gun_pushing_liftable_into_non_liftable_moves_the_liftable(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    add_common_setup(&s);
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get entity_pos 1 1"));
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get entity_pos 4 1"));
    run_replay_and_quit_with_post(&s, "moving_liftable_into_none_liftable_moves_it",
                                  "get entity_pos 1 1\nget entity_pos 4 1\n");

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "push-into-non-liftable replay timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    float tardas_x0, tardas_y0, tardas_x1, tardas_y1;
    float lift_x0, lift_y0, lift_x1, lift_y1;
    TEST_ASSERT_TRUE_MESSAGE(extract_nth_entity_pos(r.output, ENT_TARDAS_IDX, 1, 1,
                                                   &tardas_x0, &tardas_y0),
                             "missing pre tardas pos");
    TEST_ASSERT_TRUE_MESSAGE(extract_nth_entity_pos(r.output, ENT_CASING_FRAGMENT_IDX, 1, 1,
                                                   &lift_x0, &lift_y0),
                             "missing pre liftable pos");
    TEST_ASSERT_TRUE_MESSAGE(extract_nth_entity_pos(r.output, ENT_TARDAS_IDX, 1, 2,
                                                   &tardas_x1, &tardas_y1),
                             "missing post tardas pos");
    TEST_ASSERT_TRUE_MESSAGE(extract_nth_entity_pos(r.output, ENT_CASING_FRAGMENT_IDX, 1, 2,
                                                   &lift_x1, &lift_y1),
                             "missing post liftable pos");

    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.5f, tardas_x0, tardas_x1,
                                     "non-liftable tardas moved on x");
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.5f, tardas_y0, tardas_y1,
                                     "non-liftable tardas moved on y");

    float lift_moved_sq = distance_sq(lift_x0, lift_y0, lift_x1, lift_y1);
    char msg[160];
    snprintf(msg, sizeof(msg),
             "liftable did not move enough (start=(%.1f,%.1f) end=(%.1f,%.1f) dist^2=%.1f)",
             lift_x0, lift_y0, lift_x1, lift_y1, lift_moved_sq);
    TEST_ASSERT_TRUE_MESSAGE(lift_moved_sq > 400.0f, msg);

    harness_result_free(&r);
    test_script_free(&s);
}

void test_grav_gun_cannot_lift_a_non_liftable_entity(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    add_common_setup(&s);
    TEST_ASSERT_TRUE(test_script_add_cmd(&s, "get entity_pos 1 1"));
    run_replay_and_quit_with_post(&s, "cant_lift_unliftable",
                                  "get entity_pos 1 1\n");

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "cant-lift replay timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    float t_x0, t_y0, t_x1, t_y1;
    TEST_ASSERT_TRUE_MESSAGE(extract_nth_entity_pos(r.output, ENT_TARDAS_IDX, 1, 1,
                                                   &t_x0, &t_y0),
                             "missing pre tardas pos");
    TEST_ASSERT_TRUE_MESSAGE(extract_nth_entity_pos(r.output, ENT_TARDAS_IDX, 1, 2,
                                                   &t_x1, &t_y1),
                             "missing post tardas pos");

    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.5f, t_x0, t_x1,
                                     "non-liftable tardas moved on x — should not have lifted");
    TEST_ASSERT_FLOAT_WITHIN_MESSAGE(0.5f, t_y0, t_y1,
                                     "non-liftable tardas moved on y — should not have lifted");

    TEST_ASSERT_FALSE_MESSAGE(
        harness_output_regex(&r, "grav_gun_drop:.*entity=1:1"),
        "grav gun emitted a drop event for tardas — implies it was lifted");

    harness_result_free(&r);
    test_script_free(&s);
}

void test_grav_gun_held_entity_can_overlap_player(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    add_common_setup(&s);
    run_replay_and_quit_with_post(&s, "overlap_player",
                                  "get entity_pos 0 1\nget entity_pos 3 1\n");

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "overlap-player replay timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    float px, py, ix, iy;
    TEST_ASSERT_TRUE_MESSAGE(extract_nth_entity_pos(r.output, ENT_PLAYER_IDX, 1, 1,
                                                   &px, &py),
                             "missing post player pos");
    TEST_ASSERT_TRUE_MESSAGE(extract_nth_entity_pos(r.output, ENT_BROKEN_SCREEN_IDX, 1, 1,
                                                   &ix, &iy),
                             "missing post broken_screen pos");

    float d_sq = distance_sq(px, py, ix, iy);
    char msg[160];
    snprintf(msg, sizeof(msg),
             "broken_screen too far from player (player=(%.1f,%.1f) item=(%.1f,%.1f) dist^2=%.1f)",
             px, py, ix, iy, d_sq);
    TEST_ASSERT_TRUE_MESSAGE(d_sq < 625.0f, msg);

    harness_result_free(&r);
    test_script_free(&s);
}

void test_grav_gun_can_place_item_in_tardas(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    add_common_setup(&s);
    run_replay_and_quit_with_post(
        &s, "place_item_in_tardas",
        "run get_storage_count 1 1 BrokenScreen\nrun get_storage_count 1 1 CasingFragment\n");

    TEST_ASSERT_TRUE(harness_run_script(&s, &run_cfg, &r));
    TEST_ASSERT_FALSE_MESSAGE(r.timed_out, "place-in-tardas replay timed out");
    TEST_ASSERT_EQUAL_INT(0, r.exit_code);

    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "get_storage_count: 1:1 BrokenScreen=1"),
        "expected BrokenScreen=1 in tardas after replay");
    TEST_ASSERT_TRUE_MESSAGE(
        harness_output_contains(&r, "get_storage_count: 1:1 CasingFragment=1"),
        "expected CasingFragment=1 in tardas after replay");

    harness_result_free(&r);
    test_script_free(&s);
}

int run_grav_gun_tests_suite(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_grav_gun_out_of_charge_drops_with_noise);
    RUN_TEST(test_grav_gun_overheat_drops_with_noise);
    RUN_TEST(test_grav_gun_drop_while_moving_makes_noise);
    RUN_TEST(test_grav_gun_drop_stationary_is_silent);
    RUN_TEST(test_grav_gun_pushing_liftable_into_non_liftable_moves_the_liftable);
    RUN_TEST(test_grav_gun_cannot_lift_a_non_liftable_entity);
    RUN_TEST(test_grav_gun_held_entity_can_overlap_player);
    RUN_TEST(test_grav_gun_can_place_item_in_tardas);
    return UNITY_END();
}
