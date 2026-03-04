#include "engine/ecs/ecs_engine.h"
#include "engine/core/logger/logger.h"
#include "engine/debug/debug_str/debug_str_engine_register_all.h"
#include "engine/debug/debug_commands/debug_command_engine_register_all.h"
#include "engine/services/name_entity_map/name_entity_map_internal.h"
#include <math.h>
#include <string.h>

// =============== ECS Storage =============
cmp_position_t  cmp_pos[ECS_MAX_ENTITIES];
cmp_velocity_t  cmp_vel[ECS_MAX_ENTITIES];
cmp_anim_t      cmp_anim[ECS_MAX_ENTITIES];
cmp_sprite_t    cmp_spr[ECS_MAX_ENTITIES];
cmp_collider_t  cmp_col[ECS_MAX_ENTITIES];
cmp_phys_body_t cmp_phys_body[ECS_MAX_ENTITIES];
cmp_trigger_t   cmp_trigger[ECS_MAX_ENTITIES];
cmp_billboard_t cmp_billboard[ECS_MAX_ENTITIES];
cmp_name_t      cmp_name[ECS_MAX_ENTITIES];

ecs_component_hook_fn phys_body_create_hook = NULL;

static void try_create_phys_body(int i){
    const ComponentMask req = (CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL) | CMP_MASK(CMP_PHYS_BODY));
    if ((ecs_mask[i] & req) != req) return;
    if (cmp_phys_body[i].created) return;
    if (phys_body_create_hook) {
        phys_body_create_hook(i);
    }
}

bool ecs_get_position(ecs_entity_t e, gfx_vec2* out_pos){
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
    try_create_phys_body(i);
}

void cmp_add_velocity(ecs_entity_t e, float x, float y, facing_t direction)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    smoothed_facing_t smoothed_dir = {
        .rawDir = direction,
        .facingDir = direction,
        .candidateDir = direction,
        .candidateTime = 0.0f
    };
    cmp_vel[i] = (cmp_velocity_t){ .x = x, .y = y, .facing = smoothed_dir, .move_speed = 0.0f };
    ecs_mask[i] |= CMP_MASK(CMP_VEL);
}

void cmp_add_trigger(ecs_entity_t e, float pad, ComponentMask target_mask, trigger_match_t match)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    cmp_trigger[i] = (cmp_trigger_t){ .pad = pad, .target_mask = target_mask, .match = match };
    ecs_mask[i] |= CMP_MASK(CMP_TRIGGER);
}

void cmp_add_billboard(ecs_entity_t e, const char* text, float y_off, float linger, billboard_state_t state)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    if ((ecs_mask[i] & (CMP_MASK(CMP_TRIGGER))) != (CMP_MASK(CMP_TRIGGER))) {
        LOGC(LOGCAT_ECS, LOG_LVL_WARN, "Billboard added to entity without trigger. ENTITY: %i, %i", e.idx, e.gen);
    }
    strncpy(cmp_billboard[i].text, text, sizeof(cmp_billboard[i].text) - 1);
    cmp_billboard[i].text[sizeof(cmp_billboard[i].text) - 1] = '\0';
    cmp_billboard[i].y_offset = y_off;
    cmp_billboard[i].linger   = linger;
    cmp_billboard[i].timer    = 0.0f;
    cmp_billboard[i].state    = state;
    ecs_mask[i] |= CMP_MASK(CMP_BILLBOARD);
}

void cmp_add_name(ecs_entity_t e, const char* name)
{
    int i = ent_index_checked(e);
    if (i < 0) return;

    bool had_name = (ecs_mask[i] & CMP_MASK(CMP_NAME)) && cmp_name[i].name[0] != '\0';
    if (had_name) {
        // Remove previous mapping (old name -> entity) before changing/clearing.
        name_entity_map_on_destroy_entity(i);
    }

    if (!name || name[0] == '\0') {
        cmp_name[i].name[0] = '\0';
        ecs_mask[i] &= ~CMP_MASK(CMP_NAME);
        return;
    }
    strncpy(cmp_name[i].name, name, sizeof(cmp_name[i].name) - 1);
    cmp_name[i].name[sizeof(cmp_name[i].name) - 1] = '\0';
    ecs_mask[i] |= CMP_MASK(CMP_NAME);
    name_entity_map_on_add_component(i);
}

void cmp_add_size(ecs_entity_t e, float hx, float hy)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    cmp_col[i] = (cmp_collider_t){ .hx = hx, .hy = hy };
    ecs_mask[i] |= CMP_MASK(CMP_COL);
    try_create_phys_body(i);
}

void cmp_add_phys_body(ecs_entity_t e, PhysicsType type, float mass, unsigned int category_bits, unsigned int mask_bits)
{
    int i = ent_index_checked(e);
    if (i < 0) return;

    float inv_mass = (mass != 0.0f) ? (1.0f / mass) : 0.0f;
    cmp_phys_body[i] = (cmp_phys_body_t){
        .type = type,
        .mass = mass,
        .inv_mass = inv_mass,
        .category_bits = category_bits,
        .mask_bits = mask_bits,
        .default_category_bits = category_bits,
        .default_mask_bits = mask_bits,
        .default_type = type,
        .created = false
    };
    ecs_mask[i] |= CMP_MASK(CMP_PHYS_BODY);
    try_create_phys_body(i);
}

void ecs_register_render_component_hooks(void);
void ecs_register_physics_component_hooks(void);
void ecs_register_name_component_hooks(void);
void ecs_anim_reset_allocator(void);
void ecs_anim_shutdown_allocator(void);

void ecs_engine_init(void)
{
    ecs_register_render_component_hooks();
    ecs_register_physics_component_hooks();
    ecs_register_name_component_hooks();
    ecs_anim_reset_allocator();
    debug_str_engine_register_all();
    debug_command_engine_register_all();
}

void ecs_engine_shutdown(void)
{
    ecs_anim_shutdown_allocator();
}
