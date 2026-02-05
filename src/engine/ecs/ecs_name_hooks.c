#include "engine/ecs/ecs_core.h"
#include "engine/services/name_entity_map/name_entity_map_internal.h"

static void ecs_name_destroy_for_entity(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    if (!(ecs_mask[idx] & CMP_MASK(CMP_NAME))) return;
    name_entity_map_on_destroy_entity(idx);
}

void ecs_register_name_component_hooks(void)
{
    ecs_register_component_destroy_hook(CMP_NAME, ecs_name_destroy_for_entity);
}
