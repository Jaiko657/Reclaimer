#include "game/game_manager.h"
#include "game/ui/ui_internal.h"

#include "engine/core/gfx/gfx.h"
#include "engine/renderer/renderer.h"

static gfx_color color_alpha(gfx_color c, float alpha)
{
    if (alpha < 0.0f) alpha = 0.0f;
    if (alpha > 1.0f) alpha = 1.0f;
    c.a *= alpha;
    return c;
}

void game_ui_layer_game_over(const render_view_t* view, void* data)
{
    (void)view;
    (void)data;

    if (!game_manager_is_game_over()) return;

    game_over_view_t go = game_manager_game_over_view();
    const int sw = gfx_screen_width();
    const int sh = gfx_screen_height();
    gfx_rect screen = { 0.0f, 0.0f, (float)sw, (float)sh };

    gfx_draw_rect(screen, GFX_COLOR(8, 0, 0, (int)(go.overlay_alpha * 255.0f)));

    float pulse = 0.45f + go.red_pulse * 0.35f;
    gfx_draw_rect(screen, GFX_COLOR(120, 0, 0, (int)(go.overlay_alpha * pulse * 85.0f)));

    const char* title = "GAME OVER";
    const int title_fs = 62;
    const int title_w = gfx_measure_text(title, title_fs);
    const int title_x = (sw - title_w) / 2;
    const int title_y = (int)((float)sh * 0.42f);

    gfx_color shadow = color_alpha(GFX_COLOR(20, 0, 0, 255), go.title_alpha);
    gfx_color red = color_alpha(GFX_COLOR(235, 24, 34, 255), go.title_alpha);
    gfx_draw_text(title, title_x + 4, title_y + 4, title_fs, shadow);
    gfx_draw_text(title, title_x, title_y, title_fs, red);

    int next_y = title_y + title_fs + 28;
    if (go.subtitle && go.subtitle[0]) {
        const int subtitle_fs = 22;
        const int subtitle_w = gfx_measure_text(go.subtitle, subtitle_fs);
        const int subtitle_x = (sw - subtitle_w) / 2;
        gfx_color subtitle_shadow = color_alpha(GFX_COLOR(15, 0, 0, 255), go.title_alpha);
        gfx_color subtitle_fg = color_alpha(GFX_COLOR(245, 185, 185, 255), go.title_alpha);
        gfx_draw_text(go.subtitle, subtitle_x + 2, next_y + 2, subtitle_fs, subtitle_shadow);
        gfx_draw_text(go.subtitle, subtitle_x, next_y, subtitle_fs, subtitle_fg);
        next_y += subtitle_fs + 18;
    }

    if (go.show_retry_prompt) {
        const char* prompt = "Press movement key to retry";
        const int prompt_fs = 24;
        const int prompt_w = gfx_measure_text(prompt, prompt_fs);
        const int prompt_x = (sw - prompt_w) / 2;
        const int prompt_y = next_y;
        gfx_color prompt_shadow = color_alpha(GFX_COLOR(15, 0, 0, 255), go.retry_prompt_alpha);
        gfx_color prompt_fg = color_alpha(GFX_COLOR(245, 220, 220, 255), go.retry_prompt_alpha);
        gfx_draw_text(prompt, prompt_x + 2, prompt_y + 2, prompt_fs, prompt_shadow);
        gfx_draw_text(prompt, prompt_x, prompt_y, prompt_fs, prompt_fg);
    }
}
