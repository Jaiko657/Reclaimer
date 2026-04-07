#include "engine/debug/debug_commands/debug_command_registry.h"
#include "game/services/extraction/game_extraction_status.h"

#include <strings.h>

#if DEBUG_BUILD

static void handle_set_extraction_status(const char* args)
{
    if (!args) { dbgcmd_replyf("usage: set extraction_status <ready|not_ready>\n"); return; }
    const char* p = skip_ws(args);
    if (strcasecmp(p, "ready") == 0) {
        game_extraction_status_set(EXTRACTION_READY);
        dbgcmd_replyf("extraction_status: EXTRACTION_READY\n");
    } else if (strcasecmp(p, "not_ready") == 0) {
        game_extraction_status_set(EXTRACTION_NOT_READY);
        dbgcmd_replyf("extraction_status: EXTRACTION_NOT_READY\n");
    } else {
        dbgcmd_replyf("usage: set extraction_status <ready|not_ready>\n");
    }
}

static void handle_get_extraction_status(const char* args)
{
    (void)args;
    dbgcmd_replyf("extraction_status: %s\n",
        game_extraction_status_get() == EXTRACTION_READY ? "EXTRACTION_READY" : "EXTRACTION_NOT_READY");
}

void debug_command_register_extraction_status(void)
{
    dbgcmd_register_set("extraction_status", handle_set_extraction_status);
    dbgcmd_register_get("extraction_status", handle_get_extraction_status);
}

#endif
