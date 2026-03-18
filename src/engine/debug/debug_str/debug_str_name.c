#include "engine/debug/debug_str/debug_str_registry.h"

#if DEBUG_BUILD

#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include <stdio.h>

static bool debug_str_name(ecs_entity_t e, char* out, size_t cap)
{
    int idx = ent_index_checked(e);
    if (idx < 0 || !out || cap == 0) return false;
    const cmp_name_t* n = &cmp_name[idx];
    return snprintf(out, cap, "NAME(\"%.64s\")", n->name) > 0;
}

void debug_str_register_name(void)
{
    debug_str_register(CMP_NAME, debug_str_name);
}

#endif

