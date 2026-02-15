#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"

#include <string.h>

bool pf_component_ai_hearing_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_ai_hearing_t* out_ai_hearing)
{
    if (!out_ai_hearing) return false;

    float hearing_range = 200.0f;
    bool  hear_doors = false;
    float hear_doors_radius = 200.0f;

    pf_parse_float(pf_combined_value(comp, ovr, "hearing_range"), &hearing_range);
    pf_parse_float(pf_combined_value(comp, ovr, "hear_doors_radius"), &hear_doors_radius);
    {
        const char* hd_str = pf_combined_value(comp, ovr, "hear_doors");
        if (hd_str) {
            hear_doors = (strcmp(hd_str, "true") == 0 || strcmp(hd_str, "1") == 0);
        }
    }

    *out_ai_hearing = (pf_component_ai_hearing_t){
        .hearing_range = hearing_range,
        .hear_doors = hear_doors,
        .hear_doors_radius = hear_doors_radius,
    };
    return true;
}

static void pf_component_ai_hearing_apply(ecs_entity_t e, const void* component)
{
    const pf_component_ai_hearing_t* ai = (const pf_component_ai_hearing_t*)component;
    cmp_add_ai_hearing(e, ai->hearing_range, ai->hear_doors, ai->hear_doors_radius);
}

const pf_component_ops_t* pf_component_ai_hearing_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_ai_hearing_t),
        .build = (pf_build_fn)pf_component_ai_hearing_build,
        .apply = pf_component_ai_hearing_apply,
    };
    ops.id = CMP_AI_HEARING;
    return &ops;
}
