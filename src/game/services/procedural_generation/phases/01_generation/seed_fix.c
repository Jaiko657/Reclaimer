// Phase 01 / seedFix — high-level regenerate loop that retries with
// successive seeds until post-generation and post-structural validation pass.

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "internal.h"
#include "../02_structural/structural.h"

// in the environment; used to pinpoint which structural pass first diverges
static void trace_grid(const char *label, const Dungeon *d) {
    static int enabled = -1;
    if (enabled < 0) enabled = getenv("DUNGEON_TRACE") != NULL;
    if (!enabled) return;
    uint32_t h = 0x811c9dc5u;
    int n = d->grid.width * d->grid.height;
    for (int i = 0; i < n; ++i) {
        h ^= (uint32_t)(d->grid.cells[i] & 0xff);
        h = (uint32_t)(h * 0x01000193u);
    }
    fprintf(stderr, "[trace] %s grid=%08x\n", label, h);
}

// Private stats block; exposed via dungeon_get_last_seed_fix_stats() so the
// TMX exporter can record the fix-loop outcome in the logLines blob.
static SeedFixStats g_last_seed_fix_stats;

const char *generate_status_string(GenerateStatus status) {
    switch (status) {
        case GENERATE_STATUS_SUCCESS: return "success";
        case GENERATE_STATUS_INVALID_REQUEST: return "invalid request";
        case GENERATE_STATUS_POST_GENERATION_MAX_ATTEMPTS: return "post-generation validation failed after max attempts";
        case GENERATE_STATUS_POST_STRUCTURAL_MAX_ATTEMPTS: return "post-structural validation failed after max attempts";
        case GENERATE_STATUS_POST_PLACEMENT_MAX_ATTEMPTS: return "post-placement validation failed after max attempts";
        case GENERATE_STATUS_TMX_EXPORT_FAILED: return "TMX export failed";
        default: return "internal generation error";
    }
}

void seed_fix_stats_reset(void) {
    g_last_seed_fix_stats.post_generation_failures = 0;
    g_last_seed_fix_stats.post_structural_failures = 0;
    g_last_seed_fix_stats.post_placement_failures = 0;
    g_last_seed_fix_stats.status = GENERATE_STATUS_SUCCESS;
}

void seed_fix_stats_set(int post_generation_failures, int post_structural_failures,
                        GenerateStatus status) {
    g_last_seed_fix_stats.post_generation_failures = post_generation_failures;
    g_last_seed_fix_stats.post_structural_failures = post_structural_failures;
    g_last_seed_fix_stats.status = status;
}

void dungeon_get_last_seed_fix_stats(SeedFixStats *out) {
    if (!out) return;
    *out = g_last_seed_fix_stats;
}

GenerateStatus dungeon_regenerate(Dungeon *d, const DungeonConfig *base_cfg,
                                          uint32_t *out_effective_seed) {
    if (!d || !base_cfg) return GENERATE_STATUS_INTERNAL_ERROR;
    DungeonConfig cfg = *base_cfg;
    uint32_t numeric_seed = base_cfg->seed;
    cfg.seed = numeric_seed;

    seed_fix_stats_reset();
    int post_generation_failures = 0;
    int post_structural_failures = 0;
    GenerateStatus last_failure_status = GENERATE_STATUS_SUCCESS;

    // Deterministic attempt-count budget.
    // they land on regardless of host speed.
    const int max_attempts =
        base_cfg->seed_fix_max_attempts > 0 ? base_cfg->seed_fix_max_attempts : 500;

    for (int attempt = 0; attempt < max_attempts; ++attempt) {
        fprintf(stderr, "[cgen] attempt %d seed=%u\n", attempt, numeric_seed);
        dungeon_free(d);
        cfg.seed = numeric_seed;
        if (!dungeon_generate(d, &cfg)) {
            fprintf(stderr, "[cgen] dungeon_generate failed\n");
            return GENERATE_STATUS_INTERNAL_ERROR;
        }
        fprintf(stderr, "[cgen] dungeon_generate ok\n");

        // Post-generation validation: try in-place repath repair before rerolling the seed.
        if (cfg.seed_fix_post_generation && dungeon_has_corner_exit_rooms(d)) {
            bool repaired =
                dungeon_try_repair_corner_exits_by_repath(d, &cfg, 8) &&
                !dungeon_has_corner_exit_rooms(d);
            if (!repaired) {
                fprintf(stderr, "[cgen] post-generation validation failed after repair (corner exits)\n");
                post_generation_failures++;
                last_failure_status = GENERATE_STATUS_POST_GENERATION_MAX_ATTEMPTS;
                numeric_seed += 1;
                continue;
            }
            fprintf(stderr, "[cgen] post-generation validation repaired in-place\n");
        }

        trace_grid("structural:start", d);
        if (cfg.expand_rooms) {
            int iter = 0;
            while (dungeon_expand_rooms_along_straight_corridors(d) && iter < 6) {
                iter++;
            }
        }
        trace_grid("structural:expand", d);
        if (cfg.join_rooms)       dungeon_join_rooms(d);
        trace_grid("structural:join", d);
        if (cfg.widen_doors)      dungeon_widen_doors(d);
        trace_grid("structural:widen", d);
        if (cfg.fix_two_tall_gaps) dungeon_fix_two_tall_vertical_gaps(d);
        trace_grid("structural:fix2tall", d);
        if (cfg.fix_one_tile_teeth) dungeon_remove_one_tile_teeth(d);
        trace_grid("structural:teeth", d);

        // Recompute the bad-corner bitmap post-structural-passes. The flag is
        // cached on the Dungeon during initial pathfinding/repair, but after
        // widen_doors / join_rooms / expand_rooms the geometry may have moved
        // here for the same reason.
        dungeon_compute_bad_corner_rooms(d);

        if (cfg.seed_fix_post_structural &&
            (dungeon_has_corner_exit_rooms(d) || dungeon_has_invalid_hallway_components(d))) {
            fprintf(stderr, "[cgen] post-structural validation failed, retrying with next seed\n");
            post_structural_failures++;
            last_failure_status = GENERATE_STATUS_POST_STRUCTURAL_MAX_ATTEMPTS;
            numeric_seed += 1;
            continue;
        }

        // Cache the invalid-hallway-component cells for debug tooling
        // Not consumed by TMX export.
        dungeon_compute_bad_hallway_cells(d);

        if (out_effective_seed) *out_effective_seed = numeric_seed;
        seed_fix_stats_set(post_generation_failures, post_structural_failures, GENERATE_STATUS_SUCCESS);
        return GENERATE_STATUS_SUCCESS;
    }

    fprintf(stderr, "[cgen] seed-fix exhausted %d attempts\n", max_attempts);
    if (out_effective_seed) *out_effective_seed = numeric_seed;
    if (last_failure_status == GENERATE_STATUS_SUCCESS) {
        last_failure_status = GENERATE_STATUS_INTERNAL_ERROR;
    }
    seed_fix_stats_set(post_generation_failures, post_structural_failures, last_failure_status);
    return last_failure_status;
}
