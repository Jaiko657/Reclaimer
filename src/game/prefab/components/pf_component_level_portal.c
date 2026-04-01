#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"

#include <strings.h>

bool pf_component_level_portal_build(const prefab_component_t* comp,
                                     const pf_override_ctx_t* ovr,
                                     pf_component_level_portal_t* out)
{
    if (!out) return false;

    const char* kind = pf_combined_value(comp, ovr, "kind");
    level_portal_kind_t parsed = LEVEL_PORTAL_NEXT;
    if (kind && (strcasecmp(kind, "return_hub") == 0 || strcasecmp(kind, "hub") == 0)) {
        parsed = LEVEL_PORTAL_RETURN_HUB;
    }

    *out = (pf_component_level_portal_t){
        .kind = parsed,
    };
    return true;
}

static void pf_component_level_portal_apply(ecs_entity_t e, const void* component)
{
    const pf_component_level_portal_t* portal = (const pf_component_level_portal_t*)component;
    cmp_add_level_portal(e, portal->kind);
}

const pf_component_ops_t* pf_component_level_portal_ops(void)
{
    static pf_component_ops_t ops = {
        .id             = 0,
        .component_size = sizeof(pf_component_level_portal_t),
        .build          = (pf_build_fn)pf_component_level_portal_build,
        .apply          = pf_component_level_portal_apply,
    };
    ops.id = CMP_LEVEL_PORTAL;
    return &ops;
}
