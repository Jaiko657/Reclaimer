#include "game/ai/ai_debug.h"

#if DEBUG_BUILD

#include "game/ecs/ecs_game.h"
#include "engine/core/logger/logger.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static uint32_t g_ai_debug_log_mask;

static bool ai_debug_enabled(ai_log_flags_t category)
{
    /* Fallback to old toggle for backwards compatibility */
    if (ai_debug_get_logging()) return true;
    return (g_ai_debug_log_mask & (uint32_t)category) != 0u;
}

void ai_debug_set_logging_mask(uint32_t mask)
{
    g_ai_debug_log_mask = mask & AI_LOG_ALL;
}

uint32_t ai_debug_get_logging_mask(void)
{
    return g_ai_debug_log_mask;
}

void ai_debug_set_category(ai_log_flags_t category, bool enabled)
{
    if (enabled) {
        g_ai_debug_log_mask |= (uint32_t)category;
    } else {
        g_ai_debug_log_mask &= ~((uint32_t)category);
    }
    g_ai_debug_log_mask &= AI_LOG_ALL;
}

bool ai_debug_get_category(ai_log_flags_t category)
{
    return (g_ai_debug_log_mask & (uint32_t)category) != 0u;
}

void ai_debug_logf(ai_log_flags_t category, const char* fmt, ...)
{
    if (!ai_debug_enabled(category)) return;

    log_cat_t log_category = LOGCAT(AI);
    switch (category) {
        case AI_LOG_FACT_CHANGES:
            log_category = LOGCAT(AI_FACTS);
            break;
        case AI_LOG_TRANSITION:
            log_category = LOGCAT(AI_FSM);
            break;
        case AI_LOG_INTERRUPT:
            log_category = LOGCAT(AI_INTERRUPT);
            break;
        case AI_LOG_TASK:
            log_category = LOGCAT(AI_TASK);
            break;
        case AI_LOG_POLICY:
            log_category = LOGCAT(AI_POLICY);
            break;
        default:
            break;
    }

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
    LOGC(log_category, LOG_LVL_DEBUG, "%s", msg_buf);
}

#endif
