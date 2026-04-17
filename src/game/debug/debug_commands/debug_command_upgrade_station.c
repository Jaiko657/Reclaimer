#include "engine/debug/debug_commands/debug_command_registry.h"
#include "game/ecs/systems/ecs_upgrade_station_debug.h"

#include <stdio.h>

#if DEBUG_BUILD

static void handle_set_upgrade_station_log(const char* args)
{
    int v = 0;
    if (sscanf(args, "%d", &v) != 1 || (v != 0 && v != 1)) {
        dbgcmd_replyf("usage: set upgrade_station_log <0|1>\n");
        return;
    }
    upgrade_station_log_set_enabled(v != 0);
    dbgcmd_replyf("upgrade_station_log: %s\n", v ? "on" : "off");
}

static void handle_get_upgrade_station_log(const char* args)
{
    (void)args;
    dbgcmd_replyf("upgrade_station_log: %s\n", upgrade_station_log_get_enabled() ? "true" : "false");
}

void debug_command_register_upgrade_station(void)
{
    dbgcmd_register_set("upgrade_station_log", handle_set_upgrade_station_log);
    dbgcmd_register_get("upgrade_station_log", handle_get_upgrade_station_log);
}

#endif
