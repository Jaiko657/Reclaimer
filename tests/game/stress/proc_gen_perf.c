// Standalone benchmark: time pipeline_generate_tmx() for level 1, seed "matthew", N runs.
// Built by tests/game/stress/build_proc_gen_perf.c.

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "game/services/procedural_generation/config_factory.h"
#include "game/services/procedural_generation/dungeon.h"
#include "game/services/procedural_generation/lib/rng.h"
#include "game/services/procedural_generation/pipeline.h"

#define RUN_COUNT 100
static const int LEVEL = 1;

static double seconds_between(struct timespec a, struct timespec b)
{
    return (double)(b.tv_sec - a.tv_sec) + (double)(b.tv_nsec - a.tv_nsec) / 1e9;
}

int main(void)
{
    struct timespec seed_now;
    clock_gettime(CLOCK_REALTIME, &seed_now);
    srand((unsigned)(seed_now.tv_sec ^ seed_now.tv_nsec));

    const char *log_path = "seed-gen-output.log";
    FILE *log = fopen(log_path, "w");
    if (!log) {
        fprintf(stderr, "could not open %s for writing\n", log_path);
        return 1;
    }

    char start_iso[32] = {0};
    struct tm tm_buf;
    if (gmtime_r(&seed_now.tv_sec, &tm_buf)) {
        strftime(start_iso, sizeof(start_iso), "%Y-%m-%dT%H:%M:%SZ", &tm_buf);
    }
    fprintf(log, "# proc_gen_perf log\n");
    fprintf(log, "# started_utc=%s level=%d runs=%d\n", start_iso, LEVEL, RUN_COUNT);
    fprintf(log, "# columns: run seed status ms\n");

    double total = 0.0;
    int successes = 0;

    for (int i = 0; i < RUN_COUNT; ++i) {
        char seed_buf[32];
        snprintf(seed_buf, sizeof(seed_buf), "rand_%08x", (unsigned)rand());

        DungeonConfig cfg = config_factory_config_for_level(LEVEL);
        cfg.seed = hash_string_to_seed(seed_buf);

        PipelineResult result;
        struct timespec t0, t1;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        GenerateStatus status = pipeline_generate_tmx(&cfg, seed_buf, &result);
        clock_gettime(CLOCK_MONOTONIC, &t1);

        double ms = seconds_between(t0, t1) * 1000.0;
        const char *status_str = (status == GENERATE_STATUS_SUCCESS) ? "ok" : "fail";
        fprintf(log, "%3d %s %s %.3f\n", i + 1, seed_buf, status_str, ms);

        if (status != GENERATE_STATUS_SUCCESS) {
            fprintf(stderr, "run %d (seed=%s): generation failed (status=%d)\n",
                    i + 1, seed_buf, (int)status);
            pipeline_result_free(&result);
            continue;
        }
        total += ms / 1000.0;
        ++successes;
        pipeline_result_free(&result);
    }

    if (successes == 0) {
        fprintf(stderr, "all %d runs failed; no average to report\n", RUN_COUNT);
        fprintf(log, "# all runs failed\n");
        fclose(log);
        return 1;
    }

    double avg_ms = (total / (double)successes) * 1000.0;
    fprintf(log, "# avg_ms=%.3f successes=%d/%d\n", avg_ms, successes, RUN_COUNT);
    fclose(log);

    printf("proc_gen_perf: level=%d random_seeds runs=%d/%d avg=%.3f ms (log: %s)\n",
           LEVEL, successes, RUN_COUNT, avg_ms, log_path);
    return 0;
}
