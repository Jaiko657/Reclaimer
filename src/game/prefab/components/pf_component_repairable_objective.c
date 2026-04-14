#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"

#include <string.h>

bool pf_component_repairable_objective_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_repairable_objective_t* out)
{
    if (!out) return false;
    pf_component_repairable_objective_t v = {0};
    const char* name = pf_combined_value(comp, ovr, "objective_name");
    if (name && name[0]) {
        strncpy(v.objective_name, name, sizeof(v.objective_name) - 1);
    } else {
        strncpy(v.objective_name, "objective", sizeof(v.objective_name) - 1);
    }
    *out = v;
    return true;
}

static void pf_component_repairable_objective_apply(ecs_entity_t e, const void* component)
{
    const pf_component_repairable_objective_t* v = (const pf_component_repairable_objective_t*)component;
    cmp_add_repairable_objective(e, v->objective_name);
}

const pf_component_ops_t* pf_component_repairable_objective_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_repairable_objective_t),
        .build = (pf_build_fn)pf_component_repairable_objective_build,
        .apply = pf_component_repairable_objective_apply,
    };
    ops.id = CMP_REPAIRABLE_OBJECTIVE;
    return &ops;
}
