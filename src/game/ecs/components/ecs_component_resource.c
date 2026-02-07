#include "game/ecs/helpers/ecs_resource_helpers.h"

ecs_component_t CMP_RESOURCE;
resource_type_t cmp_resource_type[ECS_MAX_ENTITIES];

static void ecs_resource_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_resource_type[idx] = RESOURCE_TYPE_PLASTIC;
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
    if (type < 0 || type >= RESOURCE_TYPE_COUNT) type = RESOURCE_TYPE_PLASTIC;
    cmp_resource_type[idx] = type;
    ecs_mask[idx] |= CMP_MASK(CMP_RESOURCE);
}
