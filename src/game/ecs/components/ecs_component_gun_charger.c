#include "game/ecs/ecs_game.h"

ecs_component_t CMP_GUN_CHARGER;
cmp_gun_charger_t cmp_gun_charger[ECS_MAX_ENTITIES];

void ecs_component_gun_charger_register(void)
{
    CMP_GUN_CHARGER = ecs_component_register("GUN_CHARGER");
}

void cmp_add_gun_charger(ecs_entity_t e)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    cmp_gun_charger[i] = (cmp_gun_charger_t){
        .stored_gun = ecs_null(),
        .flash_timer = 0.0f
    };
    ecs_mask[i] |= CMP_MASK(CMP_GUN_CHARGER);
}
