#include "engine/debug/debug_commands/debug_command_registry.h"
#include "game/debug/overlays/game_debug_door_state_overlay.h"

#include <stdio.h>

#if DEBUG_BUILD

static void handle_set_show_door_state(const char* args)
{
    int v = 0;
    if (sscanf(args, "%d", &v) != 1) {
        dbgcmd_replyf("usage: set show_door_state <0|1>\n");
        return;
    }
    game_debug_door_state_overlay_set(v != 0);
    dbgcmd_replyf("show_door_state: %s\n", v != 0 ? "on" : "off");
}

static void handle_get_show_door_state(const char* args)
{
    (void)args;
    dbgcmd_replyf("show_door_state: %s\n",
                  game_debug_door_state_overlay_get() ? "true" : "false");
}

void debug_command_register_door_state_overlay(void)
{
    dbgcmd_register_set("show_door_state", handle_set_show_door_state);
    dbgcmd_register_get("show_door_state", handle_get_show_door_state);
}

#endif
