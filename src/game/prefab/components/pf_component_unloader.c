#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"
#include "engine/services/name_entity_map/name_entity_map.h"
#include "engine/prefab/loading/pf_post_spawn_jobs.h"
#include "engine/core/logger/logger.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    ecs_entity_t unloader;
    char unpacker_name[64];
} unloader_link_job_ctx_t;

static pf_post_spawn_job_result_t unloader_link_job(void* raw_ctx,
                                                     char* out_reason,
                                                     size_t out_reason_size)
{
    unloader_link_job_ctx_t* ctx = (unloader_link_job_ctx_t*)raw_ctx;
    if (!ctx) {
        snprintf(out_reason, out_reason_size, "missing job context");
        return PF_POST_SPAWN_JOB_FAILED;
    }
    if (!ecs_alive_handle(ctx->unloader)) return PF_POST_SPAWN_JOB_DONE;

    ecs_entity_t unpacker = ecs_null();
    if (!name_entity_map_get(ctx->unpacker_name, &unpacker)) {
        snprintf(out_reason, out_reason_size,
                 "unpacker_name '%s' could not be resolved", ctx->unpacker_name);
        return PF_POST_SPAWN_JOB_NOT_READY;
    }
    int uidx = ent_index_checked(ctx->unloader);
    int pidx = ent_index_checked(unpacker);
    if (uidx < 0 || pidx < 0 || !ecs_alive_idx(uidx) || !ecs_alive_idx(pidx)) {
        snprintf(out_reason, out_reason_size,
                 "unloader/unpacker entities not ready for '%s'", ctx->unpacker_name);
        return PF_POST_SPAWN_JOB_NOT_READY;
    }
    if ((ecs_mask[pidx] & CMP_MASK(CMP_UNPACKER)) == 0) {
        snprintf(out_reason, out_reason_size,
                 "target '%s' missing CMP_UNPACKER", ctx->unpacker_name);
        return PF_POST_SPAWN_JOB_FAILED;
    }

    cmp_unloader[uidx].unpacker_handle = unpacker;
    return PF_POST_SPAWN_JOB_DONE;
}

bool pf_component_unloader_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_unloader_t* out_unloader)
{
    if (!out_unloader) return false;
    const char* name = pf_combined_value(comp, ovr, "unpacker_name");
    *out_unloader = (pf_component_unloader_t){
        .unpacker_name = name
    };
    return true;
}

static void pf_component_unloader_apply(ecs_entity_t e, const void* component)
{
    const pf_component_unloader_t* cfg = (const pf_component_unloader_t*)component;
    cmp_add_unloader(e, ecs_null());

    if (cfg && cfg->unpacker_name && cfg->unpacker_name[0] != '\0') {
        unloader_link_job_ctx_t ctx = {
            .unloader = e,
            .unpacker_name = {0}
        };
        strncpy(ctx.unpacker_name, cfg->unpacker_name, sizeof(ctx.unpacker_name) - 1);
        if (!pf_post_spawn_jobs_enqueue_ex("unloader_link_unpacker",
                                           unloader_link_job,
                                           &ctx,
                                           sizeof(ctx),
                                           PF_POST_SPAWN_JOB_OPTS_EAGER_EXEC)) {
            LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
                 "unloader: failed to queue post-spawn link job for unpacker '%s'",
                 cfg->unpacker_name);
            ecs_destroy(e);
        }
    }
}

// Returns a pointer to the static ops struct for this component type.
const pf_component_ops_t* pf_component_unloader_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_unloader_t),
        .build = (pf_build_fn)pf_component_unloader_build,
        .apply = pf_component_unloader_apply,
    };
    // above is used to be static const with enum id,
    // but we need to set the id at runtime,
    // so set it here but keep rest of the struct compile-time constant.
    ops.id = CMP_UNLOADER;
    return &ops;
}
