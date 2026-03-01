#include "game/ecs/ecs_game.h"

ecs_component_t CMP_NOISE_MAKER;
cmp_noise_maker_t cmp_noise_maker[ECS_MAX_ENTITIES];

void ecs_component_noise_maker_register(void)
{
    CMP_NOISE_MAKER = ecs_component_register("NOISE_MAKER");
}

void cmp_add_noise_maker(ecs_entity_t e, float delay_sec, float active_sec,
                         int room_hops, float pulse_interval_sec,
                         noise_maker_state_t initial_state)
{
    int i = ent_index_checked(e);
    if (i < 0) return;

    if (delay_sec < 0.0f) delay_sec = 0.0f;
    if (active_sec < 0.0f) active_sec = 0.0f;
    if (room_hops < 0) room_hops = 0;
    if (pulse_interval_sec <= 0.0f) pulse_interval_sec = 0.5f;

    if (initial_state < NOISE_MAKER_STATE_WARMING_UP || initial_state > NOISE_MAKER_STATE_DISABLED) {
        initial_state = NOISE_MAKER_STATE_DISABLED;
    }

    cmp_noise_maker[i] = (cmp_noise_maker_t){
        .delay_sec = delay_sec,
        .active_sec = active_sec,
        .room_hops = room_hops,
        .pulse_interval_sec = pulse_interval_sec,
        .state_timer_sec = (initial_state == NOISE_MAKER_STATE_WARMING_UP) ? delay_sec
                                                                           : ((initial_state == NOISE_MAKER_STATE_ACTIVE) ? active_sec : 0.0f),
        .pulse_timer_sec = 0.0f,
        .pulse_fx_timer_sec = 0.0f,
        .state = initial_state,
    };
    ecs_mask[i] |= CMP_MASK(CMP_NOISE_MAKER);
}
