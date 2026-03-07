#if DEBUG_BUILD

#include "engine/core/logger/logger.h"
#include "engine/core/logger/logger_debug_api.h"
#include "engine/debug/debug_commands/debug_command_registry.h"

#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include <string.h>

#define LOGGER_DEBUG_RECENT_CAP 32768

static char s_recent_log[LOGGER_DEBUG_RECENT_CAP];
static size_t s_recent_log_len = 0;

static void logger_debug_recent_append(log_level_t lvl, const log_cat_t* cat, const char* msg)
{
    (void)lvl;
    (void)cat;
    if (!msg || msg[0] == '\0') return;

    size_t msg_len = strlen(msg);
    if (msg_len + 1 >= LOGGER_DEBUG_RECENT_CAP) {
        msg += (msg_len + 1) - LOGGER_DEBUG_RECENT_CAP;
        msg_len = strlen(msg);
    }

    if (s_recent_log_len + msg_len + 1 >= LOGGER_DEBUG_RECENT_CAP) {
        size_t drop = (s_recent_log_len + msg_len + 1) - LOGGER_DEBUG_RECENT_CAP;
        if (drop > s_recent_log_len) drop = s_recent_log_len;
        memmove(s_recent_log, s_recent_log + drop, s_recent_log_len - drop);
        s_recent_log_len -= drop;
        s_recent_log[s_recent_log_len] = '\0';
    }

    memcpy(s_recent_log + s_recent_log_len, msg, msg_len);
    s_recent_log_len += msg_len;
    s_recent_log[s_recent_log_len++] = '\n';
    s_recent_log[s_recent_log_len] = '\0';
}

static const char* level_to_string(log_level_t lvl)
{
    switch (lvl) {
        case LOG_LVL_TRACE: return "trace";
        case LOG_LVL_DEBUG: return "debug";
        case LOG_LVL_INFO:  return "info";
        case LOG_LVL_WARN:  return "warn";
        case LOG_LVL_ERROR: return "error";
        case LOG_LVL_FATAL: return "fatal";
        default:            return "info";
    }
}

static bool try_parse_level(const char* s, log_level_t* out)
{
    if (!s || !out) return false;
    if (strcasecmp(s, "trace") == 0) { *out = LOG_LVL_TRACE; return true; }
    if (strcasecmp(s, "debug") == 0) { *out = LOG_LVL_DEBUG; return true; }
    if (strcasecmp(s, "info")  == 0) { *out = LOG_LVL_INFO;  return true; }
    if (strcasecmp(s, "warn")  == 0) { *out = LOG_LVL_WARN;  return true; }
    if (strcasecmp(s, "error") == 0) { *out = LOG_LVL_ERROR; return true; }
    if (strcasecmp(s, "fatal") == 0) { *out = LOG_LVL_FATAL; return true; }

    char* end = NULL;
    long v = strtol(s, &end, 10);
    if (!end || *end != '\0') return false;
    if (v < LOG_LVL_TRACE || v > LOG_LVL_FATAL) return false;
    *out = (log_level_t)v;
    return true;
}

static bool is_clear_word(const char* s)
{
    if (!s) return false;
    return strcasecmp(s, "clear") == 0
        || strcasecmp(s, "none") == 0
        || strcasecmp(s, "off") == 0;
}

static void set_err(char* err, size_t err_cap, const char* msg)
{
    if (!err || err_cap == 0 || !msg) return;
    snprintf(err, err_cap, "%s", msg);
}

bool logger_debug_apply_log_level_arg(const char* value, char* err, size_t err_cap)
{
    char buf[16] = {0};
    if (!value || sscanf(value, "%15s", buf) != 1) {
        set_err(err, err_cap, "usage: <trace|debug|info|warn|error|fatal|0-5>");
        return false;
    }

    log_level_t lvl = LOG_LVL_INFO;
    if (!try_parse_level(buf, &lvl)) {
        if (err && err_cap > 0) {
            snprintf(err, err_cap,
                     "invalid log level '%s' (expected trace/debug/info/warn/error/fatal or 0-5)", buf);
        }
        return false;
    }

    log_set_min_level(lvl);
    return true;
}

bool logger_debug_apply_log_cat_allow_arg(const char* value, char* err, size_t err_cap)
{
    if (!value) {
        set_err(err, err_cap, "usage: <CAT1,CAT2,...|clear>");
        return false;
    }
    if (is_clear_word(value)) {
        log_clear_category_allow();
        return true;
    }
    if (!log_set_category_allow_csv(value)) {
        set_err(err, err_cap, "invalid allow list (max 64 categories, each < 32 chars)");
        return false;
    }
    return true;
}

bool logger_debug_apply_log_cat_deny_arg(const char* value, char* err, size_t err_cap)
{
    if (!value) {
        set_err(err, err_cap, "usage: <CAT1,CAT2,...|clear>");
        return false;
    }
    if (is_clear_word(value)) {
        log_clear_category_deny();
        return true;
    }
    if (!log_set_category_deny_csv(value)) {
        set_err(err, err_cap, "invalid deny list (max 64 categories, each < 32 chars)");
        return false;
    }
    return true;
}

