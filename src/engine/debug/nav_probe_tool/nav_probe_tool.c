#include "engine/debug/nav_probe_tool/nav_probe_tool.h"

#if DEBUG_BUILD

#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/world/world_areas.h"

#include <stdio.h>

static bool s_enabled = false;

void nav_probe_tool_set_enabled(bool v) { s_enabled = v; }
bool nav_probe_tool_get_enabled(void)   { return s_enabled; }

void nav_probe_tool_on_click(float world_x, float world_y)
{
    world_areas_debug_log_point("L-click (nav probe tool)", world_x, world_y);
}

static void handle_set_nav_probe_mode(const char* args)
{
    int v = 0;
    sscanf(args, "%d", &v);
    s_enabled = v != 0;
}

static void handle_get_nav_probe_mode(const char* args)
{
    (void)args;
    dbgcmd_replyf("nav_probe_mode: %s\n", s_enabled ? "true" : "false");
}

void debug_command_register_nav_probe_tool(void)
{
    dbgcmd_register_set("nav_probe_mode", handle_set_nav_probe_mode);
    dbgcmd_register_get("nav_probe_mode", handle_get_nav_probe_mode);
}

#endif
