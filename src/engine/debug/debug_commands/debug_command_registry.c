#if DEBUG_BUILD

#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/core/logger/logger.h"
#include "engine/services/name_entity_map/name_entity_map.h"
#include "engine/ecs/core/ecs_core.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define CMD_REGISTRY_MAX 128
#define CMD_HISTORY_MAX 512

typedef struct { const char* name; dbgcmd_set_fn fn; } set_entry_t;
typedef struct { const char* name; dbgcmd_get_fn fn; } get_entry_t;
typedef struct { const char* name; dbgcmd_run_fn fn; } run_entry_t;

static set_entry_t s_set_reg[CMD_REGISTRY_MAX];
static get_entry_t s_get_reg[CMD_REGISTRY_MAX];
static run_entry_t s_run_reg[CMD_REGISTRY_MAX];

static int s_set_count = 0;
static int s_get_count = 0;
static int s_run_count = 0;
static char s_last_expanded_cmd[CMD_HISTORY_MAX] = {0};

static bool dbgcmd_is_repeat_token(const char* token)
{
    if (!token || !*token) return false;
    for (const char* p = token; *p; ++p) {
        if (*p != '\'') return false;
    }
    return true;
}

static int dbgcmd_copy_token(char* dst, size_t dst_size, const char* src)
{
    if (!dst || dst_size == 0 || !src || *src == '\0') return 0;
    size_t i = 0;
    while (src[i] && src[i] != ' ' && src[i] != '\t') {
        if (i + 1 < dst_size) {
            dst[i] = src[i];
        }
        i++;
    }
    if (i == 0) return 0;
    if (dst_size > 0) {
        size_t end = (i < dst_size - 1) ? i : (dst_size - 1);
        dst[end] = '\0';
    }
    return (int)i;
}

static bool dbgcmd_prefix_tokens(const char* src, int token_count, char* out, size_t out_sz)
{
    if (!src || !out || out_sz == 0 || token_count <= 0) return false;
    out[0] = '\0';

    const char* p = skip_ws(src);
    for (int i = 0; i < token_count; ++i) {
        char token[CMD_HISTORY_MAX];
        int consumed = dbgcmd_copy_token(token, sizeof(token), p);
        if (consumed <= 0) return false;

        size_t len = strlen(out);
        size_t token_len = strlen(token);
        if (len + token_len + (i > 0 ? 1 : 0) + 1 > out_sz) return false;
        if (i > 0) strcat(out, " ");
        strcat(out, token);
        p = skip_ws(p + consumed);
    }

    return true;
}

static bool dbgcmd_expand_history_command(const char* cmd, char* out, size_t out_sz)
{
    if (!cmd || !out || out_sz == 0) return false;

    const char* p = skip_ws(cmd);
    if (!p || *p == '\0') return false;

    if (*p == '"') {
        const char* after = skip_ws(p + 1);
        if (*after != '\0') {
            dbgcmd_replyf("repeat command '\"' does not take extra arguments\n");
            return false;
        }
        if (!s_last_expanded_cmd[0]) {
            dbgcmd_replyf("No previous command to repeat\n");
            return false;
        }
        snprintf(out, out_sz, "%s", s_last_expanded_cmd);
        return true;
    }

    int repeat_token_count = 0;
    const char* rest = p;
    while (true) {
        char token[CMD_HISTORY_MAX];
        int consumed = dbgcmd_copy_token(token, sizeof(token), rest);
        if (consumed <= 0 || !dbgcmd_is_repeat_token(token)) break;
        repeat_token_count += (int)strlen(token);
        rest = skip_ws(rest + consumed);
    }

    if (repeat_token_count == 0) {
        snprintf(out, out_sz, "%s", cmd);
        return true;
    }

    if (!s_last_expanded_cmd[0]) {
        dbgcmd_replyf("No previous command to repeat\n");
        return false;
    }

    char prefix[CMD_HISTORY_MAX];
    if (!dbgcmd_prefix_tokens(s_last_expanded_cmd, repeat_token_count, prefix, sizeof(prefix))) {
        dbgcmd_replyf("Not enough tokens in previous command for repeat shorthand\n");
        return false;
    }

    if (rest && *rest) {
        snprintf(out, out_sz, "%s %s", prefix, rest);
    } else {
        snprintf(out, out_sz, "%s", prefix);
    }
    return true;
}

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

    char expanded[CMD_HISTORY_MAX];
    if (!dbgcmd_expand_history_command(cmd, expanded, sizeof(expanded))) return;

    char verb[16]   = {0};
    char target[64] = {0};
    char args[256]  = {0};

    int n = sscanf(expanded, "%15s %63s %255[^\n]", verb, target, args);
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
        snprintf(s_last_expanded_cmd, sizeof(s_last_expanded_cmd), "%s", expanded);
        return;

    } else if (strcmp(verb, "set") == 0) {
        for (int i = 0; i < s_set_count; ++i) {
            if (strcmp(s_set_reg[i].name, target) == 0) {
                s_set_reg[i].fn(args);
                snprintf(s_last_expanded_cmd, sizeof(s_last_expanded_cmd), "%s", expanded);
                return;
            }
        }
        dbgcmd_replyf("Unknown set command: %s\n", target);

    } else if (strcmp(verb, "get") == 0) {
        for (int i = 0; i < s_get_count; ++i) {
            if (strcmp(s_get_reg[i].name, target) == 0) {
                s_get_reg[i].fn(args);
                snprintf(s_last_expanded_cmd, sizeof(s_last_expanded_cmd), "%s", expanded);
                return;
            }
        }
        dbgcmd_replyf("Unknown get command: %s\n", target);

    } else if (strcmp(verb, "run") == 0) {
        for (int i = 0; i < s_run_count; ++i) {
            if (strcmp(s_run_reg[i].name, target) == 0) {
                s_run_reg[i].fn(args);
                snprintf(s_last_expanded_cmd, sizeof(s_last_expanded_cmd), "%s", expanded);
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
