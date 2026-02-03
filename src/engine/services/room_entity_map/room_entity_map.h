#pragma once

#include <stdbool.h>
#include "engine/ecs/ecs.h"

#define ROOM_ENTITY_MAP_SLOTS_PER_ROOM 256

typedef struct {
    int   entity_idx[ROOM_ENTITY_MAP_SLOTS_PER_ROOM];
    int   count;
} room_entity_list_t;

void                       room_entity_map_init(void);
void                       room_entity_map_shutdown(void);
const room_entity_list_t*  room_entity_map_get(int room_id);
