#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"

bool pf_component_mech_action_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, void* out)
{
    (void)comp;
    (void)ovr;
    (void)out;
    /* Mech action component has no configurable attributes */
    return true;
}

static void pf_component_mech_action_apply(ecs_entity_t e, const void* component)
{
    (void)component;
    /* Just add the component with defaults */
    cmp_add_mech_action(e);
}

const pf_component_ops_t* pf_component_mech_action_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = 0,  /* No persistent data needed */
        .build = pf_component_mech_action_build,
        .apply = pf_component_mech_action_apply,
    };
    ops.id = CMP_MECH_ACTION;
    return &ops;
}
