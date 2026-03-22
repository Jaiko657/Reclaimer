#include "game/ui/ui_internal.h"
#include "engine/core/gfx/gfx.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/renderer/renderer.h"
#include "engine/renderer/renderer_internal.h"
#include "game/ecs/helpers/ecs_player_helpers.h"
#include "game/game_manager.h"
#include "game/player_tools.h"

#include <stdio.h>

static gfx_color ui_color_u8(int r, int g, int b, int a)
{
    return GFX_COLOR(r, g, b, a);
}

static void draw_hotbar_slot(float x, float y, float w, float h, const player_tool_view_t* view, bool selected, int slot_num)
{
    char slot_key[8];
    snprintf(slot_key, sizeof(slot_key), "%d", slot_num);

    gfx_color border = selected ? ui_color_u8(255, 214, 102, 255) : ui_color_u8(125, 140, 150, 255);
    gfx_color fill = selected ? ui_color_u8(35, 49, 58, 235) : ui_color_u8(22, 30, 36, 215);
    gfx_color key_fill = selected ? ui_color_u8(255, 214, 102, 255) : ui_color_u8(78, 92, 103, 255);
    gfx_color key_text = selected ? ui_color_u8(26, 28, 32, 255) : GFX_RAYWHITE;
    gfx_color meter_bg = ui_color_u8(50, 58, 65, 255);
    gfx_color meter_fill = selected ? ui_color_u8(120, 224, 193, 255) : ui_color_u8(96, 170, 208, 255);

    gfx_rect outer = gfx_rect_xywh(x, y, w, h);
    gfx_rect inner = gfx_rect_xywh(x + 2.0f, y + 2.0f, w - 4.0f, h - 4.0f);
    gfx_rect key_box = gfx_rect_xywh(x + 6.0f, y + 6.0f, 18.0f, 18.0f);
    gfx_draw_rect(outer, border);
    gfx_draw_rect(inner, fill);
    gfx_draw_rect(key_box, key_fill);
    gfx_draw_text(slot_key, (int)(x + 11.0f), (int)(y + 8.0f), 14, key_text);
    gfx_draw_text(view->short_label, (int)(x + 32.0f), (int)(y + 6.0f), 16, GFX_RAYWHITE);
    if (view->detail[0] != '\0') {
        gfx_draw_text(view->detail, (int)(x + 32.0f), (int)(y + 22.0f), 11, GFX_LIGHTGRAY);
    }

    if (view->meter_kind == PLAYER_TOOL_METER_CHARGE && view->meter_max > 0.0f) {
        float ratio = view->meter_value / view->meter_max;
        if (ratio < 0.0f) ratio = 0.0f;
        if (ratio > 1.0f) ratio = 1.0f;
        gfx_rect bg = gfx_rect_xywh(x + 8.0f, y + h - 10.0f, w - 16.0f, 8.0f);
        gfx_rect fg = gfx_rect_xywh(bg.x, bg.y, (bg.w * ratio), bg.h);
        gfx_draw_rect(bg, meter_bg);
        if (fg.w > 0.0f) gfx_draw_rect(fg, meter_fill);
    } else if (view->meter_kind == PLAYER_TOOL_METER_COUNT) {
        char count_buf[16];
        snprintf(count_buf, sizeof(count_buf), "x%d", view->count);
        gfx_draw_text(count_buf, (int)(x + w - 28.0f), (int)(y + h - 22.0f), 16, GFX_LIGHTGRAY);
    }
}

static void draw_hotbar(void)
{
    const float slot_w = 108.0f;
    const float slot_h = 44.0f;
    const float gap = 10.0f;
    const float total_w = ((float)PLAYER_TOOL_COUNT * slot_w) + ((float)(PLAYER_TOOL_COUNT - 1) * gap);
    const float x0 = ((float)gfx_screen_width() - total_w) * 0.5f;
    const float y = (float)gfx_screen_height() - slot_h - 14.0f;

    for (int i = 0; i < (int)PLAYER_TOOL_COUNT; ++i) {
        player_tool_view_t view;
        if (!player_tools_get_view((player_tool_id_t)i, &view)) continue;
        draw_hotbar_slot(x0 + ((slot_w + gap) * (float)i), y, slot_w, slot_h,
                         &view, player_tools_is_selected((player_tool_id_t)i), i + 1);
    }
}

static void draw_emp_preview(const render_view_t* view)
{
    player_tool_emp_preview_t preview;
    if (!player_tools_emp_get_preview(&preview) || !preview.visible) return;

    ecs_entity_t player = ecs_find_player();
    gfx_vec2 world_pos = {0};
    if (!ecs_get_position(player, &world_pos)) return;

    gfx_vec2 screen = gfx_world_to_screen(world_pos, &view->cam);
    float screen_radius = preview.radius * view->cam.zoom;
    if (screen_radius <= 1.0f) return;

    gfx_color fill = GFX_COLOR(96, 210, 255, 34);
    gfx_color ring = GFX_COLOR(120, 224, 255, 220);
    gfx_color arc = GFX_COLOR(255, 250, 180, 240);
    gfx_draw_circle(screen, screen_radius, fill);
    gfx_draw_circle_lines(screen, screen_radius, 2.0f, ring);
    gfx_draw_arc(screen, screen_radius + 4.0f, -90.0f,
                 -90.0f + (360.0f * preview.hold_ratio), 3.0f, arc);
}

void game_ui_layer_hud(const render_view_t* view, void* data)
{
    (void)data;
    if (game_manager_should_hide_hud()) return;
    draw_emp_preview(view);
    draw_hotbar();
}
