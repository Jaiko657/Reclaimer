#include "engine/debug/debug_commands/debug_command_exec_file.h"

#if DEBUG_BUILD

#include "engine/core/logger/logger_debug_api.h"
#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/debug/time_control/time_control.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define EXEC_FILE_MAX_LINES 256
#define EXEC_FILE_LINE_MAX 512

typedef enum {
    EXEC_WAIT_NONE = 0,
    EXEC_WAIT_RUN_TICKS,
    EXEC_WAIT_LOG,
} exec_wait_kind_t;

typedef struct {
    bool active;
    char path[256];
    char lines[EXEC_FILE_MAX_LINES][EXEC_FILE_LINE_MAX];
    int line_count;
    int next_line;
    exec_wait_kind_t wait_kind;
    int wait_line_no;
    uint32_t wait_ticks_remaining;
    char wait_pattern[256];
    // Cursor into the recent-log buffer. wait_log only matches content that
    // arrived after the previous match, so repeated patterns in a sequence
    // require a new log line rather than re-matching an older one.
    size_t wait_log_search_from;
} exec_file_state_t;

static exec_file_state_t s_exec = {0};

static void trim_line(char* s)
{
    if (!s) return;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t')) {
        s[--n] = '\0';
    }

    size_t start = 0;
    while (s[start] && isspace((unsigned char)s[start])) start++;
    if (start > 0) memmove(s, s + start, strlen(s + start) + 1);
}

static void exec_file_reset(void)
{
    memset(&s_exec, 0, sizeof(s_exec));
}

static void exec_file_finish(void)
{
    dbgcmd_replyf("exec_file: completed %d command(s) from '%s'\n",
                  s_exec.line_count, s_exec.path[0] ? s_exec.path : "(memory)");
    exec_file_reset();
}

static bool exec_file_parse_uint(const char* s, unsigned int* out)
{
    if (!s || !out) return false;
    unsigned int value = 0;
    return sscanf(s, "%u", &value) == 1 && value > 0 ? (*out = value, true) : false;
}

static bool exec_file_parse_wait_log(const char* line, char* pattern, size_t pattern_cap, unsigned int* out_ticks)
{
    if (!line || !pattern || pattern_cap == 0 || !out_ticks) return false;

    const char* p = skip_ws(line);
    if (strncmp(p, "wait_log", 8) != 0 || !isspace((unsigned char)p[8])) return false;
    p = skip_ws(p + 8);

    if (*p != '"' && *p != '\'') return false;
    char quote = *p++;
    size_t n = 0;
    while (*p && *p != quote && n + 1 < pattern_cap) {
        pattern[n++] = *p++;
    }
    pattern[n] = '\0';
    if (*p != quote || pattern[0] == '\0') return false;

    p = skip_ws(p + 1);
    return exec_file_parse_uint(p, out_ticks);
}

static bool exec_file_parse_run_ticks(const char* line, unsigned int* out_ticks)
{
    if (!line || !out_ticks) return false;

    const char* p = skip_ws(line);
    if (strncmp(p, "run", 3) != 0 || !isspace((unsigned char)p[3])) return false;
    p = skip_ws(p + 3);
    if (strncmp(p, "engine_run_ticks", 16) != 0 || !isspace((unsigned char)p[16])) return false;
    p = skip_ws(p + 16);
    return exec_file_parse_uint(p, out_ticks);
}

static bool exec_file_is_clear_log(const char* line)
{
    if (!line) return false;
    const char* p = skip_ws(line);
    return strcmp(p, "clear_log") == 0 || strcmp(p, "run clear_log") == 0;
}

static void exec_file_process_until_blocked(void)
{
    while (s_exec.active && s_exec.wait_kind == EXEC_WAIT_NONE && s_exec.next_line < s_exec.line_count) {
        const int line_no = s_exec.next_line + 1;
        const char* line = s_exec.lines[s_exec.next_line++];

        if (exec_file_is_clear_log(line)) {
            logger_debug_recent_clear();
            s_exec.wait_log_search_from = 0;
            continue;
        }

        unsigned int tick_count = 0;
        if (exec_file_parse_run_ticks(line, &tick_count)) {
            debug_command(line);
            s_exec.wait_kind = EXEC_WAIT_RUN_TICKS;
            s_exec.wait_line_no = line_no;
            return;
        }

        if (exec_file_parse_wait_log(line, s_exec.wait_pattern, sizeof(s_exec.wait_pattern), &tick_count)) {
            if (logger_debug_recent_contains_after(s_exec.wait_pattern, &s_exec.wait_log_search_from)) {
                continue;
            }
            s_exec.wait_kind = EXEC_WAIT_LOG;
            s_exec.wait_line_no = line_no;
            s_exec.wait_ticks_remaining = tick_count;
            return;
        }

        debug_command(line);
    }

    if (s_exec.active && s_exec.wait_kind == EXEC_WAIT_NONE && s_exec.next_line >= s_exec.line_count) {
        exec_file_finish();
    }
}

