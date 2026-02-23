#include "engine/core/backend/backend_init.h"
#include "engine/core/logger/logger.h"

#include "raylib.h"

#include <stdbool.h>
#include <stdarg.h>
#include <stdio.h>

static bool g_in_raylib_trace_callback = false;

static log_level_t map_raylib_log_level(int raylib_level)
{
    switch (raylib_level) {
        case LOG_TRACE:   return LOG_LVL_TRACE;
        case LOG_DEBUG:   return LOG_LVL_DEBUG;
        case LOG_INFO:    return LOG_LVL_INFO;
        case LOG_WARNING: return LOG_LVL_WARN;
        case LOG_ERROR:   return LOG_LVL_ERROR;
        case LOG_FATAL:   return LOG_LVL_FATAL;
        case LOG_ALL:     return LOG_LVL_TRACE;
        case LOG_NONE:    return LOG_LVL_TRACE;
        default:          return LOG_LVL_INFO;
    }
}

static void raylib_trace_to_logger(int logLevel, const char* text, va_list args)
{
    if (g_in_raylib_trace_callback) return;

    char msg[1024] = {0};
    vsnprintf(msg, sizeof(msg), text ? text : "", args);

    g_in_raylib_trace_callback = true;
    LOGC(LOGCAT_BACKEND, map_raylib_log_level(logLevel), "%s", msg);
    g_in_raylib_trace_callback = false;
}

void init_backend(void)
{
    SetTraceLogCallback(raylib_trace_to_logger);
}
