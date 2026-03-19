#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"

bool pf_component_ai_task_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_ai_task_t* out_cfg)
{
    (void)comp;
    (void)ovr;
    if (!out_cfg) return false;
    *out_cfg = (pf_component_ai_task_t){0};
    return true;
}

static void pf_component_ai_task_apply(ecs_entity_t e, const void* component)
{
    (void)component;
    cmp_add_ai_task(e);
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