static void handle_run_exec_file(const char* args)
{
    char path[256] = {0};
    if (!args) {
        dbgcmd_replyf("usage: run exec_file <path>\n");
        return;
    }

    const char* p = args;
    while (*p && isspace((unsigned char)*p)) p++;
    if (*p == '\0') {
        dbgcmd_replyf("usage: run exec_file <path>\n");
        return;
    }

    if (*p == '"' || *p == '\'') {
        char quote = *p++;
        size_t n = 0;
        while (*p && *p != quote && n + 1 < sizeof(path)) {
            path[n++] = *p++;
        }
        path[n] = '\0';
    } else {
        size_t n = 0;
        while (*p && !isspace((unsigned char)*p) && n + 1 < sizeof(path)) {
            path[n++] = *p++;
        }
        path[n] = '\0';
    }

    if (path[0] == '\0') {
        dbgcmd_replyf("usage: run exec_file <path>\n");
        return;
    }

    FILE* f = fopen(path, "r");
    if (!f) {
        dbgcmd_replyf("exec_file: failed to open '%s'\n", path);
        return;
    }

    exec_file_reset();
    snprintf(s_exec.path, sizeof(s_exec.path), "%s", path);
    s_exec.active = true;

    char line[EXEC_FILE_LINE_MAX];
    while (fgets(line, sizeof(line), f)) {
        trim_line(line);
        if (line[0] == '\0' || line[0] == '#') continue;
        if (s_exec.line_count >= EXEC_FILE_MAX_LINES) {
            fclose(f);
            dbgcmd_replyf("exec_file: too many commands in '%s' (max %d)\n", path, EXEC_FILE_MAX_LINES);
            exec_file_reset();
            return;
        }
        snprintf(s_exec.lines[s_exec.line_count], EXEC_FILE_LINE_MAX, "%s", line);
        s_exec.line_count++;
    }

    fclose(f);
    dbgcmd_replyf("exec_file: loaded %d command(s) from '%s'\n", s_exec.line_count, path);
    exec_file_process_until_blocked();
}

void debug_exec_file_on_frame(void)
{
    if (!s_exec.active) return;

    if (s_exec.wait_kind == EXEC_WAIT_RUN_TICKS && engine_debug_time_get_run_ticks_remaining() == 0) {
        s_exec.wait_kind = EXEC_WAIT_NONE;
    } else if (s_exec.wait_kind == EXEC_WAIT_LOG &&
               logger_debug_recent_contains_after(s_exec.wait_pattern, &s_exec.wait_log_search_from)) {
        s_exec.wait_kind = EXEC_WAIT_NONE;
        s_exec.wait_pattern[0] = '\0';
        s_exec.wait_ticks_remaining = 0;
    }

    if (s_exec.wait_kind == EXEC_WAIT_NONE) {
        exec_file_process_until_blocked();
    }
}

void debug_exec_file_on_tick(void)
{
    if (!s_exec.active || s_exec.wait_kind != EXEC_WAIT_LOG) return;

    if (logger_debug_recent_contains_after(s_exec.wait_pattern, &s_exec.wait_log_search_from)) {
        s_exec.wait_kind = EXEC_WAIT_NONE;
        s_exec.wait_pattern[0] = '\0';
        s_exec.wait_ticks_remaining = 0;
        return;
    }

    if (s_exec.wait_ticks_remaining > 0) {
        s_exec.wait_ticks_remaining--;
    }

    if (s_exec.wait_ticks_remaining == 0) {
        dbgcmd_replyf("exec_file: wait_log timed out at line %d in '%s' for \"%s\"\n",
                      s_exec.wait_line_no,
                      s_exec.path[0] ? s_exec.path : "(memory)",
                      s_exec.wait_pattern);
        exec_file_reset();
    }
}

void debug_command_register_exec_file(void)
{
    dbgcmd_register_run("exec_file", handle_run_exec_file);
}

#endif
