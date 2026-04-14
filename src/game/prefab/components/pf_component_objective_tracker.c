#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"

bool pf_component_objective_tracker_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_objective_tracker_t* out)
{
    (void)comp; (void)ovr;
    if (!out) return false;
    *out = (pf_component_objective_tracker_t){ .unused = 0 };
    return true;
}

static void pf_component_objective_tracker_apply(ecs_entity_t e, const void* component)
{
    (void)component;
    cmp_add_objective_tracker(e);
}

const pf_component_ops_t* pf_component_objective_tracker_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_objective_tracker_t),
        .build = (pf_build_fn)pf_component_objective_tracker_build,
        .apply = pf_component_objective_tracker_apply,
    };
    ops.id = CMP_OBJECTIVE_TRACKER;
    return &ops;
}
