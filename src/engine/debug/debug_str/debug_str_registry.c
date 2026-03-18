#include "engine/debug/debug_str/debug_str_registry.h"

#if DEBUG_BUILD

#include "engine/ecs/core/ecs_core.h"

static debug_str_fn g_debug_fns[ECS_MAX_COMPONENTS];

bool debug_str_register(ecs_component_t id, debug_str_fn fn)
{
    if (id >= ECS_MAX_COMPONENTS) return false;
    g_debug_fns[id] = fn;
    return true;
}

bool debug_str_component(ecs_component_t id, ecs_entity_t e, char* out, size_t cap)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return false;
    if (id >= ECS_MAX_COMPONENTS) return false;
    if (!g_debug_fns[id]) return false;
    return g_debug_fns[id](e, out, cap);
}

#endif
