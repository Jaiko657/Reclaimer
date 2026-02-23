#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"

bool pf_component_perception_inbox_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, void* out)
{
    (void)comp;
    (void)ovr;
    (void)out;
    return true;  /* No config needed */
}

static void pf_component_perception_inbox_apply(ecs_entity_t e, const void* component)
{
    (void)component;
    cmp_add_perception_inbox(e);
}

const pf_component_ops_t* pf_component_perception_inbox_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = 0,
        .build = pf_component_perception_inbox_build,
        .apply = pf_component_perception_inbox_apply,
    };
    ops.id = CMP_PERCEPTION_INBOX;
    return &ops;
}
