#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/ecs/ecs.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "game/ecs/ecs_game.h"
#include "engine/world/door_tiles.h"
#include "engine/world/world_map.h"

typedef uint32_t world_door_handle_t;

extern int g_asset_acquire_calls;
extern int g_asset_release_calls;
extern int g_asset_addref_calls;
extern int g_asset_collect_calls;
extern bool g_asset_valid_result;

extern int g_phys_create_calls;
extern int g_phys_destroy_calls;

extern int g_world_door_register_calls;
extern int g_world_door_unregister_calls;
extern int g_world_door_last_count;
extern door_tile_xy_t g_world_door_last_tiles[4];

extern int g_door_registry_add_calls;
extern int g_door_registry_remove_calls;

extern int g_world_resolve_mtv_calls;
extern int g_world_apply_edits_calls;

extern int g_ecs_register_system_calls;
extern int g_ecs_phase_calls[PHASE_COUNT];
extern int g_ecs_phase_order[16];
extern int g_ecs_phase_order_count;

extern int g_log_warn_calls;
extern int g_log_error_calls;

extern int g_fx_lines_clear_calls;
extern int g_name_map_add_calls;
extern int g_name_map_destroy_calls;
extern const world_map_t* g_world_get_map_ptr;
extern int g_world_tile_anim_disable_calls;
extern int g_world_set_tile_gid_calls;
extern int g_world_tile_anim_disable_last_layer;
extern int g_world_tile_anim_disable_last_tx;
extern int g_world_tile_anim_disable_last_ty;
extern bool g_world_tile_anim_disable_last_disable;
extern int g_world_set_tile_gid_last_layer;
extern int g_world_set_tile_gid_last_tx;
extern int g_world_set_tile_gid_last_ty;
extern uint32_t g_world_set_tile_gid_last_gid;
extern int g_world_subtile_size_value;

void ecs_core_stub_reset(void);
