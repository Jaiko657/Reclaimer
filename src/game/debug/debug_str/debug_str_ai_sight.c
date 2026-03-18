#include "engine/debug/debug_str/debug_str_registry.h"
#include "game/ecs/ecs_game.h"

#if DEBUG_BUILD

#include "engine/ecs/core/ecs_core.h"

#include <inttypes.h>
#include <stdio.h>

static bool debug_str_ai_sight(ecs_entity_t e, char* out, size_t cap)
{
    int idx = ent_index_checked(e);
    if (idx < 0 || !out || cap == 0) return false;

    const cmp_ai_sight_t* sight = &cmp_ai_sight[idx];
    return snprintf(out,
                    cap,
                    "AI_SIGHT(range=%.1f, fov=%.1f, room_chase=%d, grace=%.2f, mask=0x%016" PRIX64 ")",
                    sight->sight_range,
                    sight->sight_fov_deg,
                    sight->room_chase ? 1 : 0,
                    sight->sight_grace_timer,
                    (uint64_t)sight->target_mask) > 0;
}

void debug_str_register_ai_sight(void)
{
    debug_str_register(CMP_AI_SIGHT, debug_str_ai_sight);
}

#endif
