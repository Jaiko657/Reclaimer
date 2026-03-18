#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"
#include "engine/core/logger/logger.h"
#include "engine/services/name_entity_map/name_entity_map.h"
#include "engine/prefab/loading/pf_post_spawn_jobs.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    ecs_entity_t base;
    char mech_name[64];
} ai_base_link_job_ctx_t;

static bool ai_base_mech_name_is_none(const char* mech_name)
{
    if (!mech_name) return false;
    return strcmp(mech_name, "none") == 0;
}

static pf_post_spawn_job_result_t ai_base_link_mech_job(void* raw_ctx)
{
    ai_base_link_job_ctx_t* ctx = (ai_base_link_job_ctx_t*)raw_ctx;
    if (!ctx) return PF_POST_SPAWN_JOB_FAILED;
    if (!ecs_alive_handle(ctx->base)) return PF_POST_SPAWN_JOB_DONE;

    ecs_entity_t mech = ecs_null();
    if (!name_entity_map_get(ctx->mech_name, &mech)) {
        return PF_POST_SPAWN_JOB_NOT_READY;
    }

    int bidx = ent_index_checked(ctx->base);
    int midx = ent_index_checked(mech);
    if (bidx < 0 || midx < 0 || !ecs_alive_idx(bidx) || !ecs_alive_idx(midx)) {
        return PF_POST_SPAWN_JOB_NOT_READY;
    }

    const ComponentMask req = CMP_MASK(CMP_AI_ROLE) | CMP_MASK(CMP_PERCEPTION_INBOX) | CMP_MASK(CMP_POS);
    if ((ecs_mask[midx] & req) != req) return PF_POST_SPAWN_JOB_FAILED;
    if (cmp_ai_role[midx].role != AI_ROLE_MECH) return PF_POST_SPAWN_JOB_FAILED;

    cmp_ai_base[bidx].mech_handle = mech;
    return PF_POST_SPAWN_JOB_DONE;
}

bool pf_component_ai_base_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_ai_base_t* out_cfg)
{
    if (!out_cfg) return false;
    *out_cfg = (pf_component_ai_base_t){
        .mech_name = pf_combined_value(comp, ovr, "mech_name"),
    };
    if (!out_cfg->mech_name || out_cfg->mech_name[0] == '\0') {
        LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
             "AI_BASE: missing required property 'mech_name'");
        return false;
    }
    return true;
}

static void pf_component_ai_base_apply(ecs_entity_t e, const void* component)
{
    const pf_component_ai_base_t* cfg = (const pf_component_ai_base_t*)component;
    cmp_add_ai_base(e);

    int idx = ent_index_checked(e);
    if (idx < 0) return;

    const char* mech_name = (cfg && cfg->mech_name) ? cfg->mech_name : NULL;
    if (!mech_name || mech_name[0] == '\0') {
        LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
             "AI_BASE: base entity missing required 'mech_name' property");
        ecs_destroy(e);
        return;
    }
    if (ai_base_mech_name_is_none(mech_name)) {
        /* Explicitly allow maps with a base that has no mech handoff target. */
        cmp_ai_base[idx].mech_handle = ecs_null();
        return;
    }
    ai_base_link_job_ctx_t ctx = {
        .base = e,
        .mech_name = {0}
    };
    strncpy(ctx.mech_name, mech_name, sizeof(ctx.mech_name) - 1);
    if (!pf_post_spawn_jobs_enqueue_ex("ai_base_link_mech",
                                       ai_base_link_mech_job,
                                       &ctx,
                                       sizeof(ctx),
                                       PF_POST_SPAWN_JOB_OPTS_EAGER_EXEC)) {
        LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
             "AI_BASE: failed to queue base link job for mech '%s'",
             mech_name);
        ecs_destroy(e);
    }
}

const pf_component_ops_t* pf_component_ai_base_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_ai_base_t),
        .build = (pf_build_fn)pf_component_ai_base_build,
        .apply = pf_component_ai_base_apply,
    };
    ops.id = CMP_AI_BASE;
    return &ops;
}
