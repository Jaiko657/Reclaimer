#include "game/ecs/ecs_game.h"

// =============== ECS Storage =============
cmp_player_t    cmp_player[ECS_MAX_ENTITIES];
cmp_conveyor_t  cmp_conveyor[ECS_MAX_ENTITIES];
cmp_conveyor_rider_t cmp_conveyor_rider[ECS_MAX_ENTITIES];
cmp_liftable_t  cmp_liftable[ECS_MAX_ENTITIES];
cmp_grav_gun_t  cmp_grav_gun[ECS_MAX_ENTITIES];
cmp_gun_charger_t cmp_gun_charger[ECS_MAX_ENTITIES];
cmp_door_t      cmp_door[ECS_MAX_ENTITIES];
cmp_unloader_t  cmp_unloader[ECS_MAX_ENTITIES];
cmp_unpacker_t  cmp_unpacker[ECS_MAX_ENTITIES];
resource_type_t cmp_resource_type[ECS_MAX_ENTITIES];
cmp_storage_t   cmp_storage[ECS_MAX_ENTITIES];

//Might need this no idea yet
void ecs_game_shutdown(void)
{
}
