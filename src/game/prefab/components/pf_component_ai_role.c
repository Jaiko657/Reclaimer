#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"
#include "engine/core/logger/logger.h"

#include <string.h>

static bool parse_ai_role(const char* role_str, ai_role_t* out_role)
{
    if (!role_str || !role_str[0] || !out_role) return false;
    if (strcmp(role_str, "thief") == 0) {
        *out_role = AI_ROLE_THIEF;
        return true;
    }
    if (strcmp(role_str, "drone") == 0) {
        *out_role = AI_ROLE_DRONE;
        return true;
    }
    if (strcmp(role_str, "mech") == 0) {
        *out_role = AI_ROLE_MECH;
        return true;
    }
    return false;
}

typedef struct {
    ai_role_t role;
} pf_component_ai_role_cfg_t;

bool pf_component_ai_role_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, void* out_role_ptr)
{
    if (!out_role_ptr) return false;

    pf_component_ai_role_cfg_t* out_role = (pf_component_ai_role_cfg_t*)out_role_ptr;
    const char* role_str = pf_combined_value(comp, ovr, "role");
    if (!parse_ai_role(role_str, &out_role->role)) {
        LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
             "AI_ROLE: missing or invalid role '%s' (valid: thief, drone, mech)",
             role_str ? role_str : "");
        return false;
    }

    if (out_role->role == AI_ROLE_DRONE) {
        const char* base_name = pf_combined_value(comp, ovr, "base_name");
        if (!base_name || base_name[0] == '\0') {
            LOGC(LOGCAT_PREFAB, LOG_LVL_ERROR,
                 "AI_ROLE: drone missing required property 'base_name'");
            return false;
        }
    }
    return true;
}

static void pf_component_ai_role_apply(ecs_entity_t e, const void* component)
{
    const pf_component_ai_role_cfg_t* role = (const pf_component_ai_role_cfg_t*)component;
    cmp_add_ai_role(e, role->role);

    const int idx = ent_index_checked(e);
    if (idx < 0) return;

    /* AI role is now the canonical root for runtime AI support components. */
    cmp_add_perception_inbox(e);
    cmp_add_ai_facts(e);
    cmp_add_empable(e);
}

const pf_component_ops_t* pf_component_ai_role_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_ai_role_cfg_t),
        .build = (pf_build_fn)pf_component_ai_role_build,
        .apply = pf_component_ai_role_apply,
    };
    ops.id = CMP_AI_ROLE;
    return &ops;
}
