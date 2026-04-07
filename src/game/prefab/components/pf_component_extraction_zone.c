#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"

bool pf_component_extraction_zone_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, void* out)
{
    (void)comp;
    (void)ovr;
    (void)out;
    return true;
}

static void pf_component_extraction_zone_apply(ecs_entity_t e, const void* component)
{
    (void)component;
    cmp_add_extraction_zone(e);
}

const pf_component_ops_t* pf_component_extraction_zone_ops(void)
{
    static pf_component_ops_t ops = {
        .id             = 0,
        .component_size = 0,
        .build          = pf_component_extraction_zone_build,
        .apply          = pf_component_extraction_zone_apply,
    };
    ops.id = CMP_EXTRACTION_ZONE;
    return &ops;
}
