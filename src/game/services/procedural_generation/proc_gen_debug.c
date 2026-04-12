#include "proc_gen_debug.h"

#if DEBUG_BUILD

#include "engine/core/logger/logger.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static uint32_t g_proc_gen_log_mask = 0u;

void proc_gen_log_set_mask(uint32_t mask)
{
    g_proc_gen_log_mask = mask & PROC_GEN_LOG_ALL;
}

uint32_t proc_gen_log_get_mask(void)
{
    return g_proc_gen_log_mask;
}

bool proc_gen_log_get_category(proc_gen_log_flags_t category)
{
    return (g_proc_gen_log_mask & (uint32_t)category) != 0u;
}

void proc_gen_log_set_category(proc_gen_log_flags_t category, bool enabled)
{
    if (enabled) {
        g_proc_gen_log_mask |= (uint32_t)category;
    } else {
        g_proc_gen_log_mask &= ~((uint32_t)category);
    }
    g_proc_gen_log_mask &= PROC_GEN_LOG_ALL;
}

void proc_gen_logf(proc_gen_log_flags_t category, const char* fmt, ...)
{
    if (!proc_gen_log_get_category(category)) return;

    char msg_buf[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(msg_buf, sizeof(msg_buf), fmt, args);
    va_end(args);
    msg_buf[sizeof(msg_buf) - 1] = '\0';

    size_t n = strlen(msg_buf);
    if (n > 0 && msg_buf[n - 1] == '\n') {
        msg_buf[n - 1] = '\0';
    }

    LOGC(LOGCAT(PROC_GEN), LOG_LVL_DEBUG, "%s", msg_buf);
}

#endif
