#include "engine/ecs/components/ecs_components_engine.h"

ecs_component_t CMP_COL;
cmp_collider_t cmp_col[ECS_MAX_ENTITIES];

void ecs_component_phys_body_try_create_for_entity(int i);

void ecs_component_col_register(void)
{
    CMP_COL = ecs_component_register("COL");
}

void cmp_add_size(ecs_entity_t e, float hx, float hy)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    cmp_col[i] = (cmp_collider_t){ .hx = hx, .hy = hy };
    ecs_mask[i] |= CMP_MASK(CMP_COL);
    ecs_component_phys_body_try_create_for_entity(i);
}
