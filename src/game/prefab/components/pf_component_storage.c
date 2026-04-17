#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"
#include "game/ecs/helpers/ecs_storage_helpers.h"
#include "game/ecs/helpers/ecs_item_helpers.h"

bool pf_component_storage_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_storage_t* out_storage)
{
    if (!out_storage) return false;
    *out_storage = (pf_component_storage_t){0};

    const char* value = pf_combined_value(comp, ovr, "capacity");
    if (pf_parse_int(value, &out_storage->capacity)) {
        out_storage->has_capacity = true;
    }
    if (pf_parse_int(pf_combined_value(comp, ovr, "initial_each"), &out_storage->initial_each)) {
        out_storage->has_initial_each = true;
    }

    const char* item_type_str = pf_combined_value(comp, ovr, "initial_item");
    if (item_type_str && item_type_str[0] &&
        item_type_from_string(item_type_str, &out_storage->initial_item_type)) {
        out_storage->initial_item_count = 1;
        (void)pf_parse_int(pf_combined_value(comp, ovr, "initial_item_count"),
                           &out_storage->initial_item_count);
        if (out_storage->initial_item_count > 0) {
            out_storage->has_initial_item = true;
        }
    }
    return true;
}

static void pf_component_storage_apply(ecs_entity_t e, const void* component)
{
    const pf_component_storage_t* storage = (const pf_component_storage_t*)component;
    cmp_add_storage(e, storage->has_capacity ? storage->capacity : 0);
    if (storage->has_initial_each && storage->initial_each > 0) {
        for (int t = 0; t < RESOURCE_TYPE_COUNT; ++t) {
            (void)ecs_storage_add_resource(e, (resource_type_t)t, storage->initial_each);
        }
    }
    if (storage->has_initial_item && storage->initial_item_count > 0) {
        (void)ecs_storage_add_item(e, storage->initial_item_type, storage->initial_item_count);
    }
}

const pf_component_ops_t* pf_component_storage_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_storage_t),
        .build = (pf_build_fn)pf_component_storage_build,
        .apply = pf_component_storage_apply,
    };
    ops.id = CMP_STORAGE;
    return &ops;
}
