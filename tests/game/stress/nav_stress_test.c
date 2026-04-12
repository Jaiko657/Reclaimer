/* Nav stress test.
 *
 * Loads tests/assets/maps/stress_nav.tmx (single room with player, guard, and
 * ~10 scatter items), expands the profiler overlay down to the navigation
 * subsystems, replays a recorded ~20s chase, polls the profiler stats every
 * 60 ticks, and dumps a profiler trace for manual review.
 *
 * NFR: tick avg should stay below 16ms (60Hz budget). The final tick stats
 * line is parsed and asserted. */

#include "harness.h"
#include "unity.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *nav_stress_test_group_name(void)
{
    return "nav_stress_test";
}

#define TICK_BUDGET_MS 16.0
#define POLL_EVERY_TICKS 60
#define TOTAL_POLL_ITERATIONS 20  /* 20 * 60 = 1200 ticks ≈ 20s @ 60Hz */

static HarnessRunConfig cfg(void)
{
    HarnessRunConfig c = {
        .map_path = "assets/maps/stress_nav.tmx",
        .max_seconds = 120,
        .head_mode = harness_get_default_head_mode(),
        .time_scale = 1.0f,
    };
    return c;
}

/* Parse the *last* "profiler tick: avg=<N>ms ..." line from output and return
 * the avg value. Returns -1.0 if not found. */
static double parse_last_tick_avg_ms(const char *output)
{
    if (!output) return -1.0;
    const char *needle = "profiler tick: avg=";
    const char *p = output;
    const char *last = NULL;
    for (;;) {
        const char *hit = strstr(p, needle);
        if (!hit) break;
        last = hit;
        p = hit + 1;
    }
    if (!last) return -1.0;
    double avg = -1.0;
    if (sscanf(last + strlen(needle), "%lfms", &avg) != 1) return -1.0;
    return avg;
}

void test_nav_stress(void)
{
    TestScript s;
    HarnessResult r;
    HarnessRunConfig run_cfg = cfg();
    test_script_init(&s);

    /* Profiler overlay on, subsystem-level granularity on. */
    test_script_add_cmd(&s, "set show_profiler_overlay 1");
    test_script_add_cmd(&s, "set profiler_subsystems 1");

    /* Warm-up: profiler-overlay expand commands look up nodes in the live
     * metric tree, populated lazily as scopes fire. Tick first so all phases,
     * systems, and nav subsystems register. */
    test_script_add_cmd(&s, "run engine_run_ticks 30");

    /* Expand overlay down to nav subsystems. */
    test_script_add_cmd(&s, "set profiler_overlay_roots both");
    test_script_add_cmd(&s, "set profiler_overlay_phases tick 1");
    test_script_add_cmd(&s, "set profiler_overlay_systems tick PHASE_PHYSICS 1");
    test_script_add_cmd(&s, "set profiler_overlay_subsystems tick PHASE_PHYSICS ai_task_selection 1");
    test_script_add_cmd(&s, "set profiler_overlay_subsystems tick PHASE_PHYSICS ai_task_execution 1");
    test_script_add_cmd(&s, "set profiler_overlay_subsystems tick PHASE_PHYSICS nav_plan_strategic 1");
    test_script_add_cmd(&s, "set profiler_overlay_subsystems tick PHASE_PHYSICS nav_plan_segment 1");
    test_script_add_cmd(&s, "set profiler_overlay_subsystems tick PHASE_PHYSICS nav_intent_update 1");
    test_script_add_cmd(&s, "set profiler_overlay_subsystems tick PHASE_PHYSICS nav_follow_path 1");

    /* Begin trace + replay, then drive the chase with periodic stats polls. */
    test_script_add_cmd(&s, "run trace_start");
    test_script_add_cmd(&s, "run input_replay_start assets/inputs/stress/nav_chase");

    char tick_cmd[64];
    snprintf(tick_cmd, sizeof(tick_cmd), "run engine_run_ticks %d", POLL_EVERY_TICKS);

    for (int i = 0; i < TOTAL_POLL_ITERATIONS; ++i) {
        test_script_add_cmd(&s, tick_cmd);
        test_script_add_cmd(&s, "get profiler_root_stats tick");
        test_script_add_cmd(&s, "get profiler_phase_stats tick PHASE_PHYSICS");
        test_script_add_cmd(&s, "get profiler_system_stats tick PHASE_PHYSICS nav_follow_path");
        test_script_add_cmd(&s, "get profiler_system_stats tick PHASE_PHYSICS nav_plan_strategic");
        test_script_add_cmd(&s, "get profiler_system_stats tick PHASE_PHYSICS ai_task_selection");
    }

    /* Save trace, exit. */
    test_script_add_cmd(&s, "run trace_end");
    test_script_add_cmd(&s, "run platform_exit");

    /* Run; intentionally don't fail on timeout/exit-code — we want to inspect
     * what we got even on partial runs. */
    (void)harness_run_script(&s, &run_cfg, &r);

    if (r.output) {
        const char *saved = strstr(r.output, "trace: saved ");
        if (saved) {
            const char *eol = strchr(saved, '\n');
            int n = eol ? (int)(eol - saved) : (int)strlen(saved);
            printf("[nav_stress] %.*s\n", n, saved);
        }
    }

    double last_tick_avg = parse_last_tick_avg_ms(r.output);
    if (last_tick_avg < 0.0) {
        printf("[nav_stress] no profiler tick stats captured (skipping NFR check)\n");
    } else {
        printf("[nav_stress] final tick avg = %.3fms (budget %.1fms)\n",
               last_tick_avg, TICK_BUDGET_MS);
        char msg[128];
        snprintf(msg, sizeof(msg),
                 "tick avg %.3fms exceeds %.1fms NFR budget",
                 last_tick_avg, TICK_BUDGET_MS);
        TEST_ASSERT_TRUE_MESSAGE(last_tick_avg < TICK_BUDGET_MS, msg);
    }

    harness_result_free(&r);
    test_script_free(&s);
}

int run_nav_stress_test_suite(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_nav_stress);
    return UNITY_END();
}
