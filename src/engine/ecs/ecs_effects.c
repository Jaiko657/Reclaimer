#include "engine/ecs/ecs_engine.h"
#include "engine/services/effects/effects.h"
#include "engine/core/input/input.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"

static void sys_effects_tick_begin_impl(float dt)
{
    fx_lines_clear();
    fx_circles_clear();
    fx_arcs_clear();
    fx_sprite_anims_tick(dt);
    fx_entity_shakes_tick(dt);
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_SPR)) == 0) continue;
        cmp_spr[i].fx.highlighted = false;
        cmp_spr[i].fx.front = false;
    }
}

SYSTEMS_ADAPT_DT(sys_effects_tick_begin_adapt, sys_effects_tick_begin_impl)
