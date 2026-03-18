#include "game/ecs/ecs_game.h"

ComponentMask   ecs_mask[ECS_MAX_ENTITIES];
uint32_t        ecs_gen[ECS_MAX_ENTITIES];
uint32_t        ecs_next_gen[ECS_MAX_ENTITIES];
cmp_position_t  cmp_pos[ECS_MAX_ENTITIES];
cmp_velocity_t  cmp_vel[ECS_MAX_ENTITIES];
cmp_anim_t      cmp_anim[ECS_MAX_ENTITIES];
cmp_sprite_t    cmp_spr[ECS_MAX_ENTITIES];
cmp_collider_t  cmp_col[ECS_MAX_ENTITIES];
cmp_phys_body_t cmp_phys_body[ECS_MAX_ENTITIES];
cmp_trigger_t   cmp_trigger[ECS_MAX_ENTITIES];
cmp_billboard_t cmp_billboard[ECS_MAX_ENTITIES];
cmp_liftable_t  cmp_liftable[ECS_MAX_ENTITIES];

ecs_component_t CMP_POS = 0;
ecs_component_t CMP_VEL = 1;
ecs_component_t CMP_ANIM = 2;
ecs_component_t CMP_SPR = 3;
ecs_component_t CMP_COL = 4;
ecs_component_t CMP_PHYS_BODY = 5;
ecs_component_t CMP_PLAYER = 6;
ecs_component_t CMP_RESOURCE = 7;
ecs_component_t CMP_STORAGE = 8;
ecs_component_t CMP_TRIGGER = 9;
ecs_component_t CMP_BILLBOARD = 10;
ecs_component_t CMP_LIFTABLE = 11;
ecs_component_t CMP_DOOR = 12;

bool ecs_alive_idx(int i)
{
    return ecs_gen[i] != 0;
}

bool ecs_alive_handle(ecs_entity_t e)
{
    return (e.idx < ECS_MAX_ENTITIES && ecs_gen[e.idx] == e.gen && e.gen != 0);
}

int ent_index_checked(ecs_entity_t e)
{
    return ecs_alive_handle(e) ? (int)e.idx : -1;
}

ecs_entity_t handle_from_index(int i)
{
    return (ecs_entity_t){ (uint32_t)i, ecs_gen[i] };
}

float clampf(float v, float a, float b)
{
    return (v < a) ? a : ((v > b) ? b : v);
}
