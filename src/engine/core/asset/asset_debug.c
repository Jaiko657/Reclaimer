#if DEBUG_BUILD

#include "engine/core/asset/asset.h"
#include "engine/core/asset/asset_debug_overlay.h"
#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/services/toast/toast.h"

#include <stdio.h>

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

static void handle_set_show_asset_memory(const char* args)
{
    int v = 0;
    sscanf(args, "%d", &v);
    asset_debug_overlay_set(v != 0);
}

static void handle_get_show_asset_memory(const char* args)
{
    (void)args;
    dbgcmd_replyf("show_asset_memory: %s\n", asset_debug_overlay_get() ? "true" : "false");
}

void debug_command_register_asset(void)
{
    dbgcmd_register_run("assets_reload", handle_run_assets_reload);
    dbgcmd_register_run("assets_log",    handle_run_assets_log);
    dbgcmd_register_set("show_asset_memory", handle_set_show_asset_memory);
    dbgcmd_register_get("show_asset_memory", handle_get_show_asset_memory);
}

#endif
