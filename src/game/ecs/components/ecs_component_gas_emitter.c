#include "game/ecs/ecs_game.h"

ecs_component_t CMP_GAS_EMITTER;
cmp_gas_emitter_t cmp_gas_emitter[ECS_MAX_ENTITIES];

void ecs_component_gas_emitter_register(void)
{
    CMP_GAS_EMITTER = ecs_component_register("GAS_EMITTER");
}

void cmp_add_gas_emitter(ecs_entity_t e, int room_id)
{
    int i = ent_index_checked(e);
    if (i < 0) return;

    cmp_gas_emitter[i] = (cmp_gas_emitter_t){
        .room_id         = room_id,
        .state           = GAS_STATE_IDLE,
        .state_timer_sec = 0.0f,
        .effect_timer_sec = 0.0f,
    };
    ecs_mask[i] |= CMP_MASK(CMP_GAS_EMITTER);
}
