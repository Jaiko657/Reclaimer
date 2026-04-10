#if DEBUG_BUILD

#include "game/game_manager.h"

#include "engine/debug/debug_commands/debug_command_registry.h"

#include <string.h>

static void handle_run_game_over(const char* args)
{
    game_over_reason_t reason = REASON_NONE;
    if (args && strcmp(args, "acid_room") == 0) {
        reason = REASON_ACID_ROOM;
    }

    game_manager_game_over(reason);
    dbgcmd_replyf("game_over: triggered\n");
}

static void handle_get_game_over(const char* args)
{
    (void)args;
    dbgcmd_replyf("game_over: %s\n", game_manager_is_game_over() ? "true" : "false");
}

void debug_command_register_game_manager(void)
{
    dbgcmd_register_run("game_over", handle_run_game_over);
    dbgcmd_register_get("game_over", handle_get_game_over);
}

#endif
