#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/core/gfx/gfx_types.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/ecs_physics_types.h"
#include "engine/core/asset/tex_handle.h"

typedef struct { float x, y; } cmp_position_t;
typedef struct {
    float x, y;
    smoothed_facing_t facing;
    float move_speed;
} cmp_velocity_t;

typedef struct {
    bool highlighted;
    gfx_color highlight_color;
    gfx_color highlight_base_color;
    bool front;
    int highlight_thickness;
} cmp_sprite_fx_t;

typedef struct {
    tex_handle_t tex;
    gfx_rect src;
    float ox, oy;
    float rotation_deg;
    cmp_sprite_fx_t fx;
} cmp_sprite_t;

typedef struct {
    int frame_w;
    int frame_h;
    int anim_count;
    const int* frames_per_anim;
    const int* anim_offsets;
    const bool* loops_per_anim;
    const anim_frame_coord_t* frames;
    const char (*anim_names)[ANIM_NAME_MAX];
    int anim_name_count;
    const uint64_t* anim_name_hashes;
    const uint8_t* anim_name_indices;
    int anim_name_lookup_cap;
    int current_anim;
    int frame_index;
    float frame_duration;
    float current_time;
} cmp_anim_t;

typedef struct { float hx, hy; } cmp_collider_t;

typedef struct {
    float pad;
    ComponentMask target_mask;
    trigger_match_t match;
} cmp_trigger_t;

typedef struct {
    char text[64];
    float y_offset;
    float linger;
    float timer;
    billboard_state_t state;
} cmp_billboard_t;

typedef struct {
    char name[64];
} cmp_name_t;

extern ecs_component_t CMP_POS;
extern ecs_component_t CMP_VEL;
extern ecs_component_t CMP_SPR;
extern ecs_component_t CMP_ANIM;
extern ecs_component_t CMP_COL;
extern ecs_component_t CMP_TRIGGER;
extern ecs_component_t CMP_BILLBOARD;
extern ecs_component_t CMP_NAME;
extern ecs_component_t CMP_PHYS_BODY;

extern cmp_position_t cmp_pos[ECS_MAX_ENTITIES];
extern cmp_velocity_t cmp_vel[ECS_MAX_ENTITIES];
extern cmp_anim_t cmp_anim[ECS_MAX_ENTITIES];
extern cmp_sprite_t cmp_spr[ECS_MAX_ENTITIES];
extern cmp_collider_t cmp_col[ECS_MAX_ENTITIES];
extern cmp_phys_body_t cmp_phys_body[ECS_MAX_ENTITIES];
extern cmp_trigger_t cmp_trigger[ECS_MAX_ENTITIES];
extern cmp_billboard_t cmp_billboard[ECS_MAX_ENTITIES];
extern cmp_name_t cmp_name[ECS_MAX_ENTITIES];

void ecs_component_pos_register(void);
void ecs_component_vel_register(void);
void ecs_component_spr_register(void);
void ecs_component_anim_register(void);
void ecs_component_col_register(void);
void ecs_component_trigger_register(void);
void ecs_component_billboard_register(void);
void ecs_component_name_register(void);
void ecs_component_phys_body_register(void);

void ecs_engine_init(void);
void ecs_engine_shutdown(void);

bool ecs_get_position(ecs_entity_t e, gfx_vec2* out_pos);
bool ecs_get_feet_position(ecs_entity_t e, gfx_vec2* out_pos);

void cmp_add_position(ecs_entity_t e, float x, float y);
void cmp_add_velocity(ecs_entity_t e, float x, float y, facing_t direction);
void cmp_add_trigger(ecs_entity_t e, float pad, ComponentMask target_mask, trigger_match_t match);
void cmp_add_billboard(ecs_entity_t e, const char* text, float y_off, float linger, billboard_state_t state);
void cmp_add_size(ecs_entity_t e, float hx, float hy);
void cmp_add_phys_body(ecs_entity_t e, PhysicsType type, float mass, unsigned int category_bits, unsigned int mask_bits);
void cmp_add_name(ecs_entity_t e, const char* name);
