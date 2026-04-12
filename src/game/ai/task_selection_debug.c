#include "game/ai/task_selection_debug.h"

#if DEBUG_BUILD

#include "engine/core/logger/logger.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static uint32_t g_task_selection_log_mask = 0u;

const char* task_selection_task_name(ai_task_type_t task)
{
    switch (task) {
        case AI_TASK_NONE:           return "NONE";
        case AI_TASK_PATROL:         return "PATROL";
        case AI_TASK_DRONE_SPOT:     return "DRONE_SPOT";
        case AI_TASK_DRONE_RADIO:    return "DRONE_RADIO";
        case AI_TASK_DRONE_WAIT:     return "DRONE_WAIT";
        case AI_TASK_DRONE_RETURN:   return "DRONE_RETURN";
        case AI_TASK_THIEF_PATROL:   return "THIEF_PATROL";
        case AI_TASK_GO_TO_NOISE:    return "GO_TO_NOISE";
        case AI_TASK_INVESTIGATE_NOISE: return "INVESTIGATE_NOISE";
        case AI_TASK_SPOT_TARDAS:       return "SPOT_TARDAS";
        case AI_TASK_APPROACH_TARDAS:   return "APPROACH_TARDAS";
        case AI_TASK_STEAL:             return "STEAL";
        case AI_TASK_RUNAWAY:           return "RUNAWAY";
        case AI_TASK_THIEF_HIDEOUT_WAIT:return "THIEF_HIDEOUT_WAIT";
        case AI_TASK_MECH_SLEEP:        return "MECH_SLEEP";
        case AI_TASK_MECH_GO_TO_REPORT: return "MECH_GO_TO_REPORT";
        case AI_TASK_MECH_SEARCH_REPORT:return "MECH_SEARCH_REPORT";
        case AI_TASK_MECH_ENGAGING:     return "MECH_ENGAGING";
        case AI_TASK_MECH_RETURN_HOME:  return "MECH_RETURN_HOME";
        case AI_TASK_GUARD_ENGAGING:    return "GUARD_ENGAGING";
        default:                     return "UNKNOWN";
    }
}

void task_selection_log_set_mask(uint32_t mask)
{
    g_task_selection_log_mask = mask & TASK_SELECTION_LOG_ALL;
}

uint32_t task_selection_log_get_mask(void)
{
    return g_task_selection_log_mask;
}

bool task_selection_log_get_category(task_selection_log_flags_t category)
{
    return (g_task_selection_log_mask & (uint32_t)category) != 0u;
}

void task_selection_log_set_category(task_selection_log_flags_t category, bool enabled)
{
    if (enabled) {
        g_task_selection_log_mask |= (uint32_t)category;
    } else {
        g_task_selection_log_mask &= ~((uint32_t)category);
    }
    g_task_selection_log_mask &= TASK_SELECTION_LOG_ALL;
}

void task_selection_logf(task_selection_log_flags_t category, const char* fmt, ...)
{
    if (!task_selection_log_get_category(category)) return;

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

    LOGC(LOGCAT(AI_TASK_SELECTION), LOG_LVL_DEBUG, "%s", msg_buf);
}

#endif
