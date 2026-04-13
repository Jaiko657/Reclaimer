// Pipeline orchestrator — see pipeline.h. Sequences phases 01-06 the same way

#include "pipeline.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "areas.h"
#include "dungeon.h"
#include "entities.h"
#include "lib/rng.h"
#include "phases/06_export/extraction_portal.h"
#include "phases/07_struts/struts.h"
#include "phases/08_decorations/decorations.h"
#include "phases/09_items/items.h"
#include "proc_gen_debug.h"
#include "tiling.h"
#include "tmx_export.h"

static bool starts_with(const char *s, const char *prefix) {
    if (!s || !prefix) return false;
    size_t n = strlen(prefix);
    return strncmp(s, prefix, n) == 0;
}

static bool has_entity_named(const Placement *p, const char *name) {
    if (!p || !name) return false;
    for (int i = 0; i < p->entity_count; ++i) {
        if (strcmp(p->entities[i].name, name) == 0) return true;
    }
    return false;
}

static bool has_entity_name_prefix(const Placement *p, const char *prefix) {
    if (!p || !prefix) return false;
    for (int i = 0; i < p->entity_count; ++i) {
        if (starts_with(p->entities[i].name, prefix)) return true;
    }
    return false;
}

static bool has_drone_node_pair(const Placement *p) {
    if (!p) return false;
    const char *drone_prefix = "drone_room_";
    const char *node_prefix = "security_node_room_";
    size_t drone_prefix_len = strlen(drone_prefix);
    size_t node_prefix_len = strlen(node_prefix);
    for (int i = 0; i < p->entity_count; ++i) {
        const char *drone_name = p->entities[i].name;
        if (!starts_with(drone_name, drone_prefix)) continue;
        const char *room_id = drone_name + drone_prefix_len;
        for (int j = 0; j < p->entity_count; ++j) {
            const char *node_name = p->entities[j].name;
            if (!starts_with(node_name, node_prefix)) continue;
            if (strcmp(room_id, node_name + node_prefix_len) == 0) return true;
        }
    }
    return false;
}

static bool has_required_post_placement_entities(const Placement *p) {
    return has_entity_named(p, "player") &&
           has_entity_named(p, "tardas") &&
           has_entity_named(p, "extraction_zone") &&
           has_entity_named(p, "extraction_door") &&
           has_entity_name_prefix(p, "mech_room_") &&
           has_entity_name_prefix(p, "security_system_room_") &&
           has_drone_node_pair(p);
}

void pipeline_result_free(PipelineResult *r) {
    if (!r) return;
    dungeon_free(&r->dungeon);
    placement_free(&r->placement);
    decorations_free(&r->decorations);
    free(r->areas.rooms);
    free(r->areas.doors);
    free(r->areas.room_meta);
    free(r->tmx);
    memset(r, 0, sizeof(*r));
}

static GenerateStatus pipeline_run_once(const DungeonConfig *cfg, PipelineResult *out) {
    if (!cfg || !out) return GENERATE_STATUS_INTERNAL_ERROR;
    memset(out, 0, sizeof(*out));

    PROC_GEN_LOG(PROC_GEN_LOG_PIPELINE, "starting regenerate");
    GenerateStatus status = dungeon_regenerate(&out->dungeon, cfg, &out->effective_seed);
    if (status != GENERATE_STATUS_SUCCESS) {
        dungeon_get_last_seed_fix_stats(&out->stats);
        out->status = status;
        PROC_GEN_LOG(PROC_GEN_LOG_PIPELINE, "%s", generate_status_string(status));
        return status;
    }
    dungeon_get_last_seed_fix_stats(&out->stats);
    PROC_GEN_LOG(PROC_GEN_LOG_PIPELINE, "regenerate done, seed=%u", out->effective_seed);

    // Phase 03 — areas must run before tiling so floor decorations (acid
    // rooms / reward dead-end) can key off the computed room/door layout.
    PROC_GEN_LOG(PROC_GEN_LOG_AREAS, "computing areas");
    out->areas = compute_areas_for_dungeon(&out->dungeon);
    compute_room_metadata(&out->areas);
    PROC_GEN_LOG(PROC_GEN_LOG_AREAS, "areas done, rooms=%d doors=%d",
                 out->areas.room_count, out->areas.door_count);

    // Phase 04 — tiled layer build (background + walls + decorations).
    PROC_GEN_LOG(PROC_GEN_LOG_TILED, "building tiled layers");
    build_tiled_layers(&out->dungeon,
                       cfg->show_room_vertical_walls,
                       cfg->show_room_side_walls,
                       cfg->place_doors,
                       cfg->fix_corners,
                       cfg->add_acid_danger_rooms,
                       cfg->add_reward_deadend,
                       &out->areas);
    PROC_GEN_LOG(PROC_GEN_LOG_TILED, "tiled layers done");

    // enabled=true, dronePairs=2, droneMinTileDistance=8, maxThieves=null.
    PlacementOpts popts = {
        .enabled = cfg->place_game_entities,
        .seed = out->effective_seed,
        .max_thieves = cfg->max_thieves,
        .drone_pairs = cfg->max_drones,
        .drone_min_tile_distance = cfg->drone_min_tile_distance,
        .max_objectives = cfg->max_objectives,
    };
    PROC_GEN_LOG(PROC_GEN_LOG_ENTITIES, "placing entities");
    if (!place_entities(&out->dungeon, &out->areas, &popts, &out->placement)) {
        out->status = GENERATE_STATUS_INTERNAL_ERROR;
        return out->status;
    }
    if (cfg->add_extraction_portal) {
        ExtractionPortalResult portal_result;
        if (add_extraction_portal(&out->dungeon, &out->areas, &out->placement,
                                  &portal_result)) {
            PROC_GEN_LOG(PROC_GEN_LOG_EXPORT,
                         "extraction portal: col=%d row=%d expanded=%d",
                         portal_result.portal_col, portal_result.portal_row,
                         portal_result.expanded);
        } else {
            PROC_GEN_LOG(PROC_GEN_LOG_EXPORT, "extraction portal skipped");
        }
    }
    PROC_GEN_LOG(PROC_GEN_LOG_ENTITIES,
                 "placement: entities=%d mech=%d thieves=%d drones=%d objectives=%d",
                 out->placement.entity_count, out->placement.mech_placed,
                 out->placement.thief_count, out->placement.drone_pairs,
                 out->placement.objective_count);

    if (cfg->place_struts) {
        PROC_GEN_LOG(PROC_GEN_LOG_DECORATIONS, "placing struts");
        place_struts(&out->dungeon, &out->areas, &out->placement);
    }

    if (cfg->place_decorations) {
        PROC_GEN_LOG(PROC_GEN_LOG_DECORATIONS, "placing decorations");
        place_decorations(&out->dungeon, &out->areas, &out->placement,
                          out->effective_seed, &out->decorations);
        PROC_GEN_LOG(PROC_GEN_LOG_DECORATIONS,
                     "decorations: computers=%d teaching=%d boxes=%d bins=%d screens=%s",
                     out->decorations.computers.count, out->decorations.teaching.count,
                     out->decorations.boxes.count, out->decorations.bins.count,
                     out->decorations.screens ? "yes" : "no");
    }

    if (cfg->place_items) {
        PROC_GEN_LOG(PROC_GEN_LOG_DECORATIONS, "placing items");
        int items_added = place_items(&out->dungeon, &out->areas, &out->placement,
                                      &out->decorations, out->effective_seed);
        PROC_GEN_LOG(PROC_GEN_LOG_DECORATIONS, "items: %d", items_added);
    }

    out->status = GENERATE_STATUS_SUCCESS;
    return GENERATE_STATUS_SUCCESS;
}

