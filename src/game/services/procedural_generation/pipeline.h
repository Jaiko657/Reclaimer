// DungeonConfig, runs all six phases (generation + seed-fix loop, areas,
// tiling, entity placement, TMX export) and returns the artefacts needed by
// callers (CLI, tests). Keeps main.c confined to CLI plumbing.
//
// Ownership: PipelineResult owns `dungeon`, `areas`, `placement`, `tmx`.
// Callers must call pipeline_result_free() to release them.

#ifndef C_VERSION_PIPELINE_H
#define C_VERSION_PIPELINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "areas.h"
#include "dungeon.h"
#include "entities.h"
#include "phases/08_decorations/decorations.h"

#ifdef __cplusplus
extern "C" {
#endif

// Full artefact bundle produced by pipeline_run(). When tmx==NULL, TMX
// generation was not requested or failed — enable proc_gen_log via the
// debug command (`set proc_gen_log all 1`) for diagnostics.
typedef struct {
    Dungeon dungeon;
    Areas areas;
    Placement placement;
    Decorations decorations;

    // Stats from the seed-fix loop — copied out of the generator's internal
    // slot at the moment the loop finished so subsequent runs don't clobber it.
    SeedFixStats stats;
    uint32_t effective_seed;

    // Optional: only populated when pipeline_generate_tmx() is used. Owned by
    // PipelineResult — freed in pipeline_result_free().
    char *tmx;
    size_t tmx_len;
    GenerateStatus status;
} PipelineResult;

// Run the generation + structural + areas + tiling + placement phases. On
// success, PipelineResult is fully populated (except tmx/tmx_len which stay
// zero). On failure, returns a non-success status and may leave debug artefacts
// in *out; free them with pipeline_result_free().
GenerateStatus pipeline_run(const DungeonConfig *cfg, PipelineResult *out);

// Run the full pipeline AND produce the TMX string. `seed_str` is embedded in
// the seed log comment verbatim.
GenerateStatus pipeline_generate_tmx(const DungeonConfig *cfg, const char *seed_str,
                                     PipelineResult *out);

// Release every heap allocation owned by the result. Safe to call on a
// zero-initialised struct.
void pipeline_result_free(PipelineResult *r);

#ifdef __cplusplus
}
#endif

#endif // C_VERSION_PIPELINE_H
