#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"

#include <string.h>

bool pf_component_ai_sight_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_ai_sight_t* out_ai_sight)
{
    if (!out_ai_sight) return false;

    float sight_range = 160.0f;
    float sight_fov_deg = 360.0f;
    bool  room_chase = true;
    ComponentMask target_mask = CMP_MASK(CMP_PLAYER);

    pf_parse_float(pf_combined_value(comp, ovr, "sight_range"), &sight_range);
    pf_parse_float(pf_combined_value(comp, ovr, "sight_fov_deg"), &sight_fov_deg);
    {
        bool ok = false;
        ComponentMask parsed = pf_parse_mask(pf_combined_value(comp, ovr, "target_mask"), &ok);
        if (ok && parsed != 0) target_mask = parsed;
    }
    /* Parse room_chase as "true"/"false" or 0/1 */
    {
        const char* rc_str = pf_combined_value(comp, ovr, "room_chase");
        if (rc_str) {
            room_chase = (strcmp(rc_str, "true") == 0 || strcmp(rc_str, "1") == 0);
        }
    }

    *out_ai_sight = (pf_component_ai_sight_t){
        .sight_range = sight_range,
        .sight_fov_deg = sight_fov_deg,
        .room_chase = room_chase,
        .target_mask = target_mask,
    };
    return true;
}

static void pf_component_ai_sight_apply(ecs_entity_t e, const void* component)
{
    const pf_component_ai_sight_t* ai = (const pf_component_ai_sight_t*)component;
    cmp_add_ai_sight(e, ai->sight_range, ai->sight_fov_deg, ai->room_chase, ai->target_mask);
}

const pf_component_ops_t* pf_component_ai_sight_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_ai_sight_t),
        .build = (pf_build_fn)pf_component_ai_sight_build,
        .apply = pf_component_ai_sight_apply,
    };
    ops.id = CMP_AI_SIGHT;
    return &ops;
}

bool pf_component_ai_patrol_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_ai_patrol_t* out_ai_patrol)
{
    if (!out_ai_patrol) return false;

    int patrol_hops = 0;
    float patrol_pause_min_sec = 2.5f;
    float patrol_pause_max_sec = 6.0f;

    pf_parse_int(pf_combined_value(comp, ovr, "patrol_hops"), &patrol_hops);
    pf_parse_float(pf_combined_value(comp, ovr, "patrol_pause_min_sec"), &patrol_pause_min_sec);
    pf_parse_float(pf_combined_value(comp, ovr, "patrol_pause_max_sec"), &patrol_pause_max_sec);

    *out_ai_patrol = (pf_component_ai_patrol_t){
        .patrol_hops = patrol_hops,
        .patrol_pause_min_sec = patrol_pause_min_sec,
        .patrol_pause_max_sec = patrol_pause_max_sec,
    };
    return true;
}

static void pf_component_ai_patrol_apply(ecs_entity_t e, const void* component)
{
    const pf_component_ai_patrol_t* ai = (const pf_component_ai_patrol_t*)component;
    cmp_add_ai_patrol(e, ai->patrol_hops, ai->patrol_pause_min_sec, ai->patrol_pause_max_sec);
}

const pf_component_ops_t* pf_component_ai_patrol_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_ai_patrol_t),
        .build = (pf_build_fn)pf_component_ai_patrol_build,
        .apply = pf_component_ai_patrol_apply,
    };
    ops.id = CMP_AI_PATROL;
    return &ops;
}