GenerateStatus pipeline_run(const DungeonConfig *cfg, PipelineResult *out) {
    if (!cfg || !out) return GENERATE_STATUS_INTERNAL_ERROR;
    memset(out, 0, sizeof(*out));

    uint32_t numeric_seed = cfg->seed;
    int post_placement_failures = 0;
    int max_attempts = cfg->seed_fix_max_attempts > 0 ? cfg->seed_fix_max_attempts : 1;

    while (true) {
        DungeonConfig attempt_cfg = *cfg;
        attempt_cfg.seed = numeric_seed;

        PipelineResult attempt;
        GenerateStatus status = pipeline_run_once(&attempt_cfg, &attempt);
        if (status != GENERATE_STATUS_SUCCESS) {
            *out = attempt;
            out->status = status;
            return status;
        }
        attempt.stats.post_placement_failures = post_placement_failures;

        if (!cfg->seed_fix_post_placement ||
            has_required_post_placement_entities(&attempt.placement)) {
            attempt.status = GENERATE_STATUS_SUCCESS;
            *out = attempt;
            return GENERATE_STATUS_SUCCESS;
        }

        post_placement_failures++;
        attempt.stats.post_placement_failures = post_placement_failures;
        PROC_GEN_LOG(PROC_GEN_LOG_VALIDATION,
                     "post-placement validation failed, retrying with next seed");
        if (post_placement_failures >= max_attempts) {
            attempt.stats.status = GENERATE_STATUS_POST_PLACEMENT_MAX_ATTEMPTS;
            attempt.status = GENERATE_STATUS_POST_PLACEMENT_MAX_ATTEMPTS;
            *out = attempt;
            return GENERATE_STATUS_POST_PLACEMENT_MAX_ATTEMPTS;
        }

        numeric_seed = attempt.effective_seed + 1u;
        pipeline_result_free(&attempt);
    }
}

GenerateStatus pipeline_generate_tmx(const DungeonConfig *cfg, const char *seed_str,
                                     PipelineResult *out) {
    GenerateStatus status = pipeline_run(cfg, out);
    if (status != GENERATE_STATUS_SUCCESS) return status;

    // trailing newline, fields joined with '\n'.
    const char *seed_input = seed_str && *seed_str ? seed_str : "random";
    unsigned int initial_numeric = hash_string_to_seed(seed_input);

    char logbuf[256];
    int n = snprintf(logbuf, sizeof(logbuf),
                     "input_seed_str=%s\n"
                     "initial_numeric_seed=%u\n"
                     "effective_seed=%u\n"
                     "post_generation_failures=%d\n"
                     "post_structural_failures=%d\n"
                     "post_placement_failures=%d",
                     seed_input,
                     initial_numeric,
                     out->effective_seed,
                     out->stats.post_generation_failures,
                     out->stats.post_structural_failures,
                     out->stats.post_placement_failures);
    if (n < 0) {
        PROC_GEN_LOG(PROC_GEN_LOG_EXPORT, "seed log format failed");
        out->status = GENERATE_STATUS_INTERNAL_ERROR;
        return out->status;
    }

    PROC_GEN_LOG(PROC_GEN_LOG_EXPORT, "building TMX");
    char *tmx = dungeon_to_tmx(&out->dungeon, &out->areas, logbuf, cfg,
                               &out->placement, &out->decorations);
    if (!tmx) {
        PROC_GEN_LOG(PROC_GEN_LOG_EXPORT, "Failed to build TMX.");
        out->status = GENERATE_STATUS_TMX_EXPORT_FAILED;
        return out->status;
    }
    out->tmx = tmx;
    out->tmx_len = strlen(tmx);
    out->status = GENERATE_STATUS_SUCCESS;
    return GENERATE_STATUS_SUCCESS;
}
