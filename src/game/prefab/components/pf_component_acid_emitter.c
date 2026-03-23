#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"

bool pf_component_acid_emitter_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_acid_emitter_t* out)
{
    if (!out) return false;
    int room_id = -1;
    pf_parse_int(pf_combined_value(comp, ovr, "room_id"), &room_id);
    *out = (pf_component_acid_emitter_t){ .room_id = room_id };
    return true;
}

static void pf_component_acid_emitter_apply(ecs_entity_t e, const void* component)
{
    const pf_component_acid_emitter_t* cfg = (const pf_component_acid_emitter_t*)component;
    cmp_add_acid_emitter(e, cfg->room_id);
}

const pf_component_ops_t* pf_component_acid_emitter_ops(void)
{
    static pf_component_ops_t ops = {
        .id             = 0,
        .component_size = sizeof(pf_component_acid_emitter_t),
        .build          = (pf_build_fn)pf_component_acid_emitter_build,
        .apply          = pf_component_acid_emitter_apply,
    };
    ops.id = CMP_ACID_EMITTER;
    return &ops;
}
