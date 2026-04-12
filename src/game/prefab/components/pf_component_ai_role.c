#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"
#include "engine/core/logger/logger.h"
#include "engine/services/name_entity_map/name_entity_map.h"
#include "engine/prefab/loading/pf_post_spawn_jobs.h"

#include <stdio.h>
#include <string.h>

static bool parse_role(const char* role_str, role_t* out_role)
{
    if (!role_str || !role_str[0] || !out_role) return false;
    if (strcmp(role_str, "player") == 0) {
        *out_role = ROLE_PLAYER;
        return true;
    }
    if (strcmp(role_str, "drone") == 0) {
        *out_role = ROLE_DRONE;
        return true;
    }
    if (strcmp(role_str, "thief") == 0) {
        *out_role = ROLE_THIEF;
        return true;
    }
    if (strcmp(role_str, "mech") == 0) {
        *out_role = ROLE_MECH;
        return true;
    }
    if (strcmp(role_str, "guard") == 0) {
        *out_role = ROLE_GUARD;
        return true;
    }
    return false;
}

typedef struct {
    role_t   role;
    const char* base_name; /* drones only; lifetime = prefab parse */
} pf_component_role_cfg_t;

bool pf_component_role_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, void* out_role_ptr)
{
    if (!out_role_ptr) return false;

    pf_component_role_cfg_t* out_role = (pf_component_role_cfg_t*)out_role_ptr;
    const char* role_str = pf_combined_value(comp, ovr, "role");
    if (!parse_role(role_str, &out_role->role)) {
        LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
             "ROLE: missing or invalid role '%s' (valid: player, drone, thief, mech, guard)",
             role_str ? role_str : "");
        return false;
    }

    out_role->base_name = NULL;
    if (out_role->role == ROLE_DRONE) {
        const char* base_name = pf_combined_value(comp, ovr, "base_name");
        if (!base_name || base_name[0] == '\0') {
            LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
                 "ROLE: drone missing required property 'base_name'");
            return false;
        }
        out_role->base_name = base_name;
    }
    return true;
}

typedef struct {
    ecs_entity_t drone;
    char         base_name[64];
} ai_drone_link_base_ctx_t;

static pf_post_spawn_job_result_t ai_drone_link_base_job(void* raw_ctx,
                                                          char* out_reason,
                                                          size_t out_reason_size)
{
    ai_drone_link_base_ctx_t* ctx = (ai_drone_link_base_ctx_t*)raw_ctx;
    if (!ctx) {
        snprintf(out_reason, out_reason_size, "missing job context");
        return PF_POST_SPAWN_JOB_FAILED;
    }
    if (!ecs_alive_handle(ctx->drone)) return PF_POST_SPAWN_JOB_DONE;

    ecs_entity_t base = ecs_null();
    if (!name_entity_map_get(ctx->base_name, &base)) {
        snprintf(out_reason, out_reason_size,
                 "base_name '%s' could not be resolved", ctx->base_name);
        return PF_POST_SPAWN_JOB_NOT_READY;
    }

    int didx = ent_index_checked(ctx->drone);
    int bidx = ent_index_checked(base);
    if (didx < 0 || bidx < 0 || !ecs_alive_idx(didx) || !ecs_alive_idx(bidx)) {
        snprintf(out_reason, out_reason_size,
                 "drone/base entities not ready for base_name '%s'", ctx->base_name);
        return PF_POST_SPAWN_JOB_NOT_READY;
    }

    const ComponentMask req = CMP_MASK(CMP_SECURITY_NODE) | CMP_MASK(CMP_POS)
                            | CMP_MASK(CMP_PERCEPTION_INBOX);
    if ((ecs_mask[bidx] & req) != req) {
        snprintf(out_reason, out_reason_size,
                 "base '%s' missing required components", ctx->base_name);
        return PF_POST_SPAWN_JOB_FAILED;
    }
    if ((ecs_mask[didx] & CMP_MASK(CMP_ROLE)) == 0) {
        snprintf(out_reason, out_reason_size, "drone missing CMP_ROLE");
        return PF_POST_SPAWN_JOB_FAILED;
    }

    /* The role's transient memory is the canonical owner of `base`; tasks
       read it, EMP recovery preserves it, and prefab linking stamps it here. */
    cmp_role[didx].transient.drone.base = base;
    return PF_POST_SPAWN_JOB_DONE;
}

static void pf_component_role_apply(ecs_entity_t e, const void* component)
{
    const pf_component_role_cfg_t* role = (const pf_component_role_cfg_t*)component;
    cmp_add_role(e, role->role);

    const int idx = ent_index_checked(e);
    if (idx < 0) return;

    if (role->role != ROLE_PLAYER) {
        cmp_add_perception_inbox(e);
        cmp_add_ai_facts(e);
        cmp_add_empable(e);
    }

    if (role->role == ROLE_DRONE) {
        /* base_name is validated in build(); still defend apply() against
           direct callers (tests). */
        const char* base_name = role->base_name;
        if (!base_name || base_name[0] == '\0') {
            LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
                 "ROLE: drone entity missing required 'base_name' property");
            ecs_destroy(e);
            return;
        }
        ai_drone_link_base_ctx_t ctx = { .drone = e, .base_name = {0} };
        strncpy(ctx.base_name, base_name, sizeof(ctx.base_name) - 1);
        if (!pf_post_spawn_jobs_enqueue_ex("ai_drone_link_base",
                                           ai_drone_link_base_job,
                                           &ctx,
                                           sizeof(ctx),
                                           PF_POST_SPAWN_JOB_OPTS_EAGER_EXEC)) {
            LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
                 "ROLE: failed to queue drone base-link job for '%s'",
                 base_name);
            ecs_destroy(e);
            return;
        }
    }
}

const pf_component_ops_t* pf_component_role_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_role_cfg_t),
        .build = (pf_build_fn)pf_component_role_build,
        .apply = pf_component_role_apply,
    };
    ops.id = CMP_ROLE;
    return &ops;
}
