#include "engine/ecs/components/ecs_components_engine.h"

#include <math.h>

ecs_component_t CMP_POS;
cmp_position_t cmp_pos[ECS_MAX_ENTITIES];

void ecs_component_phys_body_try_create_for_entity(int i);

void ecs_component_pos_register(void)
{
    CMP_POS = ecs_component_register("POS");
}

bool ecs_get_position(ecs_entity_t e, gfx_vec2* out_pos)
{
    int idx = ent_index_checked(e);
    if (idx < 0 || !(ecs_mask[idx] & CMP_MASK(CMP_POS))) return false;
    if (out_pos) {
        *out_pos = gfx_vec2_make(cmp_pos[idx].x, cmp_pos[idx].y);
    }
    return true;
}

bool ecs_get_feet_position(ecs_entity_t e, gfx_vec2* out_pos)
{
    int idx = ent_index_checked(e);
    if (idx < 0 || !(ecs_mask[idx] & CMP_MASK(CMP_POS))) return false;

    float x = cmp_pos[idx].x;
    float y = cmp_pos[idx].y;
    ComponentMask mask = ecs_mask[idx];

    if ((mask & CMP_MASK(CMP_COL)) != 0 && cmp_col[idx].hy > 0.0f) {
        y += cmp_col[idx].hy;
    } else if ((mask & CMP_MASK(CMP_SPR)) != 0) {
        float w = fabsf(cmp_spr[idx].src.w);
        float h = fabsf(cmp_spr[idx].src.h);
        if (w > 0.0f) x += (w * 0.5f) - cmp_spr[idx].ox;
        if (h > 0.0f) y += h - cmp_spr[idx].oy;
    }

    if (out_pos) {
        *out_pos = gfx_vec2_make(x, y);
    }
    return true;
}

void cmp_add_position(ecs_entity_t e, float x, float y)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    ecs_mask[i] |= CMP_MASK(CMP_POS);
    cmp_pos[i] = (cmp_position_t){ .x = x, .y = y };
    ecs_component_phys_body_try_create_for_entity(i);
}
