#include "engine/debug/debug_str/debug_str_registry.h"
#include "game/ecs/ecs_game.h"

#if DEBUG_BUILD

#include "engine/ecs/core/ecs_core.h"

#include <stdio.h>

static bool debug_str_ai_hearing(ecs_entity_t e, char* out, size_t cap)
{
    int idx = ent_index_checked(e);
    if (idx < 0 || !out || cap == 0) return false;

    const cmp_ai_hearing_t* hearing = &cmp_ai_hearing[idx];
    return snprintf(out,
                    cap,
                    "AI_HEARING(range=%.1f, hear_doors=%d, door_radius=%.1f, door_sources=0x%X)",
                    hearing->hearing_range,
                    hearing->hear_doors ? 1 : 0,
                    hearing->hear_doors_radius,
                    hearing->hear_door_source_mask) > 0;
}

void debug_str_register_ai_hearing(void)
{
    debug_str_register(CMP_AI_HEARING, debug_str_ai_hearing);
}

#endif
