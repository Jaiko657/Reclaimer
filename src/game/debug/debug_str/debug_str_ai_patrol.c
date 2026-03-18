#include "engine/debug/debug_str/debug_str_registry.h"
#include "game/ecs/ecs_game.h"

#if DEBUG_BUILD

#include "engine/ecs/core/ecs_core.h"

#include <stdio.h>

static bool debug_str_ai_patrol(ecs_entity_t e, char* out, size_t cap)
{
    int idx = ent_index_checked(e);
    if (idx < 0 || !out || cap == 0) return false;

    const cmp_ai_patrol_t* patrol = &cmp_ai_patrol[idx];
    return snprintf(out,
                    cap,
                    "AI_PATROL(hops=%d, pause=[%.1f, %.1f])",
                    patrol->patrol_hops,
                    patrol->patrol_pause_min_sec,
                    patrol->patrol_pause_max_sec) > 0;
}

void debug_str_register_ai_patrol(void)
{
    debug_str_register(CMP_AI_PATROL, debug_str_ai_patrol);
}

#endif
