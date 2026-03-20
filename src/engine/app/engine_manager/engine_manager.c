#include "engine/app/engine_manager/engine_manager.h"
#include "engine/core/logger/logger.h"
#include "engine/core/input/input.h"
#include "engine/core/input/input_engine_actions.h"
#include "engine/core/asset/asset.h"
#include "engine/ecs/ecs.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/ecs/ecs_physics.h"
#include "engine/services/toast/toast.h"
#include "engine/renderer/renderer.h"
#include "engine/services/camera/camera.h"
#include "engine/world/world_map.h"
#include "engine/world/world_areas.h"
#include "engine/services/visibility/visibility.h"
#include "engine/services/name_entity_map/name_entity_map.h"
#include "engine/services/room_entity_map/room_entity_map.h"
#include "engine/services/room_graph/room_graph.h"
#include "engine/services/navigation/navigation.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/app/engine_scheduler/engine_register_systems.h"
#include "engine/core/platform/platform.h"
#include "engine/core/time/time.h"
#include "engine/app/engine_phases/engine_phase.h"
#include "engine/app/engine_phases/engine_phase_engine_hooks.h"
#include "engine/prefab/registry/pf_registry.h"
#include "engine/prefab/loading/pf_loading.h"
#include "engine/services/effects/fx_anim_library.h"
#include "engine/prefab/loading/pf_post_spawn_jobs.h"
#include "engine/app/engine_scenes/engine_scenes.h"
#include "engine/debug/debug_hotkeys/debug_hotkeys.h"
#include "engine/debug/debug_commands/debug_command_exec_file.h"
#include "engine/debug/time_control/time_control.h"
#include "engine/debug/stdin_commands/stdin_commands.h"
#include "engine/debug/engine_debug_args/engine_debug_args.h"

#include <string.h>

static char g_startup_tmx_path[256] = {0};

#if DEBUG_BUILD
#define ENGINE_DEFAULT_LOG_LEVEL LOG_LVL_DEBUG
#else
#define ENGINE_DEFAULT_LOG_LEVEL LOG_LVL_INFO
#endif

// ---- world loading ----------------------------------------------------------
// Loads TMX collision data and binds the renderer.
// Does NOT spawn entities, run phases, or attempt revert on failure.
// Callers (bootstrap, scene system) handle their own error recovery.

bool engine_load_world(const char* tmx_path)
{
    if (!tmx_path || tmx_path[0] == '\0') {
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR, "engine_load_world: no TMX path");
        return false;
    }

    if (!world_load_from_tmx(tmx_path, "walls")) {
        return false;
    }

    if (!renderer_bind_world_map()) {
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR, "engine_load_world: renderer bind failed for '%s'", tmx_path);
        return false;
    }

    return true;
}

// ---- entity spawning --------------------------------------------------------

static bool engine_init_entities(const char* tmx_path)
{
    const world_map_t* map = world_get_map();
    pf_spawn_from_map_result_t spawn_result = {0};
    pf_post_spawn_jobs_report_t post_report = {0};
    if (!map) {
        LOGC(LOGCAT_ECS, LOG_LVL_ERROR, "init_entities: no tiled map loaded");
        return false;
    }

    pf_post_spawn_jobs_reset();
    if (!pf_spawn_from_map_tracked(map, tmx_path, NULL, NULL, &spawn_result)) {
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR,
             "init_entities: spawn failed for '%s' (%zu failures)",
             tmx_path, spawn_result.failed_count);
        pf_post_spawn_jobs_reset();
        return false;
    }

    pf_post_spawn_jobs_run(8, &post_report);
    if (post_report.failed > 0 || post_report.pending > 0) {
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR,
             "init_entities: post-spawn jobs failed for '%s' (queued=%zu done=%zu failed=%zu pending=%zu passes=%d)",
             tmx_path,
             post_report.queued,
             post_report.done,
             post_report.failed,
             post_report.pending,
             post_report.passes);
        pf_post_spawn_jobs_reset();
        return false;
    }

    pf_post_spawn_jobs_reset();
    return true;
}

// ---- bootstrap: first scene load at startup ---------------------------------

static bool engine_scene_bootstrap_load(const char* tmx_path)
{
    if (!engine_load_world(tmx_path)) {
        LOGC(LOGCAT_MAIN, LOG_LVL_FATAL, "Failed to load startup TMX '%s'", tmx_path);
        return false;
    }

    if (!engine_init_entities(tmx_path)) {
        LOGC(LOGCAT_MAIN, LOG_LVL_FATAL, "init_entities failed");
        return false;
    }

    engine_scenes_set_current_path(tmx_path);
    engine_phase_run(ENGINE_PHASE_SCENE_DID_LOAD);
    return true;
}

// ---- init / run / shutdown --------------------------------------------------

