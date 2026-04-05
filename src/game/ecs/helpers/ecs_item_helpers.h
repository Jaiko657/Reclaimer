#pragma once

#include "game/ecs/ecs_game.h"

resource_type_t item_type_yields(item_type_t t);
const char*     item_type_to_string(item_type_t t);
bool            item_type_from_string(const char* s, item_type_t* out);
const char*     item_prefab_path(item_type_t t);
const char*     material_prefab_path(resource_type_t t);

item_type_t cmp_item_type_from_index(int idx);
