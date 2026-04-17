#include "game/ecs/ecs_game.h"

ecs_component_t CMP_UPGRADE_STATION;
cmp_upgrade_station_t cmp_upgrade_station[ECS_MAX_ENTITIES];

void ecs_component_upgrade_station_register(void)
{
    CMP_UPGRADE_STATION = ecs_component_register("UPGRADE_STATION");
}

void cmp_add_upgrade_station(ecs_entity_t e, upgrade_kind_t kind)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    cmp_upgrade_station[i] = (cmp_upgrade_station_t){ .kind = kind };
    ecs_mask[i] |= CMP_MASK(CMP_UPGRADE_STATION);
}