static bool engine_init_subsystems(const char *title, int argc, char** argv)
{
    // Core infrastructure
    char startup_work_dir[512] = {0};
    platform_init_opts_t platform_opts = {0};
    platform_opts.work_dir = engine_debug_args_find_work_dir_override(
        argc, argv, startup_work_dir, sizeof(startup_work_dir));
    platform_init(&platform_opts);
    log_set_min_level(ENGINE_DEFAULT_LOG_LEVEL);

    // Engine framework
    engine_scheduler_init();
    ui_toast_init();

    // Input
    input_engine_register_actions();
    input_engine_bind_defaults();

    // ECS
    ecs_init();
    ecs_engine_init();
    asset_init();
    fx_anim_library_init();
    if (!fx_anim_library_load_presets_dir("assets/effects/presets")) {
        LOGC(LOGCAT_MAIN, LOG_LVL_WARN, "Could not load fx anim presets from assets/effects/presets");
    }

    // Services
    name_entity_map_init();
    room_entity_map_init();
    camera_init();
    visibility_init();

    // Prefab + renderer registries
    pf_register_engine_components();
    pf_post_spawn_jobs_init();
    renderer_ui_registry_init();
#if DEBUG_BUILD
    renderer_overlay_registry_init();
#endif

    // Debug
    debug_hotkeys_init();
    debug_stdin_init();
#if DEBUG_BUILD
    engine_debug_args_init(argc, argv);
#endif

    // System scheduling + lifecycle hooks
    engine_register_systems();
    engine_phase_register_engine_hooks();

    // Run game init (registers game components, systems, prefabs, UI, phases).
    // DEBUG builds: startup CLI (e.g. --custom-tmx) is parsed in engine_debug_args_init (before this).
    engine_phase_run(ENGINE_PHASE_GAME_INIT);

    // Finalize input (after game has registered its actions/bindings)
    input_init();

    // Validate that game_init configured a startup TMX
    if (!g_startup_tmx_path[0]) {
        LOGC(LOGCAT_MAIN, LOG_LVL_FATAL,
             "No startup TMX configured. Call engine_set_world_tmx_path() in game init.");
        return false;
    }

    // Create window
    if (!renderer_init(1280, 720, title, 0)) {
        LOGC(LOGCAT_MAIN, LOG_LVL_FATAL, "renderer_init failed");
        return false;
    }

    // Load first scene (TMX + entities + SCENE_DID_LOAD phase)
    if (!engine_scene_bootstrap_load(g_startup_tmx_path)) return false;

#if DEBUG_BUILD
    // Apply debug startup args (e.g. --cmd ...) after scene/content are loaded.
    engine_phase_run(ENGINE_PHASE_DEBUG_ARGS);
#endif

    return true;
}

bool engine_init(const char *title, int argc, char** argv)
{
    if (!engine_init_subsystems(title, argc, argv)) {
        engine_shutdown();
        return false;
    }
    return true;
}

int engine_run(void)
{
    const float FIXED_DT = 1.0f / 60.0f;
    float acc = 0.0f;

    while (!platform_should_close()) {
        platform_poll_events();
        input_begin_frame();
        debug_exec_file_on_frame();

        float frame = time_frame_dt();
        if (frame > 0.25f) frame = 0.25f;  // avoid spiral of death

        // Debug time control is the only seam here. In release builds these helpers
        // compile to pass-through/no-op functions, so this loop collapses to the
        // original fixed-step behavior without introducing release-only branches.
        float sim_frame = engine_debug_time_scale_frame_dt(frame);
        acc += sim_frame;

        if (engine_debug_time_get_paused()) {
            engine_scheduler_present(0.0f);
        }

        while (engine_debug_time_should_tick_when_paused() && acc >= FIXED_DT) {
            input_t in = input_for_tick();
            engine_scheduler_tick(FIXED_DT, &in);
            engine_debug_time_on_tick_advanced();
            debug_exec_file_on_tick();
            platform_on_game_tick();
            acc -= FIXED_DT;
        }
        engine_scheduler_present(sim_frame);
    }

    return 0;
}

void engine_shutdown(void)
{
    debug_stdin_shutdown();
    ecs_phys_destroy_all();

    engine_phase_run(ENGINE_PHASE_PRE_SHUTDOWN);
    engine_phase_shutdown();

    // Tear down in roughly reverse init order
    ecs_engine_shutdown();
    ecs_shutdown();
    fx_anim_library_shutdown();
    asset_shutdown();
    pf_post_spawn_jobs_shutdown();
    renderer_shutdown();
    camera_shutdown();
    room_graph_shutdown();
    nav_cost_grid_shutdown();
    world_areas_shutdown();
    world_shutdown();
    visibility_shutdown();
    name_entity_map_shutdown();
    room_entity_map_shutdown();
}

// ---- public API -------------------------------------------------------------

bool engine_set_world_tmx_path(const char* tmx_path)
{
    if (!tmx_path || tmx_path[0] == '\0') {
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR, "engine_set_world_tmx_path: empty path");
        return false;
    }
    strncpy(g_startup_tmx_path, tmx_path, sizeof(g_startup_tmx_path));
    g_startup_tmx_path[sizeof(g_startup_tmx_path) - 1] = '\0';
    return true;
}

bool engine_has_startup_world_tmx_path(void)
{
    return g_startup_tmx_path[0] != '\0';
}

const char* engine_get_world_tmx_path(void)
{
    return engine_scenes_get_current_path();
}
