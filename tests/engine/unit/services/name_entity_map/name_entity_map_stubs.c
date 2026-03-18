#include "engine/ecs/ecs.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/ecs/core/ecs_engine_components.h"

ComponentMask ecs_mask[ECS_MAX_ENTITIES];
uint32_t ecs_gen[ECS_MAX_ENTITIES];
uint32_t ecs_next_gen[ECS_MAX_ENTITIES];
cmp_name_t cmp_name[ECS_MAX_ENTITIES];

ecs_component_t CMP_NAME = 0;

bool ecs_alive_idx(int i)
{
    if (i < 0 || i >= ECS_MAX_ENTITIES) return false;
    return ecs_gen[i] != 0;
}

bool ecs_alive_handle(ecs_entity_t e)
{
    if (e.idx >= ECS_MAX_ENTITIES) return false;
    return ecs_gen[e.idx] == e.gen && e.gen != 0;
}

int ent_index_checked(ecs_entity_t e)
{
    return ecs_alive_handle(e) ? (int)e.idx : -1;
}

ecs_entity_t handle_from_index(int i)
{
    if (i < 0 || i >= ECS_MAX_ENTITIES) return ecs_null();
    return (ecs_entity_t){ (uint32_t)i, ecs_gen[i] };
}
