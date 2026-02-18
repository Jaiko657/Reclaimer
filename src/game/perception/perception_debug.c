#include "game/perception/perception_debug.h"

#if DEBUG_BUILD

#include "game/ecs/ecs_game.h"
#include "engine/core/logger/logger.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static uint32_t g_perception_debug_log_mask;

static bool perception_debug_enabled(perception_log_flags_t category)
{
    if (ai_debug_get_logging()) return true;
    return (g_perception_debug_log_mask & (uint32_t)category) != 0u;
}

void perception_debug_set_logging_mask(uint32_t mask)
{
    g_perception_debug_log_mask = mask & PERCEPTION_LOG_ALL;
}

uint32_t perception_debug_get_logging_mask(void)
{
    return g_perception_debug_log_mask;
}

void perception_debug_set_category(perception_log_flags_t category, bool enabled)
{
    if (enabled) {
        g_perception_debug_log_mask |= (uint32_t)category;
    } else {
        g_perception_debug_log_mask &= ~((uint32_t)category);
    }
    g_perception_debug_log_mask &= PERCEPTION_LOG_ALL;
}

bool perception_debug_get_category(perception_log_flags_t category)
{
    return (g_perception_debug_log_mask & (uint32_t)category) != 0u;
}

void perception_debug_logf(perception_log_flags_t category, const char* fmt, ...)
{
    if (!perception_debug_enabled(category)) return;

    log_cat_t log_category = LOGCAT(PERCEPTION);
    switch (category) {
        case PERCEPTION_LOG_HEARING_QUEUE:
            log_category = LOGCAT(PERCEPTION_HEARING);
            break;
        case PERCEPTION_LOG_SIGHT_EMIT:
            log_category = LOGCAT(PERCEPTION_SIGHT);
            break;
        case PERCEPTION_LOG_INBOX:
            log_category = LOGCAT(PERCEPTION_INBOX);
            break;
        case PERCEPTION_LOG_PROCESS:
            log_category = LOGCAT(PERCEPTION_PROCESS);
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
