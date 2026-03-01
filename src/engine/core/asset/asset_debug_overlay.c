#include "engine/core/asset/asset_debug_overlay.h"

#if DEBUG_BUILD

#include "engine/core/asset/asset.h"
#include "engine/core/gfx/gfx.h"

#include <stdio.h>

static bool g_show_asset_debug_overlay;

void asset_debug_overlay_set(bool v) { g_show_asset_debug_overlay = v; }
bool asset_debug_overlay_get(void) { return g_show_asset_debug_overlay; }

static void format_bytes(size_t bytes, char* out, size_t out_sz)
{
    const double kib = 1024.0;
    const double mib = kib * 1024.0;
    if (!out || out_sz == 0) return;
    if ((double)bytes >= mib) {
        snprintf(out, out_sz, "%.2f MiB", (double)bytes / mib);
    } else if ((double)bytes >= kib) {
        snprintf(out, out_sz, "%.1f KiB", (double)bytes / kib);
    } else {
        snprintf(out, out_sz, "%zu B", bytes);
    }
}

void asset_debug_overlay_draw(const render_view_t* view)
{
    (void)view;
    if (!g_show_asset_debug_overlay) return;

    asset_debug_stats_t stats;
    if (!asset_debug_get_stats(&stats)) return;

    char live_buf[32];
    char ref_buf[32];
    char cache_buf[32];
    char budget_buf[32];
    format_bytes(stats.live_gpu_bytes, live_buf, sizeof(live_buf));
    format_bytes(stats.referenced_gpu_bytes, ref_buf, sizeof(ref_buf));
    format_bytes(stats.cached_gpu_bytes, cache_buf, sizeof(cache_buf));
    format_bytes(stats.budget_bytes, budget_buf, sizeof(budget_buf));

    const int fs = 16;
    const int line_h = fs + 3;
    const char* title = "Assets";
    char line1[128];
    char line2[128];
    char line3[128];

    snprintf(line1, sizeof(line1), "VRAM est: %s / %s", live_buf, budget_buf);
    snprintf(line2, sizeof(line2), "Active: %u (%s)", stats.referenced_slots, ref_buf);
    snprintf(line3, sizeof(line3), "Cached: %u (%s) | Slots: %u", stats.cached_slots, cache_buf, stats.used_slots);

    int w0 = gfx_measure_text(title, fs);
    int w1 = gfx_measure_text(line1, fs);
    int w2 = gfx_measure_text(line2, fs);
    int w3 = gfx_measure_text(line3, fs);
    int tw = w0;
    if (w1 > tw) tw = w1;
    if (w2 > tw) tw = w2;
    if (w3 > tw) tw = w3;

    int x = gfx_screen_width() - tw - 16;
    int y = 32;
    gfx_draw_rect((gfx_rect){
        .x = (float)(x - 8),
        .y = (float)(y - 4),
        .w = (float)(tw + 16),
        .h = (float)(line_h * 4 + 8)
    }, GFX_COLOR(0, 0, 0, 160));

    gfx_draw_text(title, x, y, fs, GFX_RAYWHITE);
    gfx_draw_text(line1, x, y + line_h, fs, GFX_RAYWHITE);
    gfx_draw_text(line2, x, y + line_h * 2, fs, GFX_RAYWHITE);
    gfx_draw_text(line3, x, y + line_h * 3, fs, GFX_RAYWHITE);
}

void asset_debug_overlay_layer(const render_view_t* view, void* data)
{
    (void)data;
    asset_debug_overlay_draw(view);
}

#endif
