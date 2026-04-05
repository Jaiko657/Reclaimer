#include "game/ecs/ecs_game.h"

ecs_component_t CMP_REFINER;
cmp_refiner_t cmp_refiner[ECS_MAX_ENTITIES];

void ecs_component_refiner_register(void)
{
    CMP_REFINER = ecs_component_register("REFINER");
}

void cmp_add_refiner(ecs_entity_t e, float warmup_duration, float output_x, float output_y)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    cmp_refiner[idx] = (cmp_refiner_t){
        .warmup_duration  = warmup_duration,
        .warmup_remaining = 0.0f,
        .refining         = false,
        .queued           = RESOURCE_TYPE_FERUS,
        .output_x         = output_x,
        .output_y         = output_y,
    };
    ecs_mask[idx] |= CMP_MASK(CMP_REFINER);
}
