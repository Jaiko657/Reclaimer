#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"
#include "engine/core/logger/logger.h"
#include "engine/services/name_entity_map/name_entity_map.h"
#include "engine/prefab/loading/pf_post_spawn_jobs.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    ecs_entity_t node;
    char node_name[64];
    char report_forwarding_entity[64];
} security_node_link_job_ctx_t;

static bool security_node_target_name_is_none(const char* name)
{
    if (!name) return false;
    return strcmp(name, "none") == 0;
}

static pf_post_spawn_job_result_t security_node_link_security_system_job(void* raw_ctx,
                                                                         char* out_reason,
                                                                         size_t out_reason_size)
{
    security_node_link_job_ctx_t* ctx = (security_node_link_job_ctx_t*)raw_ctx;
    if (!ctx) {
        snprintf(out_reason, out_reason_size, "missing job context");
        return PF_POST_SPAWN_JOB_FAILED;
    }
    if (!ecs_alive_handle(ctx->node)) return PF_POST_SPAWN_JOB_DONE;

    ecs_entity_t ss = ecs_null();
    if (!name_entity_map_get(ctx->report_forwarding_entity, &ss)) {
        snprintf(out_reason, out_reason_size,
                 "report_forwarding_entity '%s' could not be resolved for entity '%s'",
                 ctx->report_forwarding_entity,
                 ctx->node_name[0] ? ctx->node_name : "(unnamed)");
        return PF_POST_SPAWN_JOB_NOT_READY;
    }

    int nidx = ent_index_checked(ctx->node);
    int ssidx = ent_index_checked(ss);
    if (nidx < 0 || ssidx < 0 || !ecs_alive_idx(nidx) || !ecs_alive_idx(ssidx)) {
        snprintf(out_reason, out_reason_size,
                 "entity/index not ready while linking '%s' for '%s'",
                 ctx->report_forwarding_entity,
                 ctx->node_name[0] ? ctx->node_name : "(unnamed)");
        return PF_POST_SPAWN_JOB_NOT_READY;
    }

    const ComponentMask req = CMP_MASK(CMP_SECURITY_SYSTEM) | CMP_MASK(CMP_PERCEPTION_INBOX);
    if ((ecs_mask[ssidx] & req) != req) {
        snprintf(out_reason, out_reason_size,
                 "entity '%s' resolved for '%s' but lacks required components",
                 ctx->report_forwarding_entity,
                 ctx->node_name[0] ? ctx->node_name : "(unnamed)");
        return PF_POST_SPAWN_JOB_FAILED;
    }

    cmp_security_node[nidx].security_system_handle = ss;
    return PF_POST_SPAWN_JOB_DONE;
}

bool pf_component_security_node_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_security_node_t* out_cfg)
{
    if (!out_cfg) return false;
    *out_cfg = (pf_component_security_node_t){
        .report_forwarding_entity_name = pf_combined_value(comp, ovr, "report_forwarding_entity"),
    };
    if (!out_cfg->report_forwarding_entity_name || out_cfg->report_forwarding_entity_name[0] == '\0') {
        LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
             "SECURITY_NODE: missing required property 'report_forwarding_entity'");
        return false;
    }
    return true;
}

static void pf_component_security_node_apply(ecs_entity_t e, const void* component)
{
    const pf_component_security_node_t* cfg = (const pf_component_security_node_t*)component;
    cmp_add_security_node(e);

    int idx = ent_index_checked(e);
    if (idx < 0) return;
    if ((ecs_mask[idx] & CMP_MASK(CMP_SPR)) != 0) {
        cmp_security_node[idx].sprite_base_src = cmp_spr[idx].src;
        cmp_security_node[idx].sprite_base_src_cached = true;
        cmp_security_node[idx].sprite_disabled_visual = false;
    }

    const char* target_name = (cfg && cfg->report_forwarding_entity_name) ? cfg->report_forwarding_entity_name : NULL;
    if (!target_name || target_name[0] == '\0') {
        LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
             "SECURITY_NODE: entity missing required 'report_forwarding_entity' property");
        ecs_destroy(e);
        return;
    }
    if (security_node_target_name_is_none(target_name)) {
        cmp_security_node[idx].security_system_handle = ecs_null();
        return;
    }
    security_node_link_job_ctx_t ctx = {
        .node = e,
        .node_name = {0},
        .report_forwarding_entity = {0}
    };
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAME)) != 0 && cmp_name[idx].name[0] != '\0') {
        strncpy(ctx.node_name, cmp_name[idx].name, sizeof(ctx.node_name) - 1);
    }
    strncpy(ctx.report_forwarding_entity, target_name, sizeof(ctx.report_forwarding_entity) - 1);
    if (!pf_post_spawn_jobs_enqueue_ex("security_node_link_security_system",
                                       security_node_link_security_system_job,
                                       &ctx,
                                       sizeof(ctx),
                                       PF_POST_SPAWN_JOB_OPTS_EAGER_EXEC)) {
        LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
             "SECURITY_NODE: failed to queue security system link job for '%s'",
             target_name);
        ecs_destroy(e);
    }
}

const pf_component_ops_t* pf_component_security_node_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_security_node_t),
        .build = (pf_build_fn)pf_component_security_node_build,
        .apply = pf_component_security_node_apply,
    };
    ops.id = CMP_SECURITY_NODE;
    return &ops;
}
