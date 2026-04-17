#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"

#include <strings.h>

bool pf_component_upgrade_station_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_upgrade_station_t* out)
{
    if (!out) return false;
    upgrade_kind_t kind = UPGRADE_KIND_ENERGY;
    const char* value = pf_combined_value(comp, ovr, "upgrade_kind");
    if (value && strcasecmp(value, "cooling") == 0) {
        kind = UPGRADE_KIND_COOLING;
    }
    *out = (pf_component_upgrade_station_t){ .kind = kind };
    return true;
}

static void pf_component_upgrade_station_apply(ecs_entity_t e, const void* component)
{
    const pf_component_upgrade_station_t* v = (const pf_component_upgrade_station_t*)component;
    cmp_add_upgrade_station(e, v->kind);
}

const pf_component_ops_t* pf_component_upgrade_station_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_upgrade_station_t),
        .build = (pf_build_fn)pf_component_upgrade_station_build,
        .apply = pf_component_upgrade_station_apply,
    };
    ops.id = CMP_UPGRADE_STATION;
    return &ops;
}
