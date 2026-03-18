#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game/ecs/ecs_game.h"

#if DEBUG_BUILD
typedef enum {
    TASK_SELECTION_LOG_TRANSITION = 1u << 0,
    TASK_SELECTION_LOG_DECISION   = 1u << 1,
    TASK_SELECTION_LOG_EXECUTION  = 1u << 2,
    TASK_SELECTION_LOG_ALL        = (1u << 3) - 1u,
} task_selection_log_flags_t;

void task_selection_log_set_mask(uint32_t mask);
uint32_t task_selection_log_get_mask(void);
bool task_selection_log_get_category(task_selection_log_flags_t category);
void task_selection_log_set_category(task_selection_log_flags_t category, bool enabled);
void task_selection_logf(task_selection_log_flags_t category, const char* fmt, ...);
const char* task_selection_task_name(ai_task_type_t task);
#else
typedef enum {
    TASK_SELECTION_LOG_TRANSITION = 1u << 0,
    TASK_SELECTION_LOG_DECISION   = 1u << 1,
    TASK_SELECTION_LOG_EXECUTION  = 1u << 2,
    TASK_SELECTION_LOG_ALL        = (1u << 3) - 1u,
} task_selection_log_flags_t;

static inline void task_selection_log_set_mask(uint32_t mask) { (void)mask; }
static inline uint32_t task_selection_log_get_mask(void) { return 0u; }
static inline bool task_selection_log_get_category(task_selection_log_flags_t category)
{
    (void)category;
    return false;
}
static inline void task_selection_log_set_category(task_selection_log_flags_t category, bool enabled)
{
    (void)category;
    (void)enabled;
}
static inline void task_selection_logf(task_selection_log_flags_t category, const char* fmt, ...)
{
    (void)category;
    (void)fmt;
}
static inline const char* task_selection_task_name(ai_task_type_t task)
{
    (void)task;
    return "UNKNOWN";
}
#endif

#if DEBUG_BUILD
#define TASK_SELECTION_LOG(category, fmt, ...) \
    task_selection_logf((category), (fmt), ##__VA_ARGS__)
#else
#define TASK_SELECTION_LOG(category, fmt, ...) \
    do { (void)(category); } while (0)
#endif
