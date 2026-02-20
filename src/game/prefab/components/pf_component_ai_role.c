#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"
#include "engine/core/logger/logger.h"

#include <string.h>

static ai_role_t parse_ai_role(const char* role_str)
{
    if (!role_str) return AI_ROLE_GUARD;
    if (strcmp(role_str, "guard") == 0) return AI_ROLE_GUARD;
    if (strcmp(role_str, "thief") == 0) return AI_ROLE_THIEF;
    if (strcmp(role_str, "drone") == 0) return AI_ROLE_DRONE;
    if (strcmp(role_str, "mech") == 0) return AI_ROLE_MECH;
    return AI_ROLE_GUARD;
}

bool pf_component_ai_role_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, void* out_role_ptr)
{
    if (!out_role_ptr) return false;

    ai_role_t* out_role = (ai_role_t*)out_role_ptr;
    const char* role_str = pf_combined_value(comp, ovr, "role");
    *out_role = parse_ai_role(role_str);

    if (*out_role == AI_ROLE_DRONE) {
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
    const ai_role_t* role = (const ai_role_t*)component;
    cmp_add_ai_role(e, *role);
}

const pf_component_ops_t* pf_component_ai_role_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(ai_role_t),
        .build = (pf_build_fn)pf_component_ai_role_build,
        .apply = pf_component_ai_role_apply,
    };
    ops.id = CMP_AI_ROLE;
    return &ops;
}
