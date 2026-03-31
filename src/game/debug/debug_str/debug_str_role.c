#include "engine/debug/debug_str/debug_str_registry.h"
#include "game/ecs/ecs_game.h"

#if DEBUG_BUILD

#include <stdio.h>

static const char* role_name(role_t role)
{
    switch (role) {
        case ROLE_NONE: return "NONE";
        case ROLE_PLAYER: return "PLAYER";
        case ROLE_DRONE: return "DRONE";
        case ROLE_THIEF: return "THIEF";
        case ROLE_MECH: return "MECH";
        default: return "?";
    }
}

static bool debug_str_role(ecs_entity_t e, char* out, size_t cap)
{
    int idx = ent_index_checked(e);
    if (idx < 0 || idx >= ECS_MAX_ENTITIES || !out || cap == 0) return false;
    return snprintf(out, cap, "ROLE(%s)", role_name(cmp_role[idx].role)) > 0;
}

void debug_str_register_role(void)
{
    debug_str_register(CMP_ROLE, debug_str_role);
}

#endif
