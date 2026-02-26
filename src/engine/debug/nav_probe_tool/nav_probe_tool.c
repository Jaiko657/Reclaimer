#include "engine/debug/nav_probe_tool/nav_probe_tool.h"

#if DEBUG_BUILD

#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/world/world_areas.h"

#include <stdio.h>

static bool s_enabled = false;

void location_point_tool_set_enabled(bool v) { s_enabled = v; }
bool location_point_tool_get_enabled(void)   { return s_enabled; }

void location_point_log(float world_x, float world_y)
{
    world_areas_debug_log_point("location_point", world_x, world_y);
}

void location_point_tool_on_click(float world_x, float world_y)
{
    location_point_log(world_x, world_y);
}

static void handle_set_location_point_tool(const char* args)
{
    int v = 0;
    sscanf(args, "%d", &v);
    s_enabled = v != 0;
    dbgcmd_replyf("location_point_tool: %s\n", s_enabled ? "on" : "off");
}

static void handle_get_location_point_tool(const char* args)
{
    (void)args;
    dbgcmd_replyf("location_point_tool: %s\n", s_enabled ? "true" : "false");
}

static void handle_run_location_point_log(const char* args)
{
    float x = 0.0f;
    float y = 0.0f;
    if (sscanf(args, "%f %f", &x, &y) != 2) {
        dbgcmd_replyf("usage: run location_point_log <x> <y>\n");
        return;
    }
    location_point_log(x, y);
}

void debug_command_register_location_point_tool(void)
{
    dbgcmd_register_set("location_point_tool", handle_set_location_point_tool);
    dbgcmd_register_get("location_point_tool", handle_get_location_point_tool);
    dbgcmd_register_run("location_point_log", handle_run_location_point_log);
}

#endif
