#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"

#include <string.h>

bool pf_component_noise_maker_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_noise_maker_t* out_noise_maker)
{
    if (!out_noise_maker) return false;

    float delay_sec = 3.0f;
    float active_sec = 3.0f;
    int room_hops = 1;
    float pulse_interval_sec = 0.5f;
    noise_maker_state_t initial_state = NOISE_MAKER_STATE_DISABLED;

    pf_parse_float(pf_combined_value(comp, ovr, "delay_sec"), &delay_sec);
    pf_parse_float(pf_combined_value(comp, ovr, "active_sec"), &active_sec);
    pf_parse_int(pf_combined_value(comp, ovr, "room_hops"), &room_hops);
    pf_parse_float(pf_combined_value(comp, ovr, "pulse_interval_sec"), &pulse_interval_sec);
    {
        const char* state = pf_combined_value(comp, ovr, "initial_state");
        if (state) {
            if (strcmp(state, "warming_up") == 0) {
                initial_state = NOISE_MAKER_STATE_WARMING_UP;
            } else if (strcmp(state, "active") == 0) {
                initial_state = NOISE_MAKER_STATE_ACTIVE;
            } else {
                initial_state = NOISE_MAKER_STATE_DISABLED;
            }
        }
    }

    *out_noise_maker = (pf_component_noise_maker_t){
        .delay_sec = delay_sec,
        .active_sec = active_sec,
        .room_hops = room_hops,
        .pulse_interval_sec = pulse_interval_sec,
        .initial_state = initial_state,
    };
    return true;
}

static void pf_component_noise_maker_apply(ecs_entity_t e, const void* component)
{
    const pf_component_noise_maker_t* noise_maker = (const pf_component_noise_maker_t*)component;
    cmp_add_noise_maker(e, noise_maker->delay_sec, noise_maker->active_sec,
                        noise_maker->room_hops, noise_maker->pulse_interval_sec,
                        noise_maker->initial_state);
}

const pf_component_ops_t* pf_component_noise_maker_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_noise_maker_t),
        .build = (pf_build_fn)pf_component_noise_maker_build,
        .apply = pf_component_noise_maker_apply,
    };
    ops.id = CMP_NOISE_MAKER;
    return &ops;
}
