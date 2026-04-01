#include "game/services/level/game_level_manager.h"

#include "engine/core/gfx/gfx.h"
#include "engine/renderer/renderer.h"

static int clamp_u8(float v)
{
    if (v < 0.0f) return 0;
    if (v > 255.0f) return 255;
    return (int)v;
}

static gfx_color with_alpha(int r, int g, int b, float alpha)
{
    return GFX_COLOR(r, g, b, clamp_u8(255.0f * alpha));
}

void game_ui_layer_level_transition(const render_view_t* view, void* data)
{
    (void)view;
    (void)data;

    level_transition_view_t transition;
    if (!game_level_manager_transition_view(&transition)) return;
    if (transition.content_alpha <= 0.0f) return;

    const int sw = gfx_screen_width();
    const int sh = gfx_screen_height();

    float content_w = (float)((sw < 560) ? sw - 48 : 512);
    if (content_w < 240.0f) content_w = 240.0f;
    const float content_x = ((float)sw - content_w) * 0.5f;
    const float content_y = ((float)sh - 98.0f) * 0.5f;
    const float alpha = transition.content_alpha;

    int title_fs = 30;
    int title_w = gfx_measure_text(transition.title, title_fs);
    while (title_fs > 18 && title_w > (int)content_w) {
        title_fs -= 2;
        title_w = gfx_measure_text(transition.title, title_fs);
    }
    const int title_x = (sw - title_w) / 2;
    const int title_y = (int)content_y;
    gfx_draw_text(transition.title, title_x + 2, title_y + 2, title_fs,
                  with_alpha(42, 45, 45, alpha * 0.45f));
    gfx_draw_text(transition.title, title_x, title_y, title_fs,
                  with_alpha(238, 252, 247, alpha));

    const int subtitle_fs = 18;
    const int subtitle_w = gfx_measure_text(transition.subtitle, subtitle_fs);
    const int subtitle_x = (sw - subtitle_w) / 2;
    const int subtitle_y = title_y + title_fs + 14;
    gfx_draw_text(transition.subtitle, subtitle_x, subtitle_y, subtitle_fs,
                  with_alpha(174, 188, 185, alpha));

    const float bar_w = content_w - 92.0f;
    const float bar_h = 8.0f;
    const float bar_x = content_x + 46.0f;
    const float bar_y = (float)(subtitle_y + subtitle_fs + 24);
    gfx_draw_rect((gfx_rect){ bar_x, bar_y, bar_w, bar_h },
                  with_alpha(92, 102, 101, alpha * 0.65f));
    gfx_draw_rect((gfx_rect){ bar_x, bar_y, bar_w * transition.progress, bar_h },
                  with_alpha(105, 224, 196, alpha));

    const float scan_x = bar_x + bar_w * transition.progress;
    gfx_draw_rect((gfx_rect){ scan_x - 2.0f, bar_y - 4.0f, 4.0f, bar_h + 8.0f },
                  with_alpha(235, 255, 248, alpha * (0.65f + 0.25f * transition.progress)));

    if (transition.waiting_for_ready) {
        const char* wait_text = "Taking longer than usual";
        const int wait_fs = 14;
        const int wait_w = gfx_measure_text(wait_text, wait_fs);
        const int wait_x = (sw - wait_w) / 2;
        const int wait_y = (int)(bar_y + bar_h + 14.0f);
        gfx_draw_text(wait_text, wait_x, wait_y, wait_fs,
                      with_alpha(178, 195, 190, alpha * 0.9f));
    }
}
