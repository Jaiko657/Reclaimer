#include "engine/debug/debug_commands/debug_command_registry.h"
#include "game/debug/overlays/game_debug_ai_hearing_overlay.h"

#include <stdio.h>

#if DEBUG_BUILD

static void handle_set_show_ai_hearing(const char* args)
{
    int v = 0;
    if (sscanf(args, "%d", &v) != 1) {
        dbgcmd_replyf("usage: set show_ai_hearing <0|1>\n");
        return;
    }
    game_debug_ai_hearing_overlay_set(v != 0);
    dbgcmd_replyf("show_ai_hearing: %s\n", v != 0 ? "on" : "off");
}

static void handle_get_show_ai_hearing(const char* args)
{
    (void)args;
    dbgcmd_replyf("show_ai_hearing: %s\n", game_debug_ai_hearing_overlay_get() ? "true" : "false");
}

void debug_command_register_ai_hearing(void)
{
    dbgcmd_register_set("show_ai_hearing", handle_set_show_ai_hearing);
    dbgcmd_register_get("show_ai_hearing", handle_get_show_ai_hearing);
}

#endif // DEBUG_BUILD
