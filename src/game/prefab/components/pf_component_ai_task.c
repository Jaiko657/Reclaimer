#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"
#include "engine/core/logger/logger.h"
#include "engine/services/name_entity_map/name_entity_map.h"
#include "engine/prefab/loading/pf_post_spawn_jobs.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    ecs_entity_t drone;
    char base_name[64];
} ai_drone_link_job_ctx_t;

static pf_post_spawn_job_result_t ai_drone_link_base_job(void* raw_ctx)
{
    ai_drone_link_job_ctx_t* ctx = (ai_drone_link_job_ctx_t*)raw_ctx;
    if (!ctx) return PF_POST_SPAWN_JOB_FAILED;
    if (!ecs_alive_handle(ctx->drone)) return PF_POST_SPAWN_JOB_DONE;

    ecs_entity_t base = ecs_null();
    if (!name_entity_map_get(ctx->base_name, &base)) {
        return PF_POST_SPAWN_JOB_NOT_READY;
    }

    int didx = ent_index_checked(ctx->drone);
    int bidx = ent_index_checked(base);
    if (didx < 0 || bidx < 0 || !ecs_alive_idx(didx) || !ecs_alive_idx(bidx)) {
        return PF_POST_SPAWN_JOB_NOT_READY;
    }
    const ComponentMask req = CMP_MASK(CMP_AI_BASE) | CMP_MASK(CMP_POS) | CMP_MASK(CMP_PERCEPTION_INBOX);
    if ((ecs_mask[bidx] & req) != req) return PF_POST_SPAWN_JOB_FAILED;

    cmp_ai_task[didx].patrol.base = base;
    return PF_POST_SPAWN_JOB_DONE;
}

bool pf_component_ai_task_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_ai_task_t* out_cfg)
{
    if (!out_cfg) return false;
    *out_cfg = (pf_component_ai_task_t){
        .base_name = pf_combined_value(comp, ovr, "base_name"),
    };
    return true;
}

static void pf_component_ai_task_apply(ecs_entity_t e, const void* component)
{
    const pf_component_ai_task_t* cfg = (const pf_component_ai_task_t*)component;
    cmp_add_ai_task(e);

    int idx = ent_index_checked(e);
    if (idx < 0) return;
    if ((ecs_mask[idx] & CMP_MASK(CMP_AI_ROLE)) == 0) return;

    if (cmp_ai_role[idx].role == AI_ROLE_DRONE) {
        const char* base_name = (cfg && cfg->base_name) ? cfg->base_name : NULL;
        if (!base_name || base_name[0] == '\0') {
            LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
                 "AI_TASK: drone entity missing required 'base_name' property");
            ecs_destroy(e);
            return;
        }
        ai_drone_link_job_ctx_t ctx = {
            .drone = e,
            .base_name = {0}
        };
        strncpy(ctx.base_name, base_name, sizeof(ctx.base_name) - 1);
        if (!pf_post_spawn_jobs_enqueue_ex("ai_drone_link_base",
                                           ai_drone_link_base_job,
                                           &ctx,
                                           sizeof(ctx),
                                           PF_POST_SPAWN_JOB_OPTS_EAGER_EXEC)) {
            LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
                 "AI_TASK: failed to queue drone link job for base '%s'",
                 base_name);
            ecs_destroy(e);
            return;
        }
    }
}

const pf_component_ops_t* pf_component_ai_task_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_ai_task_t),
        .build = (pf_build_fn)pf_component_ai_task_build,
        .apply = pf_component_ai_task_apply,
    };
    ops.id = CMP_AI_TASK;
    return &ops;
}
