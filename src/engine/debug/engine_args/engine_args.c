#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "engine/debug/engine_args/engine_args.h"

#if DEBUG_BUILD

#include "engine/app/engine_phases/engine_phase.h"
#include "engine/core/logger/logger.h"
#include "engine/debug/debug_commands/debug_command_registry.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define ENGINE_ARG_MAX_REGISTRY 16
#define ENGINE_ARG_MAX_CMDS     64
#define ENGINE_ARG_MAX_VALUE    512

typedef bool (*engine_arg_handler_fn)(const char* value);

typedef struct {
    const char* key;
    engine_arg_handler_fn fn;
} engine_arg_entry_t;

static engine_arg_entry_t s_registry[ENGINE_ARG_MAX_REGISTRY];
static int s_registry_count = 0;

static char s_pending_cmds[ENGINE_ARG_MAX_CMDS][ENGINE_ARG_MAX_VALUE];
static int s_pending_cmd_count = 0;

static bool starts_with_dashdash(const char* s)
{
    return s && s[0] == '-' && s[1] == '-';
}

static void trim_in_place(char* s)
{
    if (!s) return;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t')) {
        s[--n] = '\0';
    }
    size_t start = 0;
    while (s[start] == ' ' || s[start] == '\t') start++;
    if (start > 0) memmove(s, s + start, n - start + 1);
}

static void append_token(char* dst, size_t cap, const char* token)
{
    if (!dst || cap == 0 || !token) return;
    size_t used = strlen(dst);
    if (used > 0 && used + 1 < cap) {
        dst[used++] = ' ';
        dst[used] = '\0';
    }
    if (used + 1 >= cap) return;
    strncat(dst, token, cap - used - 1);
}

static void engine_arg_register(const char* key, engine_arg_handler_fn fn)
{
    if (!key || !*key || !fn) return;
    if (s_registry_count >= ENGINE_ARG_MAX_REGISTRY) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_ERROR, "engine_args: registry full, cannot add --%s", key);
        return;
    }
    s_registry[s_registry_count++] = (engine_arg_entry_t){ .key = key, .fn = fn };
}

static bool handle_cmd_arg(const char* value)
{
    if (s_pending_cmd_count >= ENGINE_ARG_MAX_CMDS) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_args: too many --cmd entries (max=%d)", ENGINE_ARG_MAX_CMDS);
        return false;
    }
    if (!value) value = "";
    strncpy(s_pending_cmds[s_pending_cmd_count], value, ENGINE_ARG_MAX_VALUE - 1);
    s_pending_cmds[s_pending_cmd_count][ENGINE_ARG_MAX_VALUE - 1] = '\0';
    trim_in_place(s_pending_cmds[s_pending_cmd_count]);
    if (s_pending_cmds[s_pending_cmd_count][0] == '\0') {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_args: --cmd ignored (empty value)");
        return false;
    }
    s_pending_cmd_count++;
    return true;
}

#if defined(BACKEND_HEADLESS)
static bool handle_ticks_arg(const char* value)
{
    if (!value || !*value) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_args: --ticks requires integer value");
        return false;
    }
    char* end = NULL;
    long ticks = strtol(value, &end, 10);
    if (end == value || *end != '\0' || ticks <= 0) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_args: --ticks invalid '%s' (expected > 0)", value);
        return false;
    }
    char buf[32];
    snprintf(buf, sizeof(buf), "%ld", ticks);
    setenv("HEADLESS_MAX_TICKS", buf, 1);
    LOGC(LOGCAT(DBG_CMD), LOG_LVL_INFO, "engine_args: set HEADLESS_MAX_TICKS=%s", buf);
    return true;
}

static bool handle_seconds_arg(const char* value)
{
    if (!value || !*value) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_args: --seconds requires numeric value");
        return false;
    }

    char* end = NULL;
    double seconds = strtod(value, &end);
    if (end == value || *end != '\0' || seconds <= 0.0) {
        LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_args: --seconds invalid '%s' (expected > 0)", value);
        return false;
    }

    const double hz = 60.0;
    long ticks = (long)llround(seconds * hz);
    if (ticks <= 0) ticks = 1;

    char buf[32];
    snprintf(buf, sizeof(buf), "%ld", ticks);
    setenv("HEADLESS_MAX_TICKS", buf, 1);
    LOGC(LOGCAT(DBG_CMD), LOG_LVL_INFO,
         "engine_args: --seconds %.3f -> HEADLESS_MAX_TICKS=%s (60Hz)", seconds, buf);
    return true;
}
#endif

static void register_default_args(void)
{
    engine_arg_register("cmd", handle_cmd_arg);
#if defined(BACKEND_HEADLESS)
    engine_arg_register("ticks", handle_ticks_arg);
    engine_arg_register("seconds", handle_seconds_arg);
#endif
}

static void apply_pending_debug_commands(engine_phase_t phase, void* data)
{
    (void)phase;
    (void)data;
    for (int i = 0; i < s_pending_cmd_count; ++i) {
        debug_command(s_pending_cmds[i]);
    }
    s_pending_cmd_count = 0;
}

static void parse_debug_args(int argc, char** argv)
{
    for (int i = 1; i < argc; ++i) {
        const char* arg = argv[i];
        if (!arg) continue;

        const char* key = NULL;
        int value_start = i + 1;
        if (strcmp(arg, "--") == 0) {
            if (i + 1 >= argc) continue;
            key = argv[i + 1];
            value_start = i + 2;
            if (starts_with_dashdash(key)) key += 2;
            if (!key || !*key) continue;
        } else {
            if (!starts_with_dashdash(arg) || strlen(arg) <= 2) continue;
            key = arg + 2;
            value_start = i + 1;
        }

        char value[ENGINE_ARG_MAX_VALUE] = {0};

        int j = value_start;
        while (j < argc && !starts_with_dashdash(argv[j])) {
            append_token(value, sizeof(value), argv[j]);
            ++j;
        }
        trim_in_place(value);

        bool handled = false;
        for (int r = 0; r < s_registry_count; ++r) {
            if (strcmp(s_registry[r].key, key) != 0) continue;
            s_registry[r].fn(value);
            handled = true;
            break;
        }

        if (!handled) {
            LOGC(LOGCAT(DBG_CMD), LOG_LVL_WARN, "engine_args: unknown arg '--%s'", key);
        }

        i = j - 1;
    }
}

void engine_args_init(int argc, char** argv)
{
    s_registry_count = 0;
    s_pending_cmd_count = 0;
    register_default_args();
    parse_debug_args(argc, argv);
    engine_phase_register(ENGINE_PHASE_DEBUG_ARGS, 0, apply_pending_debug_commands, NULL, "engine_args_apply_cmd");
}

#endif
