#include "game/ecs/helpers/ecs_resource_helpers.h"

ecs_component_t CMP_RESOURCE;
resource_type_t cmp_resource_type[ECS_MAX_ENTITIES];
bool cmp_resource_refined[ECS_MAX_ENTITIES];

static void ecs_resource_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_resource_type[idx] = RESOURCE_TYPE_FERUS;
    cmp_resource_refined[idx] = false;
}

void ecs_component_resource_register(void)
{
    CMP_RESOURCE = ecs_component_register("RESOURCE");
    ecs_register_component_destroy_hook(CMP_RESOURCE, ecs_resource_on_destroy);
}

void cmp_add_resource(ecs_entity_t e, resource_type_t type)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    if (type < 0 || type >= RESOURCE_TYPE_COUNT) type = RESOURCE_TYPE_FERUS;
    cmp_resource_type[idx] = type;
    cmp_resource_refined[idx] = false;
    ecs_mask[idx] |= CMP_MASK(CMP_RESOURCE);
}

void cmp_add_resource_refined(ecs_entity_t e, resource_type_t type)
{
    cmp_add_resource(e, type);
    int idx = ent_index_checked(e);
    if (idx >= 0) cmp_resource_refined[idx] = true;
}
