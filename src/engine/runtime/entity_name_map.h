#pragma once

#include <stdbool.h>

#include "engine/ecs/ecs.h"

// Initializes the global entity name map. Called by the engine manager.
void entity_name_map_init(void);
void entity_name_map_shutdown(void);

// Looks up an entity by name. Returns true on success.
// out_entity may be NULL; on failure the value is not modified.
bool entity_name_map_get(const char* name, ecs_entity_t* out_entity);

