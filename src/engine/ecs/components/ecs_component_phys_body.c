#include "engine/ecs/components/ecs_components_engine.h"

#include "engine/ecs/ecs_physics.h"

ecs_component_t CMP_PHYS_BODY;
cmp_phys_body_t cmp_phys_body[ECS_MAX_ENTITIES];
ecs_component_hook_fn phys_body_create_hook = 0;

void ecs_component_phys_body_try_create_for_entity(int i)
{
    const ComponentMask req = (CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL) | CMP_MASK(CMP_PHYS_BODY));
    if ((ecs_mask[i] & req) != req) return;
    if (cmp_phys_body[i].created) return;
    if (phys_body_create_hook) {
        phys_body_create_hook(i);
    }
}

void ecs_component_phys_body_register(void)
{
    CMP_PHYS_BODY = ecs_component_register("PHYS_BODY");
    ecs_register_component_destroy_hook(CMP_PHYS_BODY, ecs_phys_body_destroy_for_entity);
    ecs_register_phys_body_create_hook(ecs_phys_body_create_for_entity);
}

void cmp_add_phys_body(ecs_entity_t e, PhysicsType type, float mass, unsigned int category_bits, unsigned int mask_bits)
{
    int i = ent_index_checked(e);
    if (i < 0) return;

    float inv_mass = (mass != 0.0f) ? (1.0f / mass) : 0.0f;
    cmp_phys_body[i] = (cmp_phys_body_t){
        .type = type,
        .mass = mass,
        .inv_mass = inv_mass,
        .category_bits = category_bits,
        .mask_bits = mask_bits,
        .default_category_bits = category_bits,
        .default_mask_bits = mask_bits,
        .default_type = type,
        .created = false
    };
    ecs_mask[i] |= CMP_MASK(CMP_PHYS_BODY);
    ecs_component_phys_body_try_create_for_entity(i);
}
