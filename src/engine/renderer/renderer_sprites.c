#include "engine/renderer/renderer_internal.h"
#include "engine/world/world_areas.h"
#include "engine/services/visibility/visibility.h"
#include "engine/services/room_entity_map/room_entity_map.h"
#include "engine/services/effects/effects_internal.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/ecs/core/ecs_core.h"

static const float FRONT_KEY_BIAS = 1000000.0f;

void enqueue_ecs_sprites(const render_view_t* view, painter_queue_ctx_t* painter_ctx)
{
    if (!view || !painter_ctx || !painter_ctx->queue) return;

    const world_areas_t* areas = world_areas_get();
    if (!areas) return;

    for (int ri = 0; ri < areas->room_count; ++ri) {
        int room_id = areas->rooms[ri].id;
        float alpha = visibility_get_room_alpha(room_id);
        if (alpha <= 0.0f) continue;

        const room_entity_list_t* list = room_entity_map_get(room_id);
        if (!list) continue;

        for (int i = 0; i < list->count; ++i) {
            int e = list->entity_idx[i];
            if (!ecs_alive_idx(e)) continue;
            if ((ecs_mask[e] & (CMP_MASK(CMP_POS) | CMP_MASK(CMP_SPR))) != (CMP_MASK(CMP_POS) | CMP_MASK(CMP_SPR))) continue;

            ecs_sprite_view_t v = {
                .tex   = cmp_spr[e].tex,
                .src   = cmp_spr[e].src,
                .x     = cmp_pos[e].x,
                .y     = cmp_pos[e].y,
                .ox    = cmp_spr[e].ox,
                .oy    = cmp_spr[e].oy,
                .rotation_deg = cmp_spr[e].rotation_deg,
                .alpha = alpha,
                .tint = GFX_WHITE,
                .highlighted         = cmp_spr[e].fx.highlighted,
                .highlight_color     = cmp_spr[e].fx.highlight_color,
                .front               = cmp_spr[e].fx.front,
                .highlight_thickness = cmp_spr[e].fx.highlight_thickness,
            };
            {
                float sx = 0.0f;
                float sy = 0.0f;
                if (fx_entity_shake_offset(handle_from_index(e), &sx, &sy)) {
                    v.x += sx;
                    v.y += sy;
                }
            }

            gfx_rect bounds = sprite_bounds(&v);
            if (!rects_intersect(bounds, view->padded_view)) continue;

            float feetY = bounds.y + bounds.h;
            float key = feetY;
            if (v.front) key += FRONT_KEY_BIAS;
            Item item = { .v = v, .key = key, .seq = (int)painter_ctx->queue->size };
            painter_queue_push(painter_ctx, item);
        }
    }
}
