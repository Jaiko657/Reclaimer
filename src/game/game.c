#include "game/game.h"

#include "game/ecs/ecs_game.h"
#include "game/ecs/ecs_components_game_register_all.h"
#include "game/game_actions.h"
#include "game/prefab/pf_register_game.h"
#include "game/ui/ui.h"
#include "game/debug/debug_str/debug_str_game_register_all.h"
#include "game/debug/debug_commands/debug_command_game_register_all.h"
#include "engine/app/engine_manager/engine_manager.h"
#include "engine/app/engine_phases/engine_phase.h"
#include "engine/services/camera/camera.h"
#include "engine/world/world_query.h"
#include "game/ecs/ecs_billboards_filter.h"
#include "game/ecs/helpers/ecs_player_helpers.h"
#include "game/ecs/schedule_systems_game_register_all.h"
#include "game/doors/door_registry.h"

#include <stddef.h>

// Deferred until entities exist so the camera can target the player and world bounds are known.
static void game_post_entities(engine_phase_t phase, void* data)
{
    (void)phase;
    (void)data;

    ecs_entity_t player = ecs_find_player(); //Fast now, because engine has name->entity map.
    camera_set_target(player);

    camera_config_t cfg = camera_get_config();
    int world_w = 0;
    int world_h = 0;
    if (world_size_px(&world_w, &world_h)) {
        cfg.bounds = gfx_rect_xywh(0.0f, 0.0f, (float)world_w, (float)world_h);
    }

    gfx_vec2 player_pos = {0};
    if (ecs_get_position(player, &player_pos)) {
        cfg.position = player_pos;
    }

    cfg.zoom = 3.0f;
    cfg.deadzone_x = 128.0f;
    cfg.deadzone_y = 48.0f;
    camera_set_config(&cfg);
}

// Init all game related subsystems, register all game related components, prefabs, ui layers, etc.
void game_init(void)
{
    door_registry_init();
    input_actions_game_register();
    engine_set_world_tmx_path("assets/maps/matthew_50x40.tmx");
    ecs_components_game_register_all();
    pf_components_game_register_all();
    ui_layers_game_register_all();
    ecs_billboards_register_game_filters();
    engine_phase_register(ENGINE_PHASE_POST_ENTITIES, 0, game_post_entities, NULL, "game_post_entities");

#if DEBUG_BUILD
    debug_str_game_register_all();
    debug_command_game_register_all();
#endif

    schedule_systems_game_register_all();
}

void game_shutdown(void)
{
    door_registry_shutdown();
    ecs_game_shutdown(); //unused for now
}
