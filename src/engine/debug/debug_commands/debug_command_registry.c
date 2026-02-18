#if DEBUG_BUILD

#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/core/logger/logger.h"
#include "engine/services/name_entity_map/name_entity_map.h"
#include "engine/ecs/ecs_core.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define CMD_REGISTRY_MAX 64

typedef struct { const char* name; dbgcmd_set_fn fn; } set_entry_t;
typedef struct { const char* name; dbgcmd_get_fn fn; } get_entry_t;
typedef struct { const char* name; dbgcmd_run_fn fn; } run_entry_t;

static set_entry_t s_set_reg[CMD_REGISTRY_MAX];
static get_entry_t s_get_reg[CMD_REGISTRY_MAX];
static run_entry_t s_run_reg[CMD_REGISTRY_MAX];

static int s_set_count = 0;
static int s_get_count = 0;
static int s_run_count = 0;

void dbgcmd_register_set(const char* name, dbgcmd_set_fn fn)
{
    if (s_set_count >= CMD_REGISTRY_MAX) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_FATAL, "debug_commands: set registry overflow (max %d)", CMD_REGISTRY_MAX);
        abort();
    }
    s_set_reg[s_set_count++] = (set_entry_t){ name, fn };
}

void dbgcmd_register_get(const char* name, dbgcmd_get_fn fn)
{
    if (s_get_count >= CMD_REGISTRY_MAX) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_FATAL, "debug_commands: get registry overflow (max %d)", CMD_REGISTRY_MAX);
        abort();
    }
    s_get_reg[s_get_count++] = (get_entry_t){ name, fn };
}

void dbgcmd_register_run(const char* name, dbgcmd_run_fn fn)
{
    if (s_run_count >= CMD_REGISTRY_MAX) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_FATAL, "debug_commands: run registry overflow (max %d)", CMD_REGISTRY_MAX);
        abort();
    }
    s_run_reg[s_run_count++] = (run_entry_t){ name, fn };
}

void debug_command(const char* cmd)
{
    if (!cmd || !*cmd) return;

    char verb[16]   = {0};
    char target[64] = {0};
    char args[256]  = {0};

    int n = sscanf(cmd, "%15s %63s %255[^\n]", verb, target, args);
    if (n < 2) return;

    if (strcmp(verb, "help") == 0) {
        if (strcmp(target, "set") == 0) {
            dbgcmd_replyf("Registered 'set' commands:\n");
            for (int i = 0; i < s_set_count; ++i) dbgcmd_replyf("  %s\n", s_set_reg[i].name);
        } else if (strcmp(target, "get") == 0) {
            dbgcmd_replyf("Registered 'get' commands:\n");
            for (int i = 0; i < s_get_count; ++i) dbgcmd_replyf("  %s\n", s_get_reg[i].name);
        } else if (strcmp(target, "run") == 0) {
            dbgcmd_replyf("Registered 'run' commands:\n");
            for (int i = 0; i < s_run_count; ++i) dbgcmd_replyf("  %s\n", s_run_reg[i].name);
        } else {
            dbgcmd_replyf("Debug command verbs: set, get, run, help\n");
            dbgcmd_replyf("Usage: help <verb>\n");
        }
        return;

    } else if (strcmp(verb, "set") == 0) {
        for (int i = 0; i < s_set_count; ++i) {
            if (strcmp(s_set_reg[i].name, target) == 0) {
                s_set_reg[i].fn(args);
                return;
            }
        }
        dbgcmd_replyf("Unknown set command: %s\n", target);

    } else if (strcmp(verb, "get") == 0) {
        for (int i = 0; i < s_get_count; ++i) {
            if (strcmp(s_get_reg[i].name, target) == 0) {
                s_get_reg[i].fn(args);
                return;
            }
        }
        dbgcmd_replyf("Unknown get command: %s\n", target);

    } else if (strcmp(verb, "run") == 0) {
        for (int i = 0; i < s_run_count; ++i) {
            if (strcmp(s_run_reg[i].name, target) == 0) {
                s_run_reg[i].fn(args);
                return;
            }
        }
        dbgcmd_replyf("Unknown run command: %s\n", target);

    } else {
        dbgcmd_replyf("Unknown verb: %s (try 'help')\n", verb);
    }
}

void dbgcmd_replyf(const char* fmt, ...)
{
    if (!fmt) return;
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
}


const char* skip_ws(const char* s)
{
    if (!s) return NULL;
    while (*s == ' ' || *s == '\t') s++;
    return s;
}

// Parses either "<idx> <gen>" or "<name>" from *args and advances it to the next token.
bool get_handle(const char** args, ecs_entity_t* out_handle)
{
    if (!args || !*args || !out_handle) return false;

    const char* p = skip_ws(*args);
    if (!p || *p == '\0') return false;

    char token[64] = {0};
    int token_n = 0;
    if (sscanf(p, "%63s%n", token, &token_n) != 1 || token_n <= 0) return false;

    ecs_entity_t by_name = ecs_null();
    if (name_entity_map_get(token, &by_name) && ecs_alive_handle(by_name)) {
        *out_handle = by_name;
        *args = skip_ws(p + token_n);
        return true;
    }

    unsigned int idx = 0, gen = 0;
    int pair_n = 0;
    if (sscanf(p, "%u %u%n", &idx, &gen, &pair_n) != 2 || pair_n <= 0) return false;

    ecs_entity_t by_pair = { .idx = idx, .gen = gen };
    if (!ecs_alive_handle(by_pair)) return false;

    *out_handle = by_pair;
    *args = skip_ws(p + pair_n);
    return true;
}
#endif
