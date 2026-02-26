#include "engine/services/effects/effects.h"
#include "engine/core/asset/asset.h"

#include <string.h>

// Lines
static fx_line_t g_lines[FX_MAX_LINES];
static size_t g_line_count = 0;

void fx_lines_clear(void)
{
    g_line_count = 0;
}

bool fx_line_push(gfx_vec2 a, gfx_vec2 b, float width, gfx_color color)
{
    if (g_line_count >= FX_MAX_LINES) return false;
    g_lines[g_line_count++] = (fx_line_t){
        .a = a,
        .b = b,
        .width = width,
        .color = color,
    };
    return true;
}

size_t fx_line_count(void)
{
    return g_line_count;
}

const fx_line_t* fx_line_at(size_t idx)
{
    if (idx >= g_line_count) return NULL;
    return &g_lines[idx];
}

// Circles
static fx_circle_t g_circles[FX_MAX_CIRCLES];
static size_t g_circle_count = 0;

void fx_circles_clear(void)
{
    g_circle_count = 0;
}

bool fx_circle_push(gfx_vec2 center, float radius, float width, gfx_color color, bool filled)
{
    if (g_circle_count >= FX_MAX_CIRCLES) return false;
    g_circles[g_circle_count++] = (fx_circle_t){
        .center = center,
        .radius = radius,
        .width = width,
        .color = color,
        .filled = filled,
    };
    return true;
}

size_t fx_circle_count(void)
{
    return g_circle_count;
}

const fx_circle_t* fx_circle_at(size_t idx)
{
    if (idx >= g_circle_count) return NULL;
    return &g_circles[idx];
}

// Arcs
static fx_arc_t g_arcs[FX_MAX_ARCS];
static size_t g_arc_count = 0;

void fx_arcs_clear(void)
{
    g_arc_count = 0;
}

bool fx_arc_push(gfx_vec2 center, float radius, float start_angle, float end_angle, float width, gfx_color color)
{
    if (g_arc_count >= FX_MAX_ARCS) return false;
    g_arcs[g_arc_count++] = (fx_arc_t){
        .center = center,
        .radius = radius,
        .start_angle = start_angle,
        .end_angle = end_angle,
        .width = width,
        .color = color,
    };
    return true;
}

size_t fx_arc_count(void)
{
    return g_arc_count;
}

const fx_arc_t* fx_arc_at(size_t idx)
{
    if (idx >= g_arc_count) return NULL;
    return &g_arcs[idx];
}

// Sprite one-shots
static fx_sprite_anim_t g_sprite_anims[FX_MAX_SPRITE_ANIMS];
static size_t g_sprite_anim_count = 0;

static void fx_sprite_anim_remove_at(size_t idx)
{
    if (idx >= g_sprite_anim_count) return;
    if (g_sprite_anims[idx].active &&
        g_sprite_anims[idx].owns_tex &&
        asset_texture_valid(g_sprite_anims[idx].tex)) {
        asset_release_texture(g_sprite_anims[idx].tex);
    }
    size_t last = g_sprite_anim_count - 1u;
    if (idx != last) g_sprite_anims[idx] = g_sprite_anims[last];
    g_sprite_anim_count = last;
}

void fx_sprite_anims_tick(float dt)
{
    if (dt < 0.0f) dt = 0.0f;
    size_t i = 0;
    while (i < g_sprite_anim_count) {
        fx_sprite_anim_t* fx = &g_sprite_anims[i];
        if (!fx->active || fx->frame_count <= 0 || fx->fps <= 0.0f) {
            fx_sprite_anim_remove_at(i);
            continue;
        }

        fx->age_sec += dt;
        int frame = (int)(fx->age_sec * fx->fps);
        if (frame >= fx->frame_count) {
            fx_sprite_anim_remove_at(i);
            continue;
        }

        fx->src.x = (float)((fx->start_col + frame) * fx->frame_w);
        fx->src.y = (float)(fx->start_row * fx->frame_h);
        ++i;
    }
}

bool fx_sprite_anim_spawn(const fx_sprite_anim_desc_t* desc)
{
    if (!desc) return false;
    if (desc->frame_w <= 0 || desc->frame_h <= 0 || desc->frame_count <= 0) return false;
    if (desc->fps <= 0.0f) return false;
    if (g_sprite_anim_count >= FX_MAX_SPRITE_ANIMS) return false;

    tex_handle_t tex = (tex_handle_t){0};
    bool owns_tex = false;
    if (desc->use_existing_texture) {
        tex = desc->texture;
        if (!asset_texture_valid(tex)) return false;
    } else {
        if (!desc->texture_path || !desc->texture_path[0]) return false;
        tex = asset_acquire_texture(desc->texture_path);
        if (!asset_texture_valid(tex)) return false;
        owns_tex = true;
    }

    fx_sprite_anim_t fx = {0};
    fx.active = true;
    fx.tex = tex;
    fx.owns_tex = owns_tex;
    fx.frame_w = desc->frame_w;
    fx.frame_h = desc->frame_h;
    fx.start_col = desc->start_col;
    fx.start_row = desc->start_row;
    fx.frame_count = desc->frame_count;
    fx.fps = desc->fps;
    fx.age_sec = 0.0f;
    fx.src = (gfx_rect){
        .x = (float)(desc->start_col * desc->frame_w),
        .y = (float)(desc->start_row * desc->frame_h),
        .w = (float)desc->frame_w,
        .h = (float)desc->frame_h,
    };
    fx.dst = (gfx_rect){
        .x = desc->pos.x,
        .y = desc->pos.y,
        .w = (float)desc->frame_w,
        .h = (float)desc->frame_h,
    };
    fx.origin = desc->origin;
    fx.rotation_deg = desc->rotation_deg;
    fx.tint = desc->tint;

    g_sprite_anims[g_sprite_anim_count++] = fx;
    return true;
}

size_t fx_sprite_anim_count(void)
{
    return g_sprite_anim_count;
}

const fx_sprite_anim_t* fx_sprite_anim_at(size_t idx)
{
    if (idx >= g_sprite_anim_count) return NULL;
    return &g_sprite_anims[idx];
}

const char* fx_preset_name(fx_preset_t preset)
{
    switch (preset) {
        case FX_PRESET_DROP_DUST: return "DROP_DUST";
        default: return "UNKNOWN";
    }
}

bool fx_preset_from_name(const char* name, fx_preset_t* out)
{
    if (!name || !out) return false;
    if (strcmp(name, "DROP_DUST") == 0 || strcmp(name, "drop_dust") == 0 ||
        strcmp(name, "dust") == 0) {
        *out = FX_PRESET_DROP_DUST;
        return true;
    }
    return false;
}

bool fx_spawn_preset(fx_preset_t preset, gfx_vec2 pos)
{
    switch (preset) {
        case FX_PRESET_DROP_DUST: {
            const fx_sprite_anim_desc_t desc = {
                .texture_path = "assets/images/dust.png",
                .frame_w = 32,
                .frame_h = 32,
                .start_col = 0,
                .start_row = 0,
                .frame_count = 5,
                .fps = 10.8f,
                .pos = pos,
                .origin = { .x = 16.0f, .y = 32.0f },
                .rotation_deg = 0.0f,
                .tint = GFX_WHITE,
            };
            return fx_sprite_anim_spawn(&desc);
        }
        default:
            return false;
    }
}
