#pragma once

#include <stddef.h>
#include <stdbool.h>
#include "engine/ecs/ecs.h"
#include "engine/tiled/tiled.h"
#include "engine/prefab/parser/prefab.h"

typedef void (*pf_spawned_entity_fn)(ecs_entity_t entity, void* user);

typedef struct {
    size_t spawned_count;
    size_t failed_count;
} pf_spawn_from_map_result_t;

ecs_entity_t pf_spawn_entity(const prefab_t* prefab, const tiled_object_t* obj);
ecs_entity_t pf_spawn_entity_from_path(const char* prefab_path, const tiled_object_t* obj);
size_t pf_spawn_from_map(const world_map_t* map, const char* tmx_path);
bool pf_spawn_from_map_tracked(const world_map_t* map,
                               const char* tmx_path,
                               pf_spawned_entity_fn on_spawned,
                               void* user,
                               pf_spawn_from_map_result_t* out_result);
