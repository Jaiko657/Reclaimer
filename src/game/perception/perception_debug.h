#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "game/ecs/ecs_game.h"

#if DEBUG_BUILD
typedef enum {
    PERCEPTION_PROCESS_EVENT_SOUND_NOISE = 1u << 0,
    PERCEPTION_PROCESS_EVENT_SOUND_DOOR  = 1u << 1,
    PERCEPTION_PROCESS_EVENT_SIGHT_SEEN  = 1u << 2,
    PERCEPTION_PROCESS_EVENT_SIGHT_LOST  = 1u << 3,
    PERCEPTION_PROCESS_EVENT_ALLY_REPORT = 1u << 4,
    PERCEPTION_PROCESS_EVENT_ALL         = (1u << 5) - 1u,
} perception_process_event_log_flags_t;

void perception_process_events_log_set_mask(uint32_t mask);
uint32_t perception_process_events_log_get_mask(void);
bool perception_process_events_log_enabled_for_type(perception_event_type_t type);

void perception_process_facts_log_set_enabled(bool enabled);
bool perception_process_facts_log_get_enabled(void);
#else
static inline void perception_process_events_log_set_mask(uint32_t mask) { (void)mask; }
static inline uint32_t perception_process_events_log_get_mask(void) { return 0u; }
static inline bool perception_process_events_log_enabled_for_type(perception_event_type_t type)
{
    (void)type;
    return false;
}
static inline void perception_process_facts_log_set_enabled(bool enabled) { (void)enabled; }
static inline bool perception_process_facts_log_get_enabled(void) { return false; }
#endif
