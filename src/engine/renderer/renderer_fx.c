#include "engine/renderer/renderer_internal.h"
#include "engine/services/effects/effects_internal.h"
#include "engine/core/asset/asset_renderer_internal.h"

#include <math.h>

void draw_effect_lines(const render_view_t* view, painter_queue_ctx_t* painter_ctx)
{
    if (!view) return;

    size_t sprite_count = fx_sprite_anim_count();
    for (size_t i = 0; i < sprite_count; ++i) {
        const fx_sprite_anim_t* fx = fx_sprite_anim_at(i);
        if (!fx || !fx->active) continue;

        gfx_rect bounds = {
            .x = fx->dst.x - fx->origin.x,
            .y = fx->dst.y - fx->origin.y,
            .w = fx->dst.w,
            .h = fx->dst.h,
        };
        if (!rects_intersect(bounds, view->padded_view)) continue;

        const gfx_texture* tex = asset_lookup_texture(fx->tex);
        if (!tex) continue;
        if (fx->render_painters && painter_ctx && painter_ctx->queue) {
            float key = fx->dst.y + fx->painter_offset;
            int seq = (int)painter_ctx->queue->size;
            ecs_sprite_view_t v = {
                .tex = fx->tex,
                .src = fx->src,
                .x = fx->dst.x,
                .y = fx->dst.y,
                .ox = fx->origin.x,
                .oy = fx->origin.y,
                .rotation_deg = fx->rotation_deg,
                .alpha = 1.0f,
                .tint = fx->tint,
            };
            Item item = { .v = v, .key = key, .seq = seq };
            painter_queue_push(painter_ctx, item);
        } else {
            gfx_draw_texture_pro(tex, fx->src, fx->dst, fx->origin, fx->rotation_deg, fx->tint);
        }
    }

    size_t count = fx_line_count();
    if (count == 0) return;

    for (size_t i = 0; i < count; ++i) {
        const fx_line_t* line = fx_line_at(i);
        if (!line) continue;

        float minx = fminf(line->a.x, line->b.x);
        float miny = fminf(line->a.y, line->b.y);
        float maxx = fmaxf(line->a.x, line->b.x);
        float maxy = fmaxf(line->a.y, line->b.y);
        gfx_rect bounds = { minx, miny, maxx - minx, maxy - miny };
        if (!rects_intersect(bounds, view->padded_view)) continue;

        float width = (line->width > 0.0f) ? line->width : 1.0f;
        gfx_draw_line(
            (gfx_vec2){ .x = line->a.x, .y = line->a.y  },
            (gfx_vec2){ .x = line->b.x, .y = line->b.y  },
            width,
            line->color
        );
    }
}
