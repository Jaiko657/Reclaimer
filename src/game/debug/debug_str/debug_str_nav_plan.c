#include "engine/debug/debug_str/debug_str_registry.h"
#include "game/ecs/ecs_game.h"
#include "game/services/navigation/location_point.h"

#if DEBUG_BUILD

#include "engine/ecs/core/ecs_core.h"
#include <stdio.h>

static bool debug_str_nav_plan(ecs_entity_t e, char* out, size_t cap)
{
    int idx = ent_index_checked(e);
    if (idx < 0 || !out || cap == 0) return false;
    const cmp_nav_plan_t* p = &cmp_nav_plan[idx];
    return snprintf(out, cap,
        "NAV_PLAN(goal_room=%d, route_len=%d, step=%d, valid=%d, seg_active=%d)",
        (int)location_area_room_for_graph(&p->strategic_goal.area),
        p->strategic_route.count,
        p->strategic_step_index,
        p->route_valid ? 1 : 0,
        p->segment_goal_active ? 1 : 0) > 0;
}

void debug_str_register_nav_plan(void)
{
    debug_str_register(CMP_NAV_PLAN, debug_str_nav_plan);
}

#endif
