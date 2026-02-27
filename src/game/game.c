#include "game/game.h"

#include "game/ecs/ecs_game.h"
#include "game/ecs/ecs_components_game_register_all.h"
#include "game/game_actions.h"
#include "game/prefab/pf_register_game.h"
#include "game/ui/ui.h"
#include "engine/renderer/renderer.h"
#include "game/debug/debug_str/debug_str_game_register_all.h"
#include "game/debug/debug_commands/debug_command_game_register_all.h"
#include "game/debug/overlays/game_debug_nav_plan_overlay.h"
#include "game/debug/overlays/game_debug_ai_hearing_overlay.h"
#include "game/debug/overlays/game_debug_ai_sight_overlay.h"
#include "engine/app/engine_manager/engine_manager.h"
#include "engine/app/engine_phases/engine_phase.h"
#include "engine/services/camera/camera.h"
#include "engine/world/world_query.h"
#include "game/ecs/ecs_billboards_filter.h"
#include "game/ecs/helpers/ecs_player_helpers.h"
#include "game/ecs/schedule_systems_game_register_all.h"
#include "game/doors/door_registry.h"
#include "game/doors/door_registry_phase_hooks.h"
#include "game/game_fx_ids.h"
#include "engine/services/effects/fx_anim_library.h"
#include "engine/core/logger/logger.h"

#include <stdlib.h>

static void game_register_fx_anim_presets(void)
{
    static const fx_sprite_anim_desc_t drop_dust = {
        .texture_path = "assets/images/dust.png",
        .frame_w = 32,
        .frame_h = 32,
        .start_col = 0,
        .start_row = 0,
        .frame_count = 5,
        .fps = 12.f,
        .pos = { 0.0f, 0.0f },
        .origin = { .x = 16.0f, .y = 32.0f },
        .rotation_deg = 0.0f,
        .tint = GFX_WHITE,
        .use_existing_texture = false,
    };
    if (!fx_anim_library_register(GAME_FX_DROP_DUST, &drop_dust)) {
        LOGC(LOGCAT_MAIN, LOG_LVL_FATAL, "game: failed to register fx anim preset '%s'", GAME_FX_DROP_DUST);
        abort();
    }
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
}

// Init all game related subsystems, register all game related components, prefabs, ui layers, etc.
void game_init(void)
{
    game_register_fx_anim_presets();
    door_registry_init();
    door_registry_phase_hooks_register();
    input_actions_game_register();
    if (!engine_has_startup_world_tmx_path()) {
        engine_set_world_tmx_path("assets/maps/matthew_50x40.tmx");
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
