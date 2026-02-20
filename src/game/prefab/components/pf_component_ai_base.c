#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"
#include "engine/core/logger/logger.h"
#include <stdio.h>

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
    snprintf(cmp_ai_base[idx].mech_name, sizeof(cmp_ai_base[idx].mech_name), "%s", mech_name);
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
