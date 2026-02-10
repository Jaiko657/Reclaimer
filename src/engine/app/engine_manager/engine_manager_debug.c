#if DEBUG_BUILD

#include "engine/app/engine_manager/engine_manager.h"
#include "engine/app/engine_scenes/engine_scenes.h"
#include "engine/app/engine_phases/engine_phase.h"
#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/world/world_query.h"
#include "engine/services/toast/toast.h"

bool engine_reload_world(void)
{
    const char* path = engine_scenes_get_current_path();
    if (!path || path[0] == '\0') return false;
    if (!engine_load_world(path)) return false;
    engine_phase_run(ENGINE_PHASE_SCENE_DID_LOAD);
    return true;
}

static void handle_run_tiled_reload(const char* args)
{
    (void)args;
    bool ok = engine_reload_world();
    int w = 0, h = 0;
    if (!world_size_tiles(&w, &h)) { w = 0; h = 0; }
    ui_toast(1.0f, "TMX reload: %s (%dx%d tiles)", ok ? "ok" : "failed", w, h);
}

void debug_command_register_engine_manager(void)
{
    dbgcmd_register_run("tiled_reload", handle_run_tiled_reload);
}

#endif
