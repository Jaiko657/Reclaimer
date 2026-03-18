#pragma once

#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/services/name_entity_map/name_entity_map.h"

// Called when a name component is added/updated for entity index idx.
void name_entity_map_on_add_component(int idx);

// Called from ECS destroy hook for CMP_NAME before the entity slot is finalized.
void name_entity_map_on_destroy_entity(int idx);