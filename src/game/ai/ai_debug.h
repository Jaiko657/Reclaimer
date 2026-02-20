#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game/ecs/ecs_game.h"

#if DEBUG_BUILD
void ai_debug_set_logging_mask(uint32_t mask);
uint32_t ai_debug_get_logging_mask(void);
void ai_debug_set_category(ai_log_flags_t category, bool enabled);
bool ai_debug_get_category(ai_log_flags_t category);
void ai_debug_logf(ai_log_flags_t category, const char* fmt, ...);
#else
static inline void ai_debug_set_logging_mask(uint32_t mask) { (void)mask; }
static inline uint32_t ai_debug_get_logging_mask(void) { return 0u; }
static inline void ai_debug_set_category(ai_log_flags_t category, bool enabled)
{
    (void)category;
    (void)enabled;
}
static inline bool ai_debug_get_category(ai_log_flags_t category)
{
    (void)category;
    return false;
}
static inline void ai_debug_logf(ai_log_flags_t category, const char* fmt, ...)
{
    (void)category;
    (void)fmt;
}
#endif

#if DEBUG_BUILD
#define AI_LOG(category, fmt, ...) \
    ai_debug_logf((category), (fmt), ##__VA_ARGS__)
#else
#define AI_LOG(category, fmt, ...) \
    do { (void)(category); } while (0)
#endif
