#include "game/ecs/helpers/ecs_player_helpers.h"

#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "game/ecs/ecs_game.h"
#include "engine/services/name_entity_map/name_entity_map.h"

ecs_entity_t ecs_find_player(void)
{
    ecs_entity_t player = ecs_null();
    //Much faster than iterating over all entities and checking for a player tag
    name_entity_map_get("player", &player);
    return player;
}
