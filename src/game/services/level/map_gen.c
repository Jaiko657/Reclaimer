#include "game/services/level/map_gen.h"

#include "engine/core/logger/logger.h"

#include "game/services/procedural_generation/config_factory.h"
#include "game/services/procedural_generation/lib/rng.h"
#include "game/services/procedural_generation/pipeline.h"

#include <stdlib.h>
#include <string.h>

char* map_gen_generate(const map_gen_params_t* params)
{
    if (!params) {
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR, "map_gen: null params");
        return NULL;
    }

    DungeonConfig cfg = config_factory_config_for_level(params->level_num);
    cfg.seed = hash_string_to_seed(params->seed);

    PipelineResult result;
    memset(&result, 0, sizeof(result));

    GenerateStatus status = pipeline_generate_tmx(&cfg, params->seed, &result);
    if (status != GENERATE_STATUS_SUCCESS || !result.tmx) {
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR,
             "map_gen: pipeline_generate_tmx failed (level=%d seed=%s): %s",
             params->level_num, params->seed,
             generate_status_string(status));
        pipeline_result_free(&result);
        return NULL;
    }

    /* Hand TMX ownership to caller; pipeline_result_free() frees the rest. */
    char *tmx = result.tmx;
    result.tmx = NULL;
    result.tmx_len = 0;
    pipeline_result_free(&result);
    return tmx;
}
