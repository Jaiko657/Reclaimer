#pragma once

#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/ecs/core/ecs_registry.h"
#include "engine/world/world_areas.h"

#include <stdbool.h>
#include <stdint.h>

extern ecs_component_t CMP_PLAYER;

void nav_dynamic_test_stub_reset(void);

/* Two side-by-side rooms in a 4x1 tile (128x32 px) map; room ids 0 and 1. */
void nav_dynamic_test_stub_setup_default_rooms(void);

void nav_dynamic_test_stub_set_world_tiles(int tiles_w, int tiles_h, bool geometry_ok);
void nav_dynamic_test_stub_set_world_gen(uint32_t gen);
void nav_dynamic_test_stub_set_areas_ready(bool ready);

/* Configure a room used by world_areas_room_by_id (id must be 0..WORLD_AREAS_MAX_ROOMS-1). */
void nav_dynamic_test_stub_set_room_geometry(int room_id, const area_rect_t* rects, int rect_count);

void nav_dynamic_test_stub_clear_room_entities(void);
void nav_dynamic_test_stub_add_room_entity(int room_id, int entity_idx);

void nav_dynamic_test_stub_set_door_at(float x, float y, room_id_t room_a, room_id_t room_b);
