#include "game/ecs/ecs_game.h"

ecs_component_t CMP_EXTRACTION_ZONE;
cmp_extraction_zone_t cmp_extraction_zone[ECS_MAX_ENTITIES];

void ecs_component_extraction_zone_register(void)
{
    CMP_EXTRACTION_ZONE = ecs_component_register("EXTRACTION_ZONE");
}

void cmp_add_extraction_zone(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    cmp_extraction_zone[idx] = (cmp_extraction_zone_t){0};
    ecs_mask[idx] |= CMP_MASK(CMP_EXTRACTION_ZONE);
}
