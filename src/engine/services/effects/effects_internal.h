#pragma once

/* Engine-only: runtime effect buffers and renderer iteration.
 * Game / gameplay code should include effects.h only. */

#include "engine/services/effects/effects.h"
#include <stddef.h>

enum {
    FX_MAX_LINES = 128,
    FX_MAX_CIRCLES = 128,
    FX_MAX_ARCS = 128,
    FX_MAX_SPRITE_ANIMS = 64,
    FX_MAX_ENTITY_SHAKES = 64,
};

typedef struct {
    gfx_vec2 a;
    gfx_vec2 b;
    float width;
    gfx_color color;
} fx_line_t;

typedef struct {
    gfx_vec2 center;
    float radius;
    float width;
    gfx_color color;
    bool filled;
} fx_circle_t;

typedef struct {
    gfx_vec2 center;
    float radius;
    float start_angle;
    float end_angle;
    float width;
    gfx_color color;
} fx_arc_t;

typedef struct {
    bool active;
    tex_handle_t tex;
    bool owns_tex;
    bool render_painters;
    float painter_offset;
    gfx_rect src;
    gfx_rect dst;
    gfx_vec2 origin;
    float rotation_deg;
    gfx_color tint;
    int frame_w;
    int frame_h;
    int start_col;
    int start_row;
    int frame_count;
    float fps;
    float age_sec;
} fx_sprite_anim_t;

size_t fx_line_count(void);
const fx_line_t* fx_line_at(size_t idx);

size_t fx_circle_count(void);
const fx_circle_t* fx_circle_at(size_t idx);

size_t fx_arc_count(void);
const fx_arc_t* fx_arc_at(size_t idx);

size_t fx_sprite_anim_count(void);
const fx_sprite_anim_t* fx_sprite_anim_at(size_t idx);

bool fx_entity_shake_offset(ecs_entity_t entity, float* out_dx, float* out_dy);
