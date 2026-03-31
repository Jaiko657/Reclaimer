#pragma once

#include <stdbool.h>

#include "engine/core/input/input.h"
#include "engine/world/world_map.h"
#include "game/ecs/ecs_game.h"
#include "engine/ecs/ecs_proximity.h"
#include "game/game_manager.h"

void ecs_game_systems_stubs_reset(void);

void ecs_game_systems_stub_add_prox_pair(ecs_entity_t trigger_owner, ecs_entity_t matched_entity);
void ecs_game_systems_stub_add_prox_enter_pair(ecs_entity_t trigger_owner, ecs_entity_t matched_entity);
void ecs_game_systems_stub_add_prox_exit_pair(ecs_entity_t trigger_owner, ecs_entity_t matched_entity);

void ecs_game_systems_stub_set_storage_get_result(bool ok,
                                                  const int counts[RESOURCE_TYPE_COUNT],
                                                  int capacity);
void ecs_game_systems_stub_set_storage_take_result(bool ok, resource_type_t type);
void ecs_game_systems_stub_set_storage_find_player(ecs_entity_t entity);

int ecs_game_systems_stub_storage_add_calls(void);
ecs_entity_t ecs_game_systems_stub_storage_add_last_entity(void);
resource_type_t ecs_game_systems_stub_storage_add_last_type(void);
int ecs_game_systems_stub_storage_add_last_count(void);

int ecs_game_systems_stub_take_random_calls(void);
ecs_entity_t ecs_game_systems_stub_take_random_last_entity(void);

int ecs_game_systems_stub_destroy_calls(void);
ecs_entity_t ecs_game_systems_stub_destroy_last_entity(void);
int ecs_game_systems_stub_destroy_phys_body_calls(void);
int ecs_game_systems_stub_destroy_phys_body_last_idx(void);

const char *ecs_game_systems_stub_last_toast(void);

void ecs_game_systems_stub_set_spawn_result(ecs_entity_t entity);
const char *ecs_game_systems_stub_last_spawn_path(void);
int ecs_game_systems_stub_cmp_add_position_calls(void);
ecs_entity_t ecs_game_systems_stub_cmp_add_position_last_entity(void);
float ecs_game_systems_stub_cmp_add_position_last_x(void);
float ecs_game_systems_stub_cmp_add_position_last_y(void);

void ecs_game_systems_stub_set_door_result(const area_door_t *door);
void ecs_game_systems_stub_set_room_result(world_areas_point_kind_t kind, room_id_t room_id);
int ecs_game_systems_stub_visibility_current_room_calls(void);
int ecs_game_systems_stub_visibility_last_current_room(void);
int ecs_game_systems_stub_visibility_doorway_calls(void);
int ecs_game_systems_stub_visibility_last_room_a(void);
int ecs_game_systems_stub_visibility_last_room_b(void);

void ecs_game_systems_stub_set_move_axis(float x, float y);
int ecs_game_systems_stub_player_tools_handle_input_calls(void);
const input_t *ecs_game_systems_stub_player_tools_last_input(void);
void ecs_game_systems_stub_set_freecam(int on);

void ecs_game_systems_stub_set_find_player(ecs_entity_t entity);
int ecs_game_systems_stub_nav_goal_calls(void);
ecs_entity_t ecs_game_systems_stub_nav_goal_last_entity(void);
float ecs_game_systems_stub_nav_goal_last_x(void);
float ecs_game_systems_stub_nav_goal_last_y(void);
float ecs_game_systems_stub_nav_goal_last_speed(void);
int ecs_game_systems_stub_game_over_calls(void);
game_over_reason_t ecs_game_systems_stub_last_game_over_reason(void);

void ecs_game_systems_stub_set_world_has_map(bool has_map);
void ecs_game_systems_stub_set_world_map(const world_map_t *map);
int ecs_game_systems_stub_world_set_tile_calls(void);
int ecs_game_systems_stub_world_set_tile_last_layer(void);
int ecs_game_systems_stub_world_set_tile_last_tx(void);
int ecs_game_systems_stub_world_set_tile_last_ty(void);
uint32_t ecs_game_systems_stub_world_set_tile_last_gid(void);

void ecs_game_systems_stub_set_door_connector(ecs_entity_t entity, int connector_id);
int ecs_game_systems_stub_door_update_calls(void);
ecs_entity_t ecs_game_systems_stub_door_update_last_entity(void);
int ecs_game_systems_stub_last_door_hearing_connector(void);
