#pragma once

#include "engine/ecs/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/runtime/entity_name_map.h"

// Called when a name component is added/updated for entity index idx.
void entity_name_map_on_add_component(int idx);

// Called from ECS destroy hook for ENUM_NAME before the entity slot is finalized.
void entity_name_map_on_destroy_entity(int idx);

