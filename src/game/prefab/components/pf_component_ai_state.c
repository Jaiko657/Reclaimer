#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"

bool pf_component_ai_state_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, void* out)
{
    (void)comp;
    (void)ovr;
    (void)out;
    return true;  /* No config needed, defaults applied in cmp_add_ai_state */
}

static void pf_component_ai_state_apply(ecs_entity_t e, const void* component)
{
    (void)component;
    /* Add with default timeouts */
    cmp_add_ai_state(e, 0.1f, 0.35f, 8.0f, 10.0f);
}

const pf_component_ops_t* pf_component_ai_state_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = 0,
        .build = pf_component_ai_state_build,
        .apply = pf_component_ai_state_apply,
    };
    ops.id = CMP_AI_STATE;
    return &ops;
}
