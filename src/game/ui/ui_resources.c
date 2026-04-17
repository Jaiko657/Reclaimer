#include "engine/core/gfx/gfx.h"
#include "engine/renderer/renderer.h"
#include "engine/renderer/renderer_internal.h"
#include "engine/core/asset/asset.h"
#include "engine/core/asset/asset_renderer_internal.h"
#include "game/ecs/ecs_game.h"
#include "game/ecs/helpers/ecs_player_helpers.h"
#include "game/ecs/helpers/ecs_storage_helpers.h"
#include "game/services/level/game_level_manager.h"
#include "game/game_manager.h"

#include <stdio.h>

// Source rects mirror the SPR src declared in each material_*.ent prefab,
// so the icon shown in the HUD is exactly the raw material graphic.
static const gfx_rect k_resource_src[RESOURCE_TYPE_COUNT] = {
    [RESOURCE_TYPE_FERUS]     = { 32.0f,  0.0f, 32.0f, 16.0f },
    [RESOURCE_TYPE_NON_FERUS] = {  0.0f,  0.0f, 32.0f, 16.0f },
    [RESOURCE_TYPE_PLASTIC]   = { 96.0f,  0.0f, 32.0f, 16.0f },
    [RESOURCE_TYPE_GLASS]     = { 64.0f,  0.0f, 32.0f, 16.0f },
    [RESOURCE_TYPE_BIO]       = {128.0f,  0.0f, 32.0f, 16.0f },
};

#define HUD_SCALE     2.0f
#define ICON_DRAW_W   (32.0f * HUD_SCALE)
#define ICON_DRAW_H   (16.0f * HUD_SCALE)
#define COUNT_GAP     8.0f
#define COUNT_RESERVE 36.0f
#define CELL_GAP      14.0f
#define CELL_W        (ICON_DRAW_W + COUNT_GAP + COUNT_RESERVE + CELL_GAP)
#define ROW_X         24
#define ROW_Y         24
#define LABEL_FONT    24

static bool resources_get_texture(const gfx_texture** out_tex)
{
    static bool loaded = false;
    static tex_handle_t handle = {0};
    if (!loaded) {
        handle = asset_acquire_texture("assets/images/resources.png");
        loaded = true;
    }
    if (!asset_texture_valid(handle)) return false;
    if (out_tex) *out_tex = asset_lookup_texture(handle);
    return true;
}

void game_ui_layer_resources(const render_view_t* view, void* data)
{
    (void)view;
    (void)data;
    if (game_manager_should_hide_hud()) return;
    if (game_level_manager_current_scene() != LEVEL_SCENE_HUB) return;

    const gfx_texture* tex = NULL;
    if (!resources_get_texture(&tex)) return;

    ecs_entity_t player = ecs_find_player();
    int counts[RESOURCE_TYPE_COUNT] = {0};
    if (!ecs_storage_get(player, counts, NULL)) return;

    const resource_type_t shown[] = {
        RESOURCE_TYPE_FERUS, RESOURCE_TYPE_NON_FERUS,
        RESOURCE_TYPE_PLASTIC, RESOURCE_TYPE_GLASS
    };
    const int n = (int)(sizeof(shown) / sizeof(shown[0]));

    for (int i = 0; i < n; ++i) {
        resource_type_t type = shown[i];
        float ix = (float)ROW_X + (float)i * CELL_W;
        gfx_rect dst = (gfx_rect){ .x = ix, .y = (float)ROW_Y, .w = ICON_DRAW_W, .h = ICON_DRAW_H };
        gfx_vec2 origin = { 0.0f, 0.0f };
        gfx_draw_texture_pro(tex, k_resource_src[type], dst, origin, 0.0f, GFX_WHITE);

        char buf[16];
        snprintf(buf, sizeof(buf), "%d", counts[type]);
        gfx_draw_text(buf, (int)(ix + ICON_DRAW_W + COUNT_GAP),
                      (int)((float)ROW_Y + (ICON_DRAW_H - (float)LABEL_FONT) * 0.5f),
                      LABEL_FONT, GFX_RAYWHITE);
    }
}
