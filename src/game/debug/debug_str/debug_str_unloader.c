#include "engine/debug/debug_str/debug_str_registry.h"
#include "game/ecs/ecs_game.h"
#include "game/debug/debug_handle_ref.h"

#if DEBUG_BUILD

#include "engine/ecs/core/ecs_core.h"
#include "game/ecs/ecs_game.h"
#include <stdio.h>

static bool debug_str_unloader(ecs_entity_t e, char* out, size_t cap)
{
    int idx = ent_index_checked(e);
    if (idx < 0 || !out || cap == 0) return false;
    const cmp_unloader_t* u = &cmp_unloader[idx];
    char handle_buf[128] = {0};
    debug_handle_ref_format(u->unpacker_handle, handle_buf, sizeof(handle_buf));
    return snprintf(out, cap, "UNLOADER(unpacker=%s)", handle_buf) > 0;
}

void debug_str_register_unloader(void)
{
    debug_str_register(CMP_UNLOADER, debug_str_unloader);
}

#endif
