#include "engine/debug/debug_commands/debug_command_registry.h"
#include "game/awareness_indicator/awareness_indicator.h"

#include <stdio.h>

#if DEBUG_BUILD

static void handle_set_awareness_debug_rail(const char* args)
{
    int v = 0;
    if (sscanf(args, "%d", &v) != 1 || (v != 0 && v != 1)) {
        dbgcmd_replyf("usage: set awareness_debug_rail <0|1>\n");
        return;
    }
    awareness_indicator_debug_show_rail_set(v != 0);
    dbgcmd_replyf("awareness_debug_rail: %s\n", v ? "on" : "off");
}

static void handle_get_awareness_debug_rail(const char* args)
{
    (void)args;
    dbgcmd_replyf("awareness_debug_rail: %s\n",
                  awareness_indicator_debug_show_rail_get() ? "on" : "off");
}

void debug_command_register_awareness_indicator(void)
{
    dbgcmd_register_set("awareness_debug_rail", handle_set_awareness_debug_rail);
    dbgcmd_register_get("awareness_debug_rail", handle_get_awareness_debug_rail);
}

#endif
