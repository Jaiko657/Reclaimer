#include "engine/debug/debug_str/debug_str_registry.h"
#include "game/ecs/ecs_game.h"
#include "game/debug/debug_handle_ref.h"

#if DEBUG_BUILD

#include "engine/ecs/core/ecs_core.h"
#include "game/ecs/ecs_game.h"
#include <stdio.h>

static bool debug_str_unpacker(ecs_entity_t e, char* out, size_t cap)
{
    int idx = ent_index_checked(e);
    if (idx < 0 || !out || cap == 0) return false;
    const cmp_unpacker_t* u = &cmp_unpacker[idx];
    char spawned_ref[128] = {0};
    debug_handle_ref_format(u->spawned_entity, spawned_ref, sizeof(spawned_ref));
    return snprintf(out, cap, "UNPACKER(ready=%d, spawned=%s)",
                    u->ready ? 1 : 0, spawned_ref) > 0;
}

void debug_str_register_unpacker(void)
{
    debug_str_register(CMP_UNPACKER, debug_str_unpacker);
}

#endif
