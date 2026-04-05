#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"
#include "game/ecs/helpers/ecs_item_helpers.h"

bool pf_component_item_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_item_t* out_item)
{
    if (!out_item) return false;
    item_type_t type = ITEM_TYPE_PIPE_SEGMENT;
    const char* value = pf_combined_value(comp, ovr, "item_type");
    if (!value) value = pf_combined_value(comp, ovr, "type");
    if (value) item_type_from_string(value, &type);
    *out_item = (pf_component_item_t){ .type = type };
    return true;
}

static void pf_component_item_apply(ecs_entity_t e, const void* component)
{
    const pf_component_item_t* item = (const pf_component_item_t*)component;
    cmp_add_item(e, item->type);
}

const pf_component_ops_t* pf_component_item_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_item_t),
        .build = (pf_build_fn)pf_component_item_build,
        .apply = pf_component_item_apply,
    };
    ops.id = CMP_ITEM;
    return &ops;
}
