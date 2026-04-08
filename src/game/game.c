#include "game/game.h"

#include "game/services/level/game_level_manager.h"
#include "game/services/level/map_gen_manager.h"
#include "engine/debug/engine_debug_args/engine_debug_args.h"
#include "game/ecs/ecs_game.h"
#include "game/ecs/ecs_components_game_register_all.h"
#include "game/game_actions.h"
#include "game/game_manager.h"
#include "game/prefab/pf_register_game.h"
#include "game/ui/ui.h"
#include "game/awareness_indicator/awareness_indicator.h"
#include "engine/renderer/renderer.h"
#include "game/debug/debug_str/debug_str_game_register_all.h"
#include "game/debug/debug_commands/debug_command_game_register_all.h"
#include "game/debug/overlays/game_debug_nav_plan_overlay.h"
#include "game/debug/overlays/game_debug_ai_hearing_overlay.h"
#include "game/debug/overlays/game_debug_ai_sight_overlay.h"
#include "game/debug/overlays/game_debug_door_state_overlay.h"
#include "game/debug/overlays/game_debug_facts_overlay.h"
#include "game/debug/overlays/game_debug_nav_dynamic_overlay.h"
#include "engine/app/engine_manager/engine_manager.h"
#include "engine/app/engine_phases/engine_phase.h"
#include "engine/services/camera/camera.h"
#include "engine/world/world_query.h"
#include "game/ecs/ecs_billboards_filter.h"
#include "game/ecs/helpers/ecs_player_helpers.h"
#include "game/ecs/schedule_systems_game_register_all.h"
#include "game/services/doors/door_registry.h"
#include "game/services/doors/door_registry_phase_hooks.h"
#include "game/player_tools.h"
#include "game/services/extraction/game_extraction_status.h"
#include "game/ecs/systems/ecs_gravity_gun.h"

#include <stdint.h>
#include <stdio.h>
#include <time.h>

static const char* game_startup_seed(void)
{
#if DEBUG_BUILD
    const char* debug_seed = engine_debug_args_seed_override();
    if (debug_seed) return debug_seed;
#endif

    static char generated_seed[17];
    if (generated_seed[0] == '\0') {
        uintptr_t a = (uintptr_t)&generated_seed;
        uint32_t seed = (uint32_t)(a ^ (a >> 32));
        seed ^= (uint32_t)time(NULL);
        seed = seed * 1664525u + 1013904223u;
        snprintf(generated_seed, sizeof(generated_seed), "%u", seed);
    }
    return generated_seed;
}

// Runs after scene entities are loaded (startup and scene transitions).
static void game_scene_did_load(engine_phase_t phase, void* data)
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
    player_tools_reset();
    grav_gun_equip_player_if_needed();

    /* Awareness indicator needs renderer/GL ready before atlas load. */
    awareness_indicator_init();

    if (game_level_manager_current_scene() == LEVEL_SCENE_MAP) {
        game_extraction_status_set(EXTRACTION_NOT_READY);
    }

    // TODO: replace with real run-start call from gameplay code.
    if (!game_level_manager_is_run_active()) {
        game_level_manager_start_run(game_startup_seed(), 2);
    }
}

// Init all game related subsystems, register all game related components, prefabs, ui layers, etc.
void game_init(void)
{
    game_manager_init();
    game_extraction_status_init();
    game_level_manager_init();
    map_gen_manager_init();
    player_tools_init();
    door_registry_init();
    door_registry_phase_hooks_register();
    input_actions_game_register();
    if (!engine_has_startup_world_tmx_path()) {
        engine_set_world_tmx_path(game_level_manager_hub_tmx_path());
    }
    ecs_components_game_register_all();
    pf_components_game_register_all();
    ui_layers_game_register_all();
    ecs_billboards_register_game_filters();
    engine_phase_register(ENGINE_PHASE_SCENE_DID_LOAD, 0, game_scene_did_load, NULL, "game_scene_did_load");

#if DEBUG_BUILD
    renderer_overlay_register_layer(game_overlay_nav_plan_overlay, NULL, 0);
    renderer_overlay_register_layer(game_overlay_ai_hearing_overlay, NULL, 1);
    renderer_overlay_register_layer(game_overlay_ai_sight_overlay, NULL, 2);
    renderer_overlay_register_layer(game_overlay_door_state_overlay, NULL, 3);
    renderer_overlay_register_layer(game_overlay_nav_dynamic_overlay, NULL, 4);
    renderer_ui_register_layer(game_overlay_facts_overlay, NULL, 7);
    debug_str_game_register_all();
    debug_command_game_register_all();
#endif

    schedule_systems_game_register_all();
}

void game_shutdown(void)
{
    map_gen_manager_shutdown();
    game_level_manager_shutdown();
    game_extraction_status_shutdown();
    game_manager_shutdown();
    player_tools_shutdown();
    awareness_indicator_shutdown();
    door_registry_shutdown();
    ecs_game_shutdown(); //unused for now
}
