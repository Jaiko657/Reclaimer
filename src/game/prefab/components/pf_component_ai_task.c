#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"
#include "engine/core/logger/logger.h"
#include <stdio.h>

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
        snprintf(cmp_ai_task[idx].drone.base_name, sizeof(cmp_ai_task[idx].drone.base_name), "%s", base_name);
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