void logger_debug_clear_log_cat_filters_arg(void)
{
    log_clear_category_filters();
}

void logger_debug_recent_clear(void)
{
    s_recent_log_len = 0;
    s_recent_log[0] = '\0';
}

bool logger_debug_recent_contains(const char* pattern)
{
    if (!pattern || pattern[0] == '\0') return false;
    return strstr(s_recent_log, pattern) != NULL;
}

bool logger_debug_recent_contains_after(const char* pattern, size_t* inout_pos)
{
    if (!pattern || pattern[0] == '\0' || !inout_pos) return false;
    size_t from = *inout_pos;
    if (from > s_recent_log_len) from = 0;  // clamp if buffer was evicted/cleared
    const char* found = strstr(s_recent_log + from, pattern);
    if (!found) return false;
    *inout_pos = (size_t)(found - s_recent_log) + strlen(pattern);
    return true;
}

static void print_log_cat_filters(void)
{
    char allow[512] = {0};
    char deny[512] = {0};
    log_get_category_allow_csv(allow, sizeof(allow));
    log_get_category_deny_csv(deny, sizeof(deny));
    dbgcmd_replyf("log_cat_allow=%s\n", allow[0] ? allow : "(none)");
    dbgcmd_replyf("log_cat_deny=%s\n", deny[0] ? deny : "(none)");
}

static void handle_set_log_level(const char* args)
{
    char err[256] = {0};
    if (!logger_debug_apply_log_level_arg(args, err, sizeof(err))) {
        if (err[0]) dbgcmd_replyf("%s\n", err);
        dbgcmd_replyf("usage: set log_level <trace|debug|info|warn|error|fatal|0-5>\n");
        return;
    }

    const log_level_t lvl = log_get_min_level();
    dbgcmd_replyf("log_level set to %s (%d)\n", level_to_string(lvl), (int)lvl);
}

static void handle_get_log_level(const char* args)
{
    (void)args;
    const log_level_t lvl = log_get_min_level();
    dbgcmd_replyf("log_level=%s (%d)\n", level_to_string(lvl), (int)lvl);
}

static void handle_set_log_cat_allow(const char* args)
{
    char buf[512] = {0};
    if (!args || sscanf(args, "%511[^\n]", buf) != 1) {
        dbgcmd_replyf("usage: set log_cat_allow <CAT1,CAT2,...|clear>\n");
        return;
    }

    char err[256] = {0};
    if (!logger_debug_apply_log_cat_allow_arg(buf, err, sizeof(err))) {
        dbgcmd_replyf("%s\n", err[0] ? err : "invalid allow list");
        return;
    }
    print_log_cat_filters();
}

static void handle_set_log_cat_deny(const char* args)
{
    char buf[512] = {0};
    if (!args || sscanf(args, "%511[^\n]", buf) != 1) {
        dbgcmd_replyf("usage: set log_cat_deny <CAT1,CAT2,...|clear>\n");
        return;
    }

    char err[256] = {0};
    if (!logger_debug_apply_log_cat_deny_arg(buf, err, sizeof(err))) {
        dbgcmd_replyf("%s\n", err[0] ? err : "invalid deny list");
        return;
    }
    print_log_cat_filters();
}

static void handle_set_log_cat_filter(const char* args)
{
    char word[32] = {0};
    if (!args || sscanf(args, "%31s", word) != 1 || !is_clear_word(word)) {
        dbgcmd_replyf("usage: set log_cat_filter clear\n");
        return;
    }
    logger_debug_clear_log_cat_filters_arg();
    print_log_cat_filters();
}

static void handle_get_log_cat_allow(const char* args)
{
    (void)args;
    char allow[512] = {0};
    log_get_category_allow_csv(allow, sizeof(allow));
    dbgcmd_replyf("log_cat_allow=%s\n", allow[0] ? allow : "(none)");
}

static void handle_get_log_cat_deny(const char* args)
{
    (void)args;
    char deny[512] = {0};
    log_get_category_deny_csv(deny, sizeof(deny));
    dbgcmd_replyf("log_cat_deny=%s\n", deny[0] ? deny : "(none)");
}

static void handle_get_log_cat_filter(const char* args)
{
    (void)args;
    print_log_cat_filters();
}

void debug_command_register_logger(void)
{
    log_set_debug_tap(logger_debug_recent_append);
    dbgcmd_register_set("log_level", handle_set_log_level);
    dbgcmd_register_get("log_level", handle_get_log_level);
    dbgcmd_register_set("debug_level", handle_set_log_level);
    dbgcmd_register_get("debug_level", handle_get_log_level);
    dbgcmd_register_set("log_cat_allow", handle_set_log_cat_allow);
    dbgcmd_register_get("log_cat_allow", handle_get_log_cat_allow);
    dbgcmd_register_set("log_cat_deny", handle_set_log_cat_deny);
    dbgcmd_register_get("log_cat_deny", handle_get_log_cat_deny);
    dbgcmd_register_set("log_cat_filter", handle_set_log_cat_filter);
    dbgcmd_register_get("log_cat_filter", handle_get_log_cat_filter);
}

#endif
