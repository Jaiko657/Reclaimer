#include "engine/services/effects/effects_internal.h"
#include "engine/core/asset/asset.h"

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

    tex_handle_t tex = TEX_HANDLE_INVALID;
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
    fx.render_painters = desc->render_painters;
    fx.painter_offset = desc->painter_offset;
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
