#pragma once

/* Public effects API — game and general engine callers.
 * For iteration / draw structs (fx_line_at, fx_sprite_anim_t, shake offset), see effects_internal.h. */

#include <stdbool.h>
#include <stddef.h>
#include "engine/core/gfx/gfx.h"
#include "engine/core/asset/tex_handle.h"
#include "engine/ecs/ecs.h"

typedef struct {
    const char* texture_path;
    tex_handle_t texture;
    bool use_existing_texture;
    bool render_painters;
    float painter_offset;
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

void fx_lines_clear(void);
void fx_circles_clear(void);
void fx_arcs_clear(void);
void fx_sprite_anims_tick(float dt);
void fx_entity_shakes_tick(float dt);

bool fx_line_push(gfx_vec2 a, gfx_vec2 b, float width, gfx_color color);
bool fx_circle_push(gfx_vec2 center, float radius, float width, gfx_color color, bool filled);
bool fx_arc_push(gfx_vec2 center, float radius, float start_angle, float end_angle, float width, gfx_color color);

bool fx_sprite_anim_spawn(const fx_sprite_anim_desc_t* desc);

bool fx_entity_shake_start(ecs_entity_t entity, float duration_sec, float amplitude_px, float frequency_hz);
