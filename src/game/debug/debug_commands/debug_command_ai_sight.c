#include "engine/debug/debug_commands/debug_command_registry.h"
#include "game/debug/overlays/game_debug_ai_sight_overlay.h"

#include <stdio.h>

#if DEBUG_BUILD

static void handle_set_show_ai_sight(const char* args)
{
    int v = 0;
    if (sscanf(args, "%d", &v) != 1) {
        dbgcmd_replyf("usage: set show_ai_sight <0|1>\n");
        return;
    }
    game_debug_ai_sight_overlay_set(v != 0);
    dbgcmd_replyf("show_ai_sight: %s\n", v != 0 ? "on" : "off");
}

static void handle_get_show_ai_sight(const char* args)
{
    (void)args;
    dbgcmd_replyf("show_ai_sight: %s\n", game_debug_ai_sight_overlay_get() ? "true" : "false");
}

void debug_command_register_ai_sight(void)
{
    dbgcmd_register_set("show_ai_sight", handle_set_show_ai_sight);
    dbgcmd_register_get("show_ai_sight", handle_get_show_ai_sight);
}

#endif // DEBUG_BUILD
