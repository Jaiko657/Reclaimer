#include "game/perception/perception_debug.h"

#if DEBUG_BUILD

static uint32_t g_perception_process_event_mask = 0u;
static bool g_perception_process_facts_log_enabled = false;

void perception_process_events_log_set_mask(uint32_t mask)
{
    g_perception_process_event_mask = mask & PERCEPTION_PROCESS_EVENT_ALL;
}

uint32_t perception_process_events_log_get_mask(void)
{
    return g_perception_process_event_mask;
}

bool perception_process_events_log_enabled_for_type(perception_event_type_t type)
{
    uint32_t bit = 0u;
    switch (type) {
        case PERCEPT_EVENT_SOUND_NOISE:       bit = PERCEPTION_PROCESS_EVENT_SOUND_NOISE; break;
        case PERCEPT_EVENT_SOUND_DOOR:        bit = PERCEPTION_PROCESS_EVENT_SOUND_DOOR;  break;
        case PERCEPT_EVENT_SIGHT_TARGET_SEEN: bit = PERCEPTION_PROCESS_EVENT_SIGHT_SEEN;  break;
        case PERCEPT_EVENT_SIGHT_TARGET_LOST: bit = PERCEPTION_PROCESS_EVENT_SIGHT_LOST;  break;
        case PERCEPT_EVENT_ALLY_REPORT:       bit = PERCEPTION_PROCESS_EVENT_ALLY_REPORT; break;
        case PERCEPT_EVENT_NONE:
        default:
            bit = 0u;
            break;
    }
    return (g_perception_process_event_mask & bit) != 0u;
}

void perception_process_facts_log_set_enabled(bool enabled)
{
    g_perception_process_facts_log_enabled = enabled;
}

bool perception_process_facts_log_get_enabled(void)
{
    return g_perception_process_facts_log_enabled;
}

#endif
