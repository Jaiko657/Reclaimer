#pragma once

#include "engine/ecs/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/runtime/name_entity_map.h"

// Called when a name component is added/updated for entity index idx.
void name_entity_map_on_add_component(int idx);

// Called from ECS destroy hook for ENUM_NAME before the entity slot is finalized.
void name_entity_map_on_destroy_entity(int idx);

// Debug-only: print all names and their entities
#if DEBUG_BUILD
void name_entity_map_debug_print_all(void);
#endif
