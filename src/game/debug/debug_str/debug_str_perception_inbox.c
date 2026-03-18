#include "engine/debug/debug_str/debug_str_registry.h"
#include "game/ecs/ecs_game.h"
#include "game/perception/perception_events.h"

#if DEBUG_BUILD

#include "engine/ecs/core/ecs_core.h"

#include <stdio.h>

static const char* debug_perception_event_name(perception_event_type_t type)
{
    switch (type) {
        case PERCEPT_EVENT_SOUND_NOISE: return "SOUND_NOISE";
        case PERCEPT_EVENT_SOUND_DOOR: return "SOUND_DOOR";
        case PERCEPT_EVENT_SIGHT_TARGET_SEEN: return "SIGHT_SEEN";
        case PERCEPT_EVENT_SIGHT_TARGET_LOST: return "SIGHT_LOST";
        case PERCEPT_EVENT_ALLY_REPORT: return "ALLY_REPORT";
        case PERCEPT_EVENT_NONE:
        default: return "NONE";
    }
}

static bool debug_str_perception_inbox(ecs_entity_t e, char* out, size_t cap)
{
    int idx = ent_index_checked(e);
    if (idx < 0 || !out || cap == 0) return false;

    const cmp_perception_inbox_t* inbox = &cmp_perception_inbox[idx];
    return snprintf(out,
                    cap,
                    "PERCEPTION_INBOX(count=%u/%u, dropped=%u, last=%s)",
                    (unsigned)inbox->count,
                    (unsigned)PERCEPTION_INBOX_CAP,
                    (unsigned)inbox->dropped,
                    inbox->has_last_pushed_event
                        ? debug_perception_event_name(inbox->last_pushed_event.type)
                        : "NONE") > 0;
}

void debug_str_register_perception_inbox(void)
{
    debug_str_register(CMP_PERCEPTION_INBOX, debug_str_perception_inbox);
}

#endif
