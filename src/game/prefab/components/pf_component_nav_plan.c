#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"
#include <stdio.h>

typedef struct {
    bool two_phase_door;
} pf_nav_plan_data_t;

bool pf_component_nav_plan_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, void* out)
{
    pf_nav_plan_data_t* data = (pf_nav_plan_data_t*)out;

    // Default: two_phase_door = true
    data->two_phase_door = true;

    // Parse optional "two_phase" attribute (0 or 1)
    const char* two_phase_str = pf_combined_value(comp, ovr, "two_phase");
    if (two_phase_str) {
        int v = 0;
        if (sscanf(two_phase_str, "%d", &v) == 1) {
            data->two_phase_door = (v != 0);
        }
    }
    return true;
}

static void pf_component_nav_plan_apply(ecs_entity_t e, const void* component)
{
    const pf_nav_plan_data_t* data = (const pf_nav_plan_data_t*)component;
    /* Default: move_speed=90, arrival_radius=6 */
    cmp_add_nav_plan(e, 90.0f, 6.0f);

    // Apply per-entity two_phase_door setting
    int idx = ent_index_checked(e);
    if (idx >= 0) {
        cmp_nav_plan[idx].two_phase_door = data->two_phase_door;
    }
}

const pf_component_ops_t* pf_component_nav_plan_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_nav_plan_data_t),
        .build = pf_component_nav_plan_build,
        .apply = pf_component_nav_plan_apply,
    };
    ops.id = CMP_NAV_PLAN;
    return &ops;
}
