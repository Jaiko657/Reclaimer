#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "engine/core/gfx/gfx.h"
#include "engine/core/asset/tex_handle.h"

enum {
    FX_MAX_LINES = 128,
    FX_MAX_CIRCLES = 128,
    FX_MAX_ARCS = 128,
    FX_MAX_SPRITE_ANIMS = 64,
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
    float start_angle;  // degrees
    float end_angle;    // degrees
    float width;
    gfx_color color;
} fx_arc_t;

typedef struct {
    const char* texture_path;
    tex_handle_t texture;
    bool use_existing_texture;
    int frame_w;
    int frame_h;
    int start_col;
    int start_row;
    int frame_count;
    float fps;
    gfx_vec2 pos;
    gfx_vec2 origin;
    float rotation_deg;
    gfx_color tint;
} fx_sprite_anim_desc_t;

typedef struct {
    bool active;
    tex_handle_t tex;
    bool owns_tex;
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

typedef enum {
    FX_PRESET_DROP_DUST = 0,
    FX_PRESET_COUNT
} fx_preset_t;

// Lines
void fx_lines_clear(void);
bool fx_line_push(gfx_vec2 a, gfx_vec2 b, float width, gfx_color color);
size_t fx_line_count(void);
const fx_line_t* fx_line_at(size_t idx);

// Circles
void fx_circles_clear(void);
bool fx_circle_push(gfx_vec2 center, float radius, float width, gfx_color color, bool filled);
size_t fx_circle_count(void);
const fx_circle_t* fx_circle_at(size_t idx);

// Arcs
void fx_arcs_clear(void);
bool fx_arc_push(gfx_vec2 center, float radius, float start_angle, float end_angle, float width, gfx_color color);
size_t fx_arc_count(void);
const fx_arc_t* fx_arc_at(size_t idx);

// Sprite one-shots
void fx_sprite_anims_tick(float dt);
bool fx_sprite_anim_spawn(const fx_sprite_anim_desc_t* desc);
size_t fx_sprite_anim_count(void);
const fx_sprite_anim_t* fx_sprite_anim_at(size_t idx);
bool fx_spawn_preset(fx_preset_t preset, gfx_vec2 pos);
const char* fx_preset_name(fx_preset_t preset);
bool fx_preset_from_name(const char* name, fx_preset_t* out);
