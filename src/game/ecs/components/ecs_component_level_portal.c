#include "game/ecs/ecs_game.h"

ecs_component_t CMP_LEVEL_PORTAL;
cmp_level_portal_t cmp_level_portal[ECS_MAX_ENTITIES];

void ecs_component_level_portal_register(void)
{
    CMP_LEVEL_PORTAL = ecs_component_register("LEVEL_PORTAL");
}

void cmp_add_level_portal(ecs_entity_t e, level_portal_kind_t kind)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    cmp_level_portal[idx] = (cmp_level_portal_t){
        .kind = kind,
    };
    ecs_mask[idx] |= CMP_MASK(CMP_LEVEL_PORTAL);
}
