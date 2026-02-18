#if DEBUG_BUILD

#include "engine/core/logger/logger.h"
#include "engine/debug/debug_commands/debug_command_registry.h"
#include <stdio.h>
#include <strings.h>

static log_level_t level_from_string(const char* s)
{
    if (!s) return LOG_LVL_INFO;
    if (strcasecmp(s, "trace") == 0) return LOG_LVL_TRACE;
    if (strcasecmp(s, "debug") == 0) return LOG_LVL_DEBUG;
    if (strcasecmp(s, "info")  == 0) return LOG_LVL_INFO;
    if (strcasecmp(s, "warn")  == 0) return LOG_LVL_WARN;
    if (strcasecmp(s, "error") == 0) return LOG_LVL_ERROR;
    if (strcasecmp(s, "fatal") == 0) return LOG_LVL_FATAL;
    return LOG_LVL_INFO;
}

static void handle_set_log_level(const char* args)
{
    char buf[16] = {0};
    if (sscanf(args, "%15s", buf) != 1) return;
    log_level_t lvl = level_from_string(buf);
    log_set_min_level(lvl);
}

static void handle_get_log_level(const char* args)
{
    (void)args;
    dbgcmd_replyf("log_level is runtime-configurable; current min cannot be queried directly\n");
}

void debug_command_register_logger(void)
{
    dbgcmd_register_set("log_level", handle_set_log_level);
    dbgcmd_register_get("log_level", handle_get_log_level);
}
#endif

