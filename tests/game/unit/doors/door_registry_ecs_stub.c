#include "door_registry_test_ecs.h"

#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "game/ecs/ecs_game.h"

#include <stddef.h>
#include <string.h>

ComponentMask ecs_mask[ECS_MAX_ENTITIES];
uint32_t ecs_gen[ECS_MAX_ENTITIES];
uint32_t ecs_next_gen[ECS_MAX_ENTITIES];

cmp_position_t cmp_pos[ECS_MAX_ENTITIES];
cmp_name_t cmp_name[ECS_MAX_ENTITIES];
cmp_door_t cmp_door[ECS_MAX_ENTITIES];

ecs_component_t CMP_POS = 1;
ecs_component_t CMP_NAME = 2;
ecs_component_t CMP_DOOR = 3;

ecs_component_hook_fn phys_body_create_hook = NULL;

void ecs_game_shutdown(void) {}

void ecs_register_component_destroy_hook(ecs_component_t comp, ecs_component_hook_fn fn)
{
    (void)comp;
    (void)fn;
}

void ecs_register_phys_body_create_hook(ecs_component_hook_fn fn)
{
    phys_body_create_hook = fn;
}

int ent_index_checked(ecs_entity_t e)
{
    return (e.idx < ECS_MAX_ENTITIES && ecs_gen[e.idx] == e.gen && e.gen != 0) ? (int)e.idx : -1;
}

bool ecs_alive_handle(ecs_entity_t e)
{
    return ent_index_checked(e) >= 0;
}

bool ecs_alive_idx(int i)
{
    return i >= 0 && i < ECS_MAX_ENTITIES && ecs_gen[i] != 0;
}

ecs_entity_t handle_from_index(int i)
{
    if (i < 0 || i >= ECS_MAX_ENTITIES) return ecs_null();
    if (ecs_gen[i] == 0) return ecs_null();
    return (ecs_entity_t){ (uint32_t)i, ecs_gen[i] };
}

void door_registry_test_ecs_reset(void)
{
    memset(ecs_mask, 0, sizeof(ecs_mask));
    memset(ecs_gen, 0, sizeof(ecs_gen));
    memset(ecs_next_gen, 0, sizeof(ecs_next_gen));
    memset(cmp_pos, 0, sizeof(cmp_pos));
    memset(cmp_name, 0, sizeof(cmp_name));
    memset(cmp_door, 0, sizeof(cmp_door));
}
