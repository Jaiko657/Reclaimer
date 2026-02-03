#if DEBUG_BUILD

#include "engine/app/engine_manager/engine_manager.h"
#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/world/world_query.h"
#include "engine/services/toast/toast.h"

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

