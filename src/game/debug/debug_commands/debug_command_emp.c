#include "engine/debug/debug_commands/debug_command_registry.h"
#include "game/ecs/systems/ecs_emp_debug.h"

#include <stdio.h>

#if DEBUG_BUILD

static void handle_set_emp_log(const char* args)
{
    int v = 0;
    if (sscanf(args, "%d", &v) != 1 || (v != 0 && v != 1)) {
        dbgcmd_replyf("usage: set emp_log <0|1>\n");
        return;
    }
    emp_log_set_enabled(v != 0);
    dbgcmd_replyf("emp_log: %s\n", v ? "on" : "off");
}

static void handle_get_emp_log(const char* args)
{
    (void)args;
    dbgcmd_replyf("emp_log: %s\n", emp_log_get_enabled() ? "true" : "false");
}

void debug_command_register_emp(void)
{
    dbgcmd_register_set("emp_log", handle_set_emp_log);
    dbgcmd_register_get("emp_log", handle_get_emp_log);
}

#endif
