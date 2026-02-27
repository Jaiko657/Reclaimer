#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#if DEBUG_BUILD

#include "engine/core/input/input_trace.h"
#include "engine/core/input/input.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/core/logger/logger.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INPUT_TRACE_LINE_MAX 4096

static FILE* s_replay_fp;
static FILE* s_record_fp;
static uint64_t s_tick = 0;
static bool s_atexit_registered = false;

static bool is_space(unsigned char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static char* trim_line(char* s)
{
    if (!s) return s;
    while (*s && is_space((unsigned char)*s)) ++s;
    char* end = s + strlen(s);
    while (end > s && is_space((unsigned char)end[-1])) --end;
    *end = '\0';
    return s;
}

static bool token_is_uint64(const char* tok, uint64_t* out)
{
    if (!tok || !*tok) return false;
    char* end = NULL;
    errno = 0;
    unsigned long long v = strtoull(tok, &end, 10);
    if (errno != 0 || end == tok || *end != '\0') return false;
    *out = (uint64_t)v;
    return true;
}

static bool parse_float_token(const char* tok, float* out)
{
    if (!tok || !*tok) return false;
    char* end = NULL;
    errno = 0;
    float v = strtof(tok, &end);
    if (errno != 0 || end == tok || *end != '\0') return false;
    *out = v;
    return true;
}

bool input_trace_open_replay(const char* path)
{
    if (!path || !path[0]) return false;
    if (!s_atexit_registered) {
        atexit(input_trace_shutdown);
        s_atexit_registered = true;
    }
    input_trace_close_replay();
    s_replay_fp = fopen(path, "r");
    if (!s_replay_fp) {
        LOGC(LOGCAT(INPUT), LOG_LVL_ERROR, "input_trace: cannot open replay '%s'", path);
        return false;
    }
    s_tick = 0;
    LOGC(LOGCAT(INPUT), LOG_LVL_INFO, "input_trace: replay started from '%s'", path);
    return true;
}

void input_trace_close_replay(void)
{
    if (s_replay_fp) {
        fclose(s_replay_fp);
        s_replay_fp = NULL;
    }
}

bool input_trace_is_replay_active(void)
{
    return s_replay_fp != NULL;
}

bool input_trace_open_record(const char* path)
{
    if (!path || !path[0]) return false;
    if (!s_atexit_registered) {
        atexit(input_trace_shutdown);
        s_atexit_registered = true;
    }
    input_trace_close_record();
    s_record_fp = fopen(path, "w");
    if (!s_record_fp) {
        LOGC(LOGCAT(INPUT), LOG_LVL_ERROR, "input_trace: cannot open record '%s'", path);
        return false;
    }
    s_tick = 0;
    LOGC(LOGCAT(INPUT), LOG_LVL_INFO, "input_trace: recording started to '%s'", path);
    return true;
}

void input_trace_close_record(void)
{
    if (s_record_fp) {
        fclose(s_record_fp);
        s_record_fp = NULL;
    }
}

bool input_trace_is_record_active(void)
{
    return s_record_fp != NULL;
}

void input_trace_stop_active(void)
{
    bool had_replay = input_trace_is_replay_active();
    bool had_record = input_trace_is_record_active();
    input_trace_close_replay();
    input_trace_close_record();
    if (had_replay || had_record) {
        LOGC(LOGCAT(INPUT), LOG_LVL_INFO, "input_trace: stopped active %s%s session(s)",
             had_replay ? "replay" : "",
             (had_replay && had_record) ? "+record" : (had_record ? "record" : ""));
    }
}

bool input_trace_fill_input_for_tick(input_t* out)
{
    if (!out || !input_trace_is_replay_active()) return false;
    if (!input_trace_read_next_input(out, s_tick)) {
        LOGC(LOGCAT(INPUT), LOG_LVL_INFO, "input_trace: replay EOF — resuming live input");
        input_trace_close_replay();
        input_sync_frame_from_hardware();
        return false;
    }
    return true;
}

static bool parse_trace_line(char* line, input_t* out, uint64_t* out_tick, bool* out_had_tick)
{
    memset(out, 0, sizeof(*out));
    *out_tick = 0;
    *out_had_tick = false;

    line = trim_line(line);
    if (line[0] == '\0' || line[0] == '#') return false;

    char* save = NULL;
    char* tok = strtok_r(line, " \t\r\n", &save);
    if (!tok) return false;

    uint64_t tick = 0;
    if (token_is_uint64(tok, &tick)) {
        *out_had_tick = true;
        *out_tick = tick;
        tok = strtok_r(NULL, " \t\r\n", &save);
    }

    while (tok) {
        if (strcmp(tok, "mx") == 0) {
            tok = strtok_r(NULL, " \t\r\n", &save);
            if (!tok || !parse_float_token(tok, &out->mouse.x)) {
                LOGC(LOGCAT(INPUT), LOG_LVL_WARN, "input_trace: bad mx");
                return false;
            }
        } else if (strcmp(tok, "my") == 0) {
            tok = strtok_r(NULL, " \t\r\n", &save);
            if (!tok || !parse_float_token(tok, &out->mouse.y)) {
                LOGC(LOGCAT(INPUT), LOG_LVL_WARN, "input_trace: bad my");
                return false;
            }
        } else if (strcmp(tok, "mw") == 0) {
            tok = strtok_r(NULL, " \t\r\n", &save);
            if (!tok || !parse_float_token(tok, &out->mouse_wheel)) {
                LOGC(LOGCAT(INPUT), LOG_LVL_WARN, "input_trace: bad mw");
                return false;
            }
        } else if (tok[0] == '-') {
            LOGC(LOGCAT(INPUT), LOG_LVL_WARN, "input_trace: '-' tokens are ignored (use snapshot lines)");
            tok = strtok_r(NULL, " \t\r\n", &save);
            continue;
        } else if (tok[0] == '+') {
            const char* name = tok + 1;
            if (!name[0]) {
                LOGC(LOGCAT(INPUT), LOG_LVL_WARN, "input_trace: empty +action");
                return false;
            }
            input_action act = input_action_from_name(name);
            if (act == INPUT_ACTION_INVALID) {
                LOGC(LOGCAT(INPUT), LOG_LVL_WARN, "input_trace: unknown action '%s'", name);
                return false;
            }
            uint64_t bit = 1ull << (unsigned)act;
            out->down |= bit;
            out->pressed |= bit;
        } else {
            input_action act = input_action_from_name(tok);
            if (act == INPUT_ACTION_INVALID) {
                LOGC(LOGCAT(INPUT), LOG_LVL_WARN, "input_trace: unknown action '%s'", tok);
                return false;
            }
            uint64_t bit = 1ull << (unsigned)act;
            out->down |= bit;
        }
        tok = strtok_r(NULL, " \t\r\n", &save);
    }

    return true;
}

bool input_trace_read_next_input(input_t* out, uint64_t expected_tick)
{
    if (!s_replay_fp || !out) return false;

    char buf[INPUT_TRACE_LINE_MAX];
    while (fgets(buf, sizeof(buf), s_replay_fp)) {
        uint64_t tick = 0;
        bool had_tick = false;
        if (!parse_trace_line(buf, out, &tick, &had_tick)) continue;

        if (had_tick && tick != expected_tick) {
            LOGC(LOGCAT(INPUT), LOG_LVL_WARN,
                 "input_trace: tick mismatch (file=%llu expected=%llu)",
                 (unsigned long long)tick,
                 (unsigned long long)expected_tick);
        }
        return true;
    }

    memset(out, 0, sizeof(*out));
    return false;
}

void input_trace_write_tick(uint64_t tick, const input_t* in)
{
    if (!s_record_fp || !in) return;

    fprintf(s_record_fp, "%llu", (unsigned long long)tick);

    int n = input_action_count();
    for (int a = 0; a < n; ++a) {
        uint64_t bit = 1ull << (unsigned)a;
        if ((in->pressed & bit) != 0) {
            const char* name = input_action_name((input_action)a);
            if (name) fprintf(s_record_fp, " +%s", name);
        } else if ((in->down & bit) != 0) {
            const char* name = input_action_name((input_action)a);
            if (name) fprintf(s_record_fp, " %s", name);
        }
    }

    fprintf(s_record_fp, " mx %.6f my %.6f mw %.6f\n", in->mouse.x, in->mouse.y, in->mouse_wheel);
    fflush(s_record_fp);
}

static void input_trace_tick_advance_and_record(const input_t* in)
{
    if (input_trace_is_record_active()) {
        input_trace_write_tick(s_tick, in);
    }
    ++s_tick;
}

SYSTEMS_ADAPT_INPUT(sys_input_trace_tick_adapt, input_trace_tick_advance_and_record)

void input_trace_shutdown(void)
{
    input_trace_stop_active();
    s_tick = 0;
}

#endif
