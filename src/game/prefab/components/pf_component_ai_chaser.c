#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"

bool pf_component_ai_chaser_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_ai_chaser_t* out_ai_chaser)
{
    if (!out_ai_chaser) return false;

    float sight_range = 160.0f;
    float move_speed = 90.0f;
    float spot_delay_sec = 0.5f;
    float arrival_radius = 6.0f;

    pf_parse_float(pf_combined_value(comp, ovr, "sight_range"), &sight_range);
    pf_parse_float(pf_combined_value(comp, ovr, "move_speed"), &move_speed);

    const char* spot_delay = pf_combined_value(comp, ovr, "spot_delay");
    if (!spot_delay) spot_delay = pf_combined_value(comp, ovr, "spot_delay_sec");
    pf_parse_float(spot_delay, &spot_delay_sec);

    pf_parse_float(pf_combined_value(comp, ovr, "arrival_radius"), &arrival_radius);

    *out_ai_chaser = (pf_component_ai_chaser_t){
        .sight_range = sight_range,
        .move_speed = move_speed,
        .spot_delay_sec = spot_delay_sec,
        .arrival_radius = arrival_radius,
    };
    return true;
}

static void pf_component_ai_chaser_apply(ecs_entity_t e, const void* component)
{
    const pf_component_ai_chaser_t* ai = (const pf_component_ai_chaser_t*)component;
    cmp_add_ai_chaser(e, ai->sight_range, ai->move_speed, ai->spot_delay_sec, ai->arrival_radius);
}

const pf_component_ops_t* pf_component_ai_chaser_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_ai_chaser_t),
        .build = (pf_build_fn)pf_component_ai_chaser_build,
        .apply = pf_component_ai_chaser_apply,
    };
    ops.id = CMP_AI_CHASER;
    return &ops;
}
