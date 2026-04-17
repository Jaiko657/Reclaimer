#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"
#include "game/ecs/helpers/ecs_resource_helpers.h"

#include <stdlib.h>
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

    v.cost_type = RESOURCE_TYPE_FERUS;
    v.cost_count = 0;
    const char* cost_resource = pf_combined_value(comp, ovr, "cost_resource");
    if (cost_resource && cost_resource[0]) {
        resource_type_from_string(cost_resource, &v.cost_type);
    }
    const char* cost_count = pf_combined_value(comp, ovr, "cost_count");
    if (cost_count && cost_count[0]) {
        int n = atoi(cost_count);
        v.cost_count = n < 0 ? 0 : n;
    }

    *out = v;
    return true;
}

static void pf_component_repairable_objective_apply(ecs_entity_t e, const void* component)
{
    const pf_component_repairable_objective_t* v = (const pf_component_repairable_objective_t*)component;
    cmp_add_repairable_objective(e, v->objective_name, v->cost_type, v->cost_count);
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
