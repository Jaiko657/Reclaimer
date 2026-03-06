#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"
#include "game/ecs/helpers/ecs_storage_helpers.h"

bool pf_component_storage_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_storage_t* out_storage)
{
    if (!out_storage) return false;
    *out_storage = (pf_component_storage_t){ .capacity = 0, .initial_plastic = 0, .initial_metal = 0 };
    const char* value = pf_combined_value(comp, ovr, "capacity");
    if (pf_parse_int(value, &out_storage->capacity)) {
        out_storage->has_capacity = true;
    }
    if (pf_parse_int(pf_combined_value(comp, ovr, "initial_plastic"), &out_storage->initial_plastic)) {
        out_storage->has_initial_plastic = true;
    }
    if (pf_parse_int(pf_combined_value(comp, ovr, "initial_metal"), &out_storage->initial_metal)) {
        out_storage->has_initial_metal = true;
    }
    return true;
}

static void pf_component_storage_apply(ecs_entity_t e, const void* component)
{
    const pf_component_storage_t* storage = (const pf_component_storage_t*)component;
    cmp_add_storage(e, storage->has_capacity ? storage->capacity : 0);
    if (storage->has_initial_plastic && storage->initial_plastic > 0) {
        (void)ecs_storage_add_resource(e, RESOURCE_TYPE_PLASTIC, storage->initial_plastic);
    }
    if (storage->has_initial_metal && storage->initial_metal > 0) {
        (void)ecs_storage_add_resource(e, RESOURCE_TYPE_METAL, storage->initial_metal);
    }
}

// Returns a pointer to the static ops struct for this component type.
const pf_component_ops_t* pf_component_storage_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_storage_t),
        .build = (pf_build_fn)pf_component_storage_build,
        .apply = pf_component_storage_apply,
    };
    // above is used to be static const with enum id,
    // but we need to set the id at runtime,
    // so set it here but keep rest of the struct compile-time constant.
    ops.id = CMP_STORAGE;
    return &ops;
}
