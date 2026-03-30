#include "game/prefab/pf_components_game.h"

#include "engine/core/logger/logger.h"
#include "engine/prefab/loading/pf_post_spawn_jobs.h"
#include "engine/services/name_entity_map/name_entity_map.h"
#include "game/ecs/ecs_game.h"

#include <stdio.h>
#include <string.h>

#define MOVEMENT_ALARM_DEFAULT_WARMUP_SEC 0.45f
#define MOVEMENT_ALARM_DEFAULT_ACTIVE_SEC 0.35f
#define MOVEMENT_ALARM_DEFAULT_COOLDOWN_SEC 0.45f
#define MOVEMENT_ALARM_DEFAULT_VEL_THRESHOLD 8.0f

bool pf_component_movement_alarm_build(const prefab_component_t* comp,
                                       const pf_override_ctx_t* ovr,
                                       pf_component_movement_alarm_t* out)
{
    if (!out) return false;

    const char* base_name = pf_combined_value(comp, ovr, "base_name");
    if (!base_name || base_name[0] == '\0') {
        LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
             "MOVEMENT_ALARM: missing required property 'base_name'");
        return false;
    }

    *out = (pf_component_movement_alarm_t){
        .base_name = base_name,
        .warmup_sec = MOVEMENT_ALARM_DEFAULT_WARMUP_SEC,
        .active_sec = MOVEMENT_ALARM_DEFAULT_ACTIVE_SEC,
        .cooldown_sec = MOVEMENT_ALARM_DEFAULT_COOLDOWN_SEC,
        .velocity_threshold = MOVEMENT_ALARM_DEFAULT_VEL_THRESHOLD,
    };

    (void)pf_parse_float(pf_combined_value(comp, ovr, "warmup_sec"), &out->warmup_sec);
    (void)pf_parse_float(pf_combined_value(comp, ovr, "active_sec"), &out->active_sec);
    (void)pf_parse_float(pf_combined_value(comp, ovr, "cooldown_sec"), &out->cooldown_sec);
    (void)pf_parse_float(pf_combined_value(comp, ovr, "velocity_threshold"), &out->velocity_threshold);
    return true;
}

typedef struct {
    ecs_entity_t alarm;
    char base_name[64];
} movement_alarm_link_base_ctx_t;

static pf_post_spawn_job_result_t movement_alarm_link_base_job(void* raw_ctx,
                                                                char* out_reason,
                                                                size_t out_reason_size)
{
    movement_alarm_link_base_ctx_t* ctx = (movement_alarm_link_base_ctx_t*)raw_ctx;
    if (!ctx) {
        snprintf(out_reason, out_reason_size, "missing job context");
        return PF_POST_SPAWN_JOB_FAILED;
    }
    if (!ecs_alive_handle(ctx->alarm)) return PF_POST_SPAWN_JOB_DONE;

    ecs_entity_t base = ecs_null();
    if (!name_entity_map_get(ctx->base_name, &base)) {
        snprintf(out_reason, out_reason_size,
                 "base_name '%s' could not be resolved", ctx->base_name);
        return PF_POST_SPAWN_JOB_NOT_READY;
    }

    int alarm_idx = ent_index_checked(ctx->alarm);
    int base_idx = ent_index_checked(base);
    if (alarm_idx < 0 || base_idx < 0 ||
        !ecs_alive_idx(alarm_idx) || !ecs_alive_idx(base_idx)) {
        snprintf(out_reason, out_reason_size,
                 "alarm/base entities not ready for base_name '%s'", ctx->base_name);
        return PF_POST_SPAWN_JOB_NOT_READY;
    }

    const ComponentMask req = CMP_MASK(CMP_SECURITY_NODE) | CMP_MASK(CMP_POS)
                            | CMP_MASK(CMP_PERCEPTION_INBOX);
    if ((ecs_mask[base_idx] & req) != req) {
        snprintf(out_reason, out_reason_size,
                 "base '%s' missing required components", ctx->base_name);
        return PF_POST_SPAWN_JOB_FAILED;
    }
    if ((ecs_mask[alarm_idx] & CMP_MASK(CMP_MOVEMENT_ALARM)) == 0) {
        snprintf(out_reason, out_reason_size, "alarm missing CMP_MOVEMENT_ALARM");
        return PF_POST_SPAWN_JOB_FAILED;
    }

    cmp_movement_alarm[alarm_idx].base = base;
    return PF_POST_SPAWN_JOB_DONE;
}

static void pf_component_movement_alarm_apply(ecs_entity_t e, const void* component)
{
    const pf_component_movement_alarm_t* cfg = (const pf_component_movement_alarm_t*)component;
    cmp_add_movement_alarm(e, cfg->warmup_sec, cfg->active_sec, cfg->cooldown_sec,
                           cfg->velocity_threshold);

    movement_alarm_link_base_ctx_t ctx = { .alarm = e, .base_name = {0} };
    strncpy(ctx.base_name, cfg->base_name, sizeof(ctx.base_name) - 1);
    if (!pf_post_spawn_jobs_enqueue_ex("movement_alarm_link_base",
                                       movement_alarm_link_base_job,
                                       &ctx,
                                       sizeof(ctx),
                                       PF_POST_SPAWN_JOB_OPTS_EAGER_EXEC)) {
        LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
             "MOVEMENT_ALARM: failed to queue base-link job for '%s'",
             cfg->base_name);
        ecs_destroy(e);
    }
}

const pf_component_ops_t* pf_component_movement_alarm_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_movement_alarm_t),
        .build = (pf_build_fn)pf_component_movement_alarm_build,
        .apply = pf_component_movement_alarm_apply,
    };
    ops.id = CMP_MOVEMENT_ALARM;
    return &ops;
}
