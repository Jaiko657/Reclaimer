#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"
#include "engine/services/name_entity_map/name_entity_map.h"
#include "engine/core/logger/logger.h"

bool pf_component_unloader_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_unloader_t* out_unloader)
{
    if (!out_unloader) return false;
    const char* name = pf_combined_value(comp, ovr, "unpacker_name");
    *out_unloader = (pf_component_unloader_t){
        .unpacker_name = name
    };
    return true;
}

static void pf_component_unloader_apply(ecs_entity_t e, const void* component)
{
    const pf_component_unloader_t* cfg = (const pf_component_unloader_t*)component;
    ecs_entity_t unpacker = ecs_null();
    if (cfg && cfg->unpacker_name && cfg->unpacker_name[0] != '\0') {
        if (!name_entity_map_get(cfg->unpacker_name, &unpacker)) {
            LOGC(LOGCAT_PREFAB, LOG_LVL_WARN,
                 "unloader: unpacker_name '%s' not found in name_entity_map", cfg->unpacker_name);
            unpacker = ecs_null();
        }
    }
    cmp_add_unloader(e, unpacker);
}

// Returns a pointer to the static ops struct for this component type.
const pf_component_ops_t* pf_component_unloader_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_unloader_t),
        .build = (pf_build_fn)pf_component_unloader_build,
        .apply = pf_component_unloader_apply,
    };
    // above is used to be static const with enum id,
    // but we need to set the id at runtime,
    // so set it here but keep rest of the struct compile-time constant.
    ops.id = CMP_UNLOADER;
    return &ops;
}
