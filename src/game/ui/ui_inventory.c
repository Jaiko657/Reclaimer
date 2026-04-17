#include "engine/core/gfx/gfx.h"
#include "engine/renderer/renderer.h"
#include "engine/renderer/renderer_internal.h"
#include "engine/core/asset/asset.h"
#include "engine/core/asset/asset_renderer_internal.h"
#include "game/ecs/ecs_game.h"
#include "game/ui/ui_inventory_input.h"

#include <stdio.h>

#define ITEM_SRC_SIZE   32.0f
#define ITEM_DRAW_SIZE  48.0f
#define GRID_COLS       3
#define GRID_ROWS       2
#define CELL_PAD        24.0f
#define LABEL_FONT      18
#define TITLE_FONT      24

static bool inventory_get_texture(const gfx_texture** out_tex)
{
    static bool loaded = false;
    static tex_handle_t handle = {0};
    if (!loaded) {
        handle = asset_acquire_texture("assets/images/items.png");
        loaded = true;
    }
    if (!asset_texture_valid(handle)) return false;
    if (out_tex) *out_tex = asset_lookup_texture(handle);
    return true;
}

static int find_tardas_idx(void)
{
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & (CMP_MASK(CMP_TARDAS) | CMP_MASK(CMP_STORAGE))) != (CMP_MASK(CMP_TARDAS) | CMP_MASK(CMP_STORAGE))) continue;
        return i;
    }
    return -1;
}

void game_ui_layer_inventory(const render_view_t* view, void* data)
{
    (void)view;
    (void)data;
    if (!ui_inventory_is_visible()) return;

    const gfx_texture* tex = NULL;
    if (!inventory_get_texture(&tex)) return;

    int sw = gfx_screen_width();
    int sh = gfx_screen_height();

    // Dim the world.
    gfx_draw_rect((gfx_rect){ 0.0f, 0.0f, (float)sw, (float)sh }, GFX_COLOR(0, 0, 0, 180));

    float cell_w = ITEM_DRAW_SIZE + CELL_PAD;
    float cell_h = ITEM_DRAW_SIZE + CELL_PAD + (float)LABEL_FONT;
    float panel_w = cell_w * (float)GRID_COLS + 32.0f;
    float panel_h = cell_h * (float)GRID_ROWS + 64.0f + (float)TITLE_FONT;
    float panel_x = ((float)sw - panel_w) * 0.5f;
    float panel_y = ((float)sh - panel_h) * 0.5f;

    gfx_draw_rect((gfx_rect){ panel_x, panel_y, panel_w, panel_h }, GFX_COLOR(22, 30, 36, 230));
    gfx_draw_rect((gfx_rect){ panel_x, panel_y, panel_w, 2.0f }, GFX_COLOR(125, 140, 150, 255));
    gfx_draw_rect((gfx_rect){ panel_x, panel_y + panel_h - 2.0f, panel_w, 2.0f }, GFX_COLOR(125, 140, 150, 255));

    const char* title = "TARDAS";
    int tw = gfx_measure_text(title, TITLE_FONT);
    gfx_draw_text(title, (int)(panel_x + (panel_w - (float)tw) * 0.5f), (int)(panel_y + 12.0f),
                  TITLE_FONT, GFX_RAYWHITE);

    int tardas_idx = find_tardas_idx();
    int item_counts[ITEM_TYPE_COUNT] = {0};
    if (tardas_idx >= 0) {
        for (int t = 0; t < ITEM_TYPE_COUNT; ++t) {
            item_counts[t] = cmp_storage[tardas_idx].item_counts[t];
        }
    }

    float grid_x = panel_x + 16.0f;
    float grid_y = panel_y + 16.0f + (float)TITLE_FONT + 8.0f;

    for (int t = 0; t < ITEM_TYPE_COUNT && t < GRID_COLS * GRID_ROWS; ++t) {
        int col = t % GRID_COLS;
        int row = t / GRID_COLS;
        float cx = grid_x + (float)col * cell_w;
        float cy = grid_y + (float)row * cell_h;

        float src_x = (float)col * ITEM_SRC_SIZE;
        float src_y = (float)row * ITEM_SRC_SIZE;
        gfx_rect src = (gfx_rect){ src_x, src_y, ITEM_SRC_SIZE, ITEM_SRC_SIZE };
        gfx_rect dst = (gfx_rect){ cx, cy, ITEM_DRAW_SIZE, ITEM_DRAW_SIZE };
        gfx_vec2 origin = { 0.0f, 0.0f };
        gfx_draw_texture_pro(tex, src, dst, origin, 0.0f, GFX_WHITE);

        char buf[16];
        snprintf(buf, sizeof(buf), "%d", item_counts[t]);
        int bw = gfx_measure_text(buf, LABEL_FONT);
        gfx_draw_text(buf, (int)(cx + (ITEM_DRAW_SIZE - (float)bw) * 0.5f),
                      (int)(cy + ITEM_DRAW_SIZE + 4.0f),
                      LABEL_FONT, GFX_RAYWHITE);
    }
}
