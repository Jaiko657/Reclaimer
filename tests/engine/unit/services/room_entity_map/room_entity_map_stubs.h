#pragma once

#include "engine/world/world_areas.h"

void room_entity_map_stub_reset_world(void);
void room_entity_map_stub_set_ready(int room_count);
void room_entity_map_stub_set_room_lookup(world_areas_point_kind_t kind, room_id_t room_id);
void room_entity_map_stub_set_door(room_id_t room_a, room_id_t room_b);
void room_entity_map_stub_clear_door(void);
void room_entity_map_stub_set_room_id(int idx, room_id_t room_id);

typedef void (*room_entity_map_stub_dbg_run_fn)(const char* args);
void room_entity_map_stub_reset_debug_cmds(void);
const char* room_entity_map_stub_get_last_registered_cmd(void);
room_entity_map_stub_dbg_run_fn room_entity_map_stub_get_last_registered_run(void);
void room_entity_map_stub_clear_debug_log(void);
const char* room_entity_map_stub_debug_log(void);
