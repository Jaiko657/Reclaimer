#include "game/debug/overlays/game_debug_door_state_overlay.h"

#include "engine/ecs/core/ecs_core.h"
#include "engine/renderer/renderer_internal.h"
#include "engine/world/world_areas.h"
#include "game/services/doors/door_registry.h"
#include "game/ecs/ecs_game.h"

#if DEBUG_BUILD

static bool g_show_door_state_overlay = false;

void game_debug_door_state_overlay_set(bool v) { g_show_door_state_overlay = v; }
bool game_debug_door_state_overlay_get(void) { return g_show_door_state_overlay; }

static gfx_color door_state_color_for_connector(int connector_id)
{
    door_plan_record_t record;
    if (!door_registry_get(connector_id, &record) || !ecs_alive_handle(record.door_entity)) {
        return GFX_COLOR(128, 128, 128, 170);
    }

    int idx = ent_index_checked(record.door_entity);
    if (idx < 0 || (ecs_mask[idx] & CMP_MASK(CMP_DOOR)) == 0) {
        return GFX_COLOR(128, 128, 128, 170);
    }

    const cmp_door_t* d = &cmp_door[idx];
    if (d->locked) return GFX_COLOR(235, 50, 50, 210);           // locked
    if (d->state != DOOR_CLOSED) return GFX_COLOR(55, 120, 255, 210); // opening/open/closing
    return GFX_COLOR(45, 220, 80, 210);                           // unlocked + closed
}

void draw_game_debug_door_state_overlay(const render_view_t* view)
{
    if (!g_show_door_state_overlay || !view) return;

    const world_areas_t* areas = world_areas_get();
    if (!areas) return;

    for (int i = 0; i < areas->door_count; ++i) {
        const area_door_t* d = &areas->doors[i];
        gfx_rect rect = { d->rect_x, d->rect_y, d->rect_w, d->rect_h };
        if (!rects_intersect(rect, view->padded_view)) continue;

        gfx_color c = door_state_color_for_connector(i);
        gfx_color fill = c;
        fill.a = (unsigned char)(c.a > 120 ? c.a - 120 : c.a);
        gfx_draw_rect(rect, fill);
        gfx_draw_rect_lines(rect, c);
    }
}

void game_overlay_door_state_overlay(const render_view_t* view, void* data)
{
    (void)data;
    draw_game_debug_door_state_overlay(view);
}

#endif

