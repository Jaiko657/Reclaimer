#include "engine/ecs/ecs_engine.h"

void ecs_phys_body_create_for_entity(int idx)
{
    const ComponentMask req = (CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL) | CMP_MASK(CMP_PHYS_BODY));
    if (!ecs_alive_idx(idx) || (ecs_mask[idx] & req) != req) return;

    cmp_phys_body_t* pb = &cmp_phys_body[idx];
    if (pb->created) return;

    pb->created = true;
}

void ecs_phys_body_destroy_for_entity(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_phys_body_t* pb = &cmp_phys_body[idx];
    pb->created = false;
}

void ecs_phys_destroy_all(void)
{
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if (!(ecs_mask[i] & CMP_MASK(CMP_PHYS_BODY))) continue;
        ecs_phys_body_destroy_for_entity(i);
    }
}
