#include "engine/prefab/components/pf_components_engine.h"
#include "engine/ecs/ecs.h"
#include "engine/ecs/ecs_engine.h"

bool pf_component_vel_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_vel_t* out_vel)
{
    if (!out_vel) return false;
    float vx = 0.0f, vy = 0.0f, spd = 0.0f;
    pf_parse_float(pf_combined_value(comp, ovr, "x"), &vx);
    pf_parse_float(pf_combined_value(comp, ovr, "y"), &vy);
    facing_t dir = pf_parse_facing(pf_combined_value(comp, ovr, "dir"), DIR_SOUTH);
    if (pf_parse_float(pf_combined_value(comp, ovr, "speed"), &spd) && spd > 0.0f)
        out_vel->move_speed = spd;
    else
        out_vel->move_speed = 0.0f;
    out_vel->x = vx;
    out_vel->y = vy;
    out_vel->dir = dir;
    return true;
}

static void pf_component_vel_apply(ecs_entity_t e, const void* component)
{
    const pf_component_vel_t* vel = (const pf_component_vel_t*)component;
    cmp_add_velocity(e, vel->x, vel->y, vel->dir);
    if (vel->move_speed > 0.0f) {
        int i = ent_index_checked(e);
        if (i >= 0) cmp_vel[i].move_speed = vel->move_speed;
    }
}

const pf_component_ops_t* pf_component_vel_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_vel_t),
        .build = (pf_build_fn)pf_component_vel_build,
        .apply = pf_component_vel_apply,
    };
    ops.id = CMP_VEL;
    return &ops;
}
