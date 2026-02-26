#include "engine/debug/debug_commands/debug_command_registry.h"
#include "game/ecs/systems/ecs_gravity_gun_debug.h"

#include <stdio.h>

#if DEBUG_BUILD

static void handle_set_grav_gun_drop_log(const char* args)
{
    int v = 0;
    if (sscanf(args, "%d", &v) != 1 || (v != 0 && v != 1)) {
        dbgcmd_replyf("usage: set grav_gun_drop_log <0|1>\n");
        return;
    }
    grav_gun_drop_log_set_enabled(v != 0);
    dbgcmd_replyf("grav_gun_drop_log: %s\n", v ? "on" : "off");
}

static void handle_get_grav_gun_drop_log(const char* args)
{
    (void)args;
    dbgcmd_replyf("grav_gun_drop_log: %s\n", grav_gun_drop_log_get_enabled() ? "true" : "false");
}

void debug_command_register_grav_gun(void)
{
    dbgcmd_register_set("grav_gun_drop_log", handle_set_grav_gun_drop_log);
    dbgcmd_register_get("grav_gun_drop_log", handle_get_grav_gun_drop_log);
}

#endif
