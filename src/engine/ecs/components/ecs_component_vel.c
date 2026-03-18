#include "engine/ecs/components/ecs_components_engine.h"

ecs_component_t CMP_VEL;
cmp_velocity_t cmp_vel[ECS_MAX_ENTITIES];

void ecs_component_vel_register(void)
{
    CMP_VEL = ecs_component_register("VEL");
}

void cmp_add_velocity(ecs_entity_t e, float x, float y, facing_t direction)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    smoothed_facing_t smoothed_dir = {
        .rawDir = direction,
        .facingDir = direction,
        .candidateDir = direction,
        .candidateTime = 0.0f
    };
    cmp_vel[i] = (cmp_velocity_t){ .x = x, .y = y, .facing = smoothed_dir, .move_speed = 0.0f };
    ecs_mask[i] |= CMP_MASK(CMP_VEL);
}
