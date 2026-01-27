#include "engine/renderer/renderer_internal.h"
#include "engine/world/world_areas.h"
#include "engine/runtime/visibility.h"

#include <math.h>

static const float FRONT_KEY_BIAS = 1000000.0f;

void enqueue_ecs_sprites(const render_view_t* view, painter_queue_ctx_t* painter_ctx)
{
    if (!view || !painter_ctx || !painter_ctx->queue) return;
    for (ecs_sprite_iter_t it = ecs_sprites_begin(); ; ) {
        ecs_sprite_view_t v;
        if (!ecs_sprites_next(&it, &v)) break;

        gfx_rect bounds = sprite_bounds(&v);
        if (!rects_intersect(bounds, view->padded_view)) continue;

        float alpha = visibility_get_room_alpha(world_areas_room_at_point(v.x, v.y));
        if (alpha <= 0.0f) continue;
        v.alpha = alpha;

        float feetY = v.y - v.oy + fabsf(v.src.h);
        float key = feetY;
        if (v.front) key += FRONT_KEY_BIAS;
        Item item = { .v = v, .key = key, .seq = (int)painter_ctx->queue->size };
        painter_queue_push(painter_ctx, item);
    }
}
