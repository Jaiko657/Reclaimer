#include "engine/debug/nav_cost_probe/nav_cost_probe.h"

#if DEBUG_BUILD

#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/services/navigation/navigation.h"

#include <stdio.h>

static bool s_enabled = false;

void nav_cost_probe_set_enabled(bool v) { s_enabled = v; }
bool nav_cost_probe_get_enabled(void)   { return s_enabled; }

void nav_cost_probe_on_click(float world_x, float world_y)
{
    uint8_t cost = nav_get_cost_at_world_point(world_x, world_y);
    dbgcmd_replyf("[nav_cost] (%.1f, %.1f) cost=%d\n", world_x, world_y, (int)cost);
}

static void handle_set_nav_cost_probe_mode(const char* args)
{
    int v = 0;
    sscanf(args, "%d", &v);
    s_enabled = v != 0;
}

static void handle_get_nav_cost_probe_mode(const char* args)
{
    (void)args;
    dbgcmd_replyf("nav_cost_probe_mode: %s\n", s_enabled ? "true" : "false");
}

void debug_command_register_nav_cost_probe(void)
{
    dbgcmd_register_set("nav_cost_probe_mode", handle_set_nav_cost_probe_mode);
    dbgcmd_register_get("nav_cost_probe_mode", handle_get_nav_cost_probe_mode);
}

#endif
