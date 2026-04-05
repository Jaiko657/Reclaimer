#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"
#include "engine/prefab/components/pf_component_helpers.h"

bool pf_component_refiner_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_refiner_t* out)
{
    if (!out) return false;
    float warmup = 3.0f, ox = 0.0f, oy = 0.0f;
    pf_parse_float(pf_combined_value(comp, ovr, "warmup_duration"), &warmup);
    pf_parse_float(pf_combined_value(comp, ovr, "output_x"), &ox);
    pf_parse_float(pf_combined_value(comp, ovr, "output_y"), &oy);
    *out = (pf_component_refiner_t){ .warmup_duration = warmup, .output_x = ox, .output_y = oy };
    return true;
}

static void pf_component_refiner_apply(ecs_entity_t e, const void* component)
{
    const pf_component_refiner_t* r = (const pf_component_refiner_t*)component;
    cmp_add_refiner(e, r->warmup_duration, r->output_x, r->output_y);
}

const pf_component_ops_t* pf_component_refiner_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_refiner_t),
        .build = (pf_build_fn)pf_component_refiner_build,
        .apply = pf_component_refiner_apply,
    };
    ops.id = CMP_REFINER;
    return &ops;
}
