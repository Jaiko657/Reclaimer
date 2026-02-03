#if DEBUG_BUILD

#include "engine/core/asset/asset.h"
#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/services/toast/toast.h"

static void handle_run_assets_reload(const char* args)
{
    (void)args;
    asset_reload_all();
    ui_toast(1.0f, "Assets reloaded");
}

static void handle_run_assets_log(const char* args)
{
    (void)args;
    asset_log_debug();
    ui_toast(1.0f, "Assets logged");
}

void debug_command_register_asset(void)
{
    dbgcmd_register_run("assets_reload", handle_run_assets_reload);
    dbgcmd_register_run("assets_log",    handle_run_assets_log);
}

#endif

