#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"
#include "engine/core/logger/logger.h"
#include "engine/services/name_entity_map/name_entity_map.h"
#include "engine/prefab/loading/pf_post_spawn_jobs.h"
#include <stdio.h>
#include <string.h>

#define SS_CSV_BUF_LEN 256

typedef struct {
    ecs_entity_t security_system;
    char report_forwarding_entities[SS_CSV_BUF_LEN];
} ss_link_mechs_ctx_t;

static pf_post_spawn_job_result_t ss_link_mechs_job(void* raw_ctx,
                                                     char* out_reason,
                                                     size_t out_reason_size)
{
    ss_link_mechs_ctx_t* ctx = (ss_link_mechs_ctx_t*)raw_ctx;
    if (!ctx) {
        snprintf(out_reason, out_reason_size, "missing job context");
        return PF_POST_SPAWN_JOB_FAILED;
    }
    if (!ecs_alive_handle(ctx->security_system)) return PF_POST_SPAWN_JOB_DONE;

    int ssidx = ent_index_checked(ctx->security_system);
    if (ssidx < 0 || !ecs_alive_idx(ssidx)) return PF_POST_SPAWN_JOB_DONE;

    ecs_entity_t found[SECURITY_SYSTEM_MAX_MECHS];
    int found_count = 0;

    char buf[SS_CSV_BUF_LEN];
    strncpy(buf, ctx->report_forwarding_entities, SS_CSV_BUF_LEN - 1);
    buf[SS_CSV_BUF_LEN - 1] = '\0';

    char* token = strtok(buf, ",");
    while (token) {
        while (*token == ' ') ++token;
        char* end = token + strlen(token);
        while (end > token && *(end - 1) == ' ') --end;
        *end = '\0';

        if (token[0] != '\0') {
            if (found_count >= SECURITY_SYSTEM_MAX_MECHS) {
                LOGC(LOGCAT_PREFAB, LOG_LVL_WARN,
                     "SECURITY_SYSTEM: too many mechs (max %d), ignoring '%s'",
                     SECURITY_SYSTEM_MAX_MECHS, token);
            } else {
                ecs_entity_t mech = ecs_null();
                if (!name_entity_map_get(token, &mech)) {
                    snprintf(out_reason, out_reason_size,
                             "report_forwarding_entity '%s' could not be resolved", token);
                    return PF_POST_SPAWN_JOB_NOT_READY;
                }

                int midx = ent_index_checked(mech);
                if (midx < 0 || !ecs_alive_idx(midx)) {
                    snprintf(out_reason, out_reason_size,
                             "resolved mech '%s' is not ready", token);
                    return PF_POST_SPAWN_JOB_NOT_READY;
                }

                if ((ecs_mask[midx] & CMP_MASK(CMP_PERCEPTION_INBOX)) == 0) {
                    snprintf(out_reason, out_reason_size,
                             "mech '%s' missing CMP_PERCEPTION_INBOX", token);
                    return PF_POST_SPAWN_JOB_FAILED;
                }

                found[found_count++] = mech;
            }
        }
        token = strtok(NULL, ",");
    }

    for (int i = 0; i < found_count; ++i)
        cmp_security_system[ssidx].mech_handles[i] = found[i];
    cmp_security_system[ssidx].mech_count = found_count;
    return PF_POST_SPAWN_JOB_DONE;
}

bool pf_component_security_system_build(const prefab_component_t* comp,
                                        const pf_override_ctx_t* ovr,
                                        pf_component_security_system_t* out_cfg)
{
    if (!out_cfg) return false;
    const char* entities = pf_combined_value(comp, ovr, "report_forwarding_entity");
    if (!entities || entities[0] == '\0') {
        LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
             "SECURITY_SYSTEM: missing required property 'report_forwarding_entity'");
        return false;
    }
    *out_cfg = (pf_component_security_system_t){
        .report_forwarding_entities = entities,
    };
    return true;
}

static void pf_component_security_system_apply(ecs_entity_t e, const void* component)
{
    const pf_component_security_system_t* cfg = (const pf_component_security_system_t*)component;
    cmp_add_security_system(e);

    if (!cfg || !cfg->report_forwarding_entities || cfg->report_forwarding_entities[0] == '\0') {
        LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
             "SECURITY_SYSTEM: missing 'report_forwarding_entity' on entity");
        ecs_destroy(e);
        return;
    }

    ss_link_mechs_ctx_t ctx = { .security_system = e, .report_forwarding_entities = {0} };
    strncpy(ctx.report_forwarding_entities, cfg->report_forwarding_entities,
            SS_CSV_BUF_LEN - 1);

    if (!pf_post_spawn_jobs_enqueue_ex("ss_link_mechs",
                                       ss_link_mechs_job,
                                       &ctx,
                                       sizeof(ctx),
                                       PF_POST_SPAWN_JOB_OPTS_EAGER_EXEC)) {
        LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
             "SECURITY_SYSTEM: failed to queue mech-link job");
        ecs_destroy(e);
    }
}

const pf_component_ops_t* pf_component_security_system_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_security_system_t),
        .build = (pf_build_fn)pf_component_security_system_build,
        .apply = pf_component_security_system_apply,
    };
    ops.id = CMP_SECURITY_SYSTEM;
    return &ops;
}
