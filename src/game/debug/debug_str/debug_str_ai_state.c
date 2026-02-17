#include "engine/debug/debug_str/debug_str_registry.h"
#include "game/ecs/ecs_game.h"
#include "game/navigation/location_point.h"

#if DEBUG_BUILD

#include "engine/ecs/ecs_core.h"
#include <stdio.h>

static const char* ai_state_short(ai_state_t s)
{
    switch (s) {
        case AI_STATE_IDLE:          return "IDLE";
        case AI_STATE_PATROL:        return "PATROL";
        case AI_STATE_SUSPICIOUS:    return "SUSPICIOUS";
        case AI_STATE_INVESTIGATING: return "INVESTIGATING";
        case AI_STATE_SEARCHING:     return "SEARCHING";
        case AI_STATE_ENGAGED:       return "ENGAGED";
        case AI_STATE_RETURNING:     return "RETURNING";
        default:                     return "?";
    }
}

static bool debug_str_ai_state(ecs_entity_t e, char* out, size_t cap)
{
    int idx = ent_index_checked(e);
    if (idx < 0 || !out || cap == 0) return false;
    const cmp_ai_state_t* ai = &cmp_ai_state[idx];
    return snprintf(out, cap,
        "AI_STATE(%s, prev=%s, timer=%.1fs, home=%d, seen=%d, last=%d, target=%d)",
        ai_state_short(ai->state),
        ai_state_short(ai->prev_state),
        ai->state_timer,
        ai->home_room,
        ai->can_see_player ? 1 : 0,
        ai->last_seen_room,
        (int)location_area_room_for_graph(&ai->target.area)) > 0;
}

void debug_str_register_ai_state(void)
{
    debug_str_register(CMP_AI_STATE, debug_str_ai_state);
}

#endif
