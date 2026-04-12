// Phase 01 / generator — single-pass pipeline (steps 0..5)

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"
#include "../../proc_gen_debug.h"

// ---- DUNGEON_TRACE helpers (FNV-1a) ----
// emitted when the env var is set; used to pinpoint the exact step where
static uint32_t fnv1a_str(const char *s) {
    uint32_t h = 0x811c9dc5u;
    for (; *s; ++s) {
        h ^= (uint32_t)(unsigned char)*s;
        h = (uint32_t)(h * 0x01000193u);
    }
    return h;
}

static uint32_t fnv1a_bytes(const uint8_t *b, size_t n) {
    uint32_t h = 0x811c9dc5u;
    for (size_t i = 0; i < n; ++i) {
        h ^= (uint32_t)b[i];
        h = (uint32_t)(h * 0x01000193u);
    }
    return h;
}

// Grow-on-demand scratch buffer for per-step string fingerprints.
static char g_scratch[1 << 16];

static void trace_step(const char *label, const Dungeon *d, uint32_t rng_state) {
    if (!proc_gen_log_get_category(PROC_GEN_LOG_GENERATION)) return;

    char line[2048];
    size_t lo = 0;
    int w = snprintf(line + lo, sizeof(line) - lo, "trace %s rng=%u", label, rng_state);
    if (w > 0) lo += (size_t)w;

    if (d->grid.cells) {
        size_t n = (size_t)d->grid.width * (size_t)d->grid.height;
        uint32_t h = fnv1a_bytes(d->grid.cells, n);
        w = snprintf(line + lo, sizeof(line) - lo, " grid=%08x", h);
        if (w > 0) lo += (size_t)w;
    }
    if (d->rooms && d->room_count > 0) {
        size_t off = 0;
        for (int i = 0; i < d->room_count && off + 48 < sizeof(g_scratch); ++i) {
            int n = snprintf(g_scratch + off, sizeof(g_scratch) - off,
                             i ? "|%d,%d,%d,%d" : "%d,%d,%d,%d",
                             d->rooms[i].x, d->rooms[i].y, d->rooms[i].w, d->rooms[i].h);
            if (n < 0) break;
            off += (size_t)n;
        }
        g_scratch[off] = '\0';
        w = snprintf(line + lo, sizeof(line) - lo, " rooms[%d]=%08x",
                     d->room_count, fnv1a_str(g_scratch));
        if (w > 0) lo += (size_t)w;
    }
    if (d->points && d->point_count > 0) {
        size_t off = 0;
        for (int i = 0; i < d->point_count && off + 64 < sizeof(g_scratch); ++i) {
            int n = snprintf(g_scratch + off, sizeof(g_scratch) - off,
                             i ? "|%g,%g" : "%g,%g",
                             d->points[i].x, d->points[i].y);
            if (n < 0) break;
            off += (size_t)n;
        }
        g_scratch[off] = '\0';
        w = snprintf(line + lo, sizeof(line) - lo, " points[%d]=%08x",
                     d->point_count, fnv1a_str(g_scratch));
        if (w > 0) lo += (size_t)w;
    }
    if (d->mst_edges && d->mst_edge_count > 0) {
        size_t off = 0;
        for (int i = 0; i < d->mst_edge_count && off + 32 < sizeof(g_scratch); ++i) {
            int n = snprintf(g_scratch + off, sizeof(g_scratch) - off,
                             i ? "|%d,%d" : "%d,%d",
                             d->mst_edges[i].u, d->mst_edges[i].v);
            if (n < 0) break;
            off += (size_t)n;
        }
        g_scratch[off] = '\0';
        w = snprintf(line + lo, sizeof(line) - lo, " mst[%d]=%08x",
                     d->mst_edge_count, fnv1a_str(g_scratch));
        if (w > 0) lo += (size_t)w;
    }
    if (d->selected_edges && d->selected_edge_count > 0) {
        size_t off = 0;
        for (int i = 0; i < d->selected_edge_count && off + 32 < sizeof(g_scratch); ++i) {
            int n = snprintf(g_scratch + off, sizeof(g_scratch) - off,
                             i ? "|%d,%d" : "%d,%d",
                             d->selected_edges[i].u, d->selected_edges[i].v);
            if (n < 0) break;
            off += (size_t)n;
        }
        g_scratch[off] = '\0';
        w = snprintf(line + lo, sizeof(line) - lo, " edges[%d]=%08x",
                     d->selected_edge_count, fnv1a_str(g_scratch));
        if (w > 0) lo += (size_t)w;
    }
    if (d->paths && d->path_count > 0) {
        size_t off = 0;
        for (int i = 0; i < d->path_count && off + 32 < sizeof(g_scratch); ++i) {
            for (int k = 0; k < d->paths[i].length && off + 32 < sizeof(g_scratch); ++k) {
                const char *sep = (i == 0 && k == 0) ? "" : (k == 0 ? "|" : ";");
                int n = snprintf(g_scratch + off, sizeof(g_scratch) - off,
                                 "%s%d,%d", sep,
                                 d->paths[i].cells[k].x, d->paths[i].cells[k].y);
                if (n < 0) break;
                off += (size_t)n;
            }
        }
        g_scratch[off] = '\0';
        w = snprintf(line + lo, sizeof(line) - lo, " paths[%d]=%08x",
                     d->path_count, fnv1a_str(g_scratch));
        if (w > 0) lo += (size_t)w;
    }

    PROC_GEN_LOG(PROC_GEN_LOG_GENERATION, "%s", line);
}

bool dungeon_generate(Dungeon *d, const DungeonConfig *cfg) {
    if (!d || !cfg) return false;
    uint32_t rng_state = cfg->seed;
    PROC_GEN_LOG(PROC_GEN_LOG_GENERATION, " step0_init");
    if (!dungeon_step0_init(d, cfg, &rng_state)) return false;
    trace_step("step0_init", d, rng_state);
    PROC_GEN_LOG(PROC_GEN_LOG_GENERATION, " step1_placeRooms");
    if (!dungeon_step1_place_rooms(d, cfg, &rng_state)) return false;
    trace_step("step1_rooms", d, rng_state);
    PROC_GEN_LOG(PROC_GEN_LOG_GENERATION, " step2_triangulate");
    if (!dungeon_step2_triangulate(d)) return false;
    trace_step("step2_tri", d, rng_state);
    PROC_GEN_LOG(PROC_GEN_LOG_GENERATION, " step3_mst");
    if (!dungeon_step3_mst(d)) return false;
    trace_step("step3_mst", d, rng_state);
    PROC_GEN_LOG(PROC_GEN_LOG_GENERATION, " step4_extraEdges");
    if (!dungeon_step4_extra_edges(d, cfg, &rng_state)) return false;
    trace_step("step4_edges", d, rng_state);
    PROC_GEN_LOG(PROC_GEN_LOG_GENERATION, " step5_pathfind");
    if (!dungeon_step5_pathfind(d, cfg)) return false;
    trace_step("step5_path", d, rng_state);
    // Precompute the bad-corner flag so post-generation and post-structural validation both see the
    // same set of corner-exit rooms.
    dungeon_compute_bad_corner_rooms(d);
    return true;
}
