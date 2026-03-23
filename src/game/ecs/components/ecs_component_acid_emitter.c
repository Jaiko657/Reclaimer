#include "game/ecs/ecs_game.h"

ecs_component_t CMP_ACID_EMITTER;
cmp_acid_emitter_t cmp_acid_emitter[ECS_MAX_ENTITIES];

void ecs_component_acid_emitter_register(void)
{
    CMP_ACID_EMITTER = ecs_component_register("ACID_EMITTER");
}

void cmp_add_acid_emitter(ecs_entity_t e, int room_id)
{
    int i = ent_index_checked(e);
    if (i < 0) return;

    cmp_acid_emitter[i] = (cmp_acid_emitter_t){
        .room_id         = room_id,
        .state           = ACID_STATE_IDLE,
        .state_timer_sec = 0.0f,
        .effect_timer_sec = 0.0f,
    };
    ecs_mask[i] |= CMP_MASK(CMP_ACID_EMITTER);
}
