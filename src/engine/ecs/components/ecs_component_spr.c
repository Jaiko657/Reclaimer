#include "engine/ecs/components/ecs_components_engine.h"

#include "engine/core/asset/asset.h"

ecs_component_t CMP_SPR;
cmp_sprite_t cmp_spr[ECS_MAX_ENTITIES];

static void ecs_sprite_destroy_hook(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    if (!(ecs_mask[idx] & CMP_MASK(CMP_SPR))) return;
    if (asset_texture_valid(cmp_spr[idx].tex)) {
        asset_release_texture(cmp_spr[idx].tex);
        cmp_spr[idx].tex = TEX_HANDLE_INVALID;
    }
}

void ecs_component_spr_register(void)
{
    CMP_SPR = ecs_component_register("SPR");
    ecs_register_component_destroy_hook(CMP_SPR, ecs_sprite_destroy_hook);
}

void cmp_add_sprite_handle(ecs_entity_t e, tex_handle_t h, gfx_rect src, float ox, float oy, float rotation_deg)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    if (asset_texture_valid(h)) asset_addref_texture(h);
    cmp_spr[i] = (cmp_sprite_t){
        .tex = h,
        .src = src,
        .ox = ox,
        .oy = oy,
        .rotation_deg = rotation_deg,
        .fx = {
            .highlighted = false,
            .highlight_color = (gfx_color){ .r = 0.470588f, .g = 0.784314f, .b = 1.0f, .a = 1.0f },
            .highlight_base_color = (gfx_color){ .r = 0.470588f, .g = 0.784314f, .b = 1.0f, .a = 1.0f },
            .front = false,
            .highlight_thickness = 1,
        },
    };
    ecs_mask[i] |= CMP_MASK(CMP_SPR);
}

void cmp_add_sprite_path(ecs_entity_t e, const char* path, gfx_rect src, float ox, float oy, float rotation_deg)
{
    tex_handle_t h = asset_acquire_texture(path);
    cmp_add_sprite_handle(e, h, src, ox, oy, rotation_deg);
    asset_release_texture(h);
}
