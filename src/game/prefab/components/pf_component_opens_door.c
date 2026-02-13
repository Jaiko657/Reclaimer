#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"

static bool pf_component_opens_door_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, void* out)
{
    (void)comp;
    (void)ovr;
    (void)out;
    return true;
}

static void pf_component_opens_door_apply(ecs_entity_t e, const void* component)
{
    (void)component;
    cmp_add_opens_door(e);
}

const pf_component_ops_t* pf_component_opens_door_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = 0,
        .build = pf_component_opens_door_build,
        .apply = pf_component_opens_door_apply,
    };
    ops.id = CMP_OPENS_DOOR;
    return &ops;
}
