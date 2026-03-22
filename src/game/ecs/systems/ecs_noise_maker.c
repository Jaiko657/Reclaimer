#include "game/ecs/ecs_game.h"

#include <math.h>
#include <stdio.h>

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/core/input/input_engine_actions.h"
#include "engine/prefab/loading/pf_loading.h"
#include "engine/services/effects/fx_anim_library.h"
#include "engine/services/toast/toast.h"
#include "engine/tiled/tiled_types.h"
#include "engine/world/world_areas.h"
#include "engine/world/world_query.h"
#include "game/ecs/helpers/ecs_player_helpers.h"
#include "game/game_actions.h"
#include "game/game_fx_ids.h"
#include "game/game_manager.h"
#include "game/player_tools.h"

static const float NOISE_MAKER_PICKUP_DIST = 22.0f;
static const float NOISE_MAKER_ACTIVE_SEC = 3.0f;
static const float NOISE_MAKER_DROP_OFFSET = 14.0f;
static const float NOISE_MAKER_DROP_SPEED = 80.0f;
static const float NOISE_MAKER_PULSE_FX_SEC = 0.22f;
static const float NOISE_MAKER_COOLDOWN_AFTER_LAST_PULSE_SEC = 1.0f;
static const float NOISE_MAKER_PLACE_HX = 4.0f;
static const float NOISE_MAKER_PLACE_HY = 4.0f;
static const gfx_rect NOISE_MAKER_SPR_DISABLED = { 0.0f, 0.0f, 16.0f, 16.0f };
static const gfx_rect NOISE_MAKER_SPR_WARMING  = { 0.0f, 16.0f, 16.0f, 16.0f };
static const gfx_rect NOISE_MAKER_SPR_ACTIVE   = { 0.0f, 32.0f, 16.0f, 16.0f };

static gfx_rect noise_maker_sprite_for_state(noise_maker_state_t state)
{
    switch (state) {
        case NOISE_MAKER_STATE_WARMING_UP: return NOISE_MAKER_SPR_WARMING;
        case NOISE_MAKER_STATE_ACTIVE:     return NOISE_MAKER_SPR_ACTIVE;
        case NOISE_MAKER_STATE_DISABLED:   return NOISE_MAKER_SPR_DISABLED;
    }
    return NOISE_MAKER_SPR_DISABLED;
}

static void noise_maker_sync_sprite(int idx)
{
    if (idx < 0) return;
    if ((ecs_mask[idx] & (CMP_MASK(CMP_NOISE_MAKER) | CMP_MASK(CMP_SPR)))
        != (CMP_MASK(CMP_NOISE_MAKER) | CMP_MASK(CMP_SPR))) {
        return;
    }
    cmp_spr[idx].src = noise_maker_sprite_for_state(cmp_noise_maker[idx].state);
}

static void noise_maker_sync_highlight(int idx)
{
    if (idx < 0) return;
    if ((ecs_mask[idx] & (CMP_MASK(CMP_NOISE_MAKER) | CMP_MASK(CMP_SPR)))
        != (CMP_MASK(CMP_NOISE_MAKER) | CMP_MASK(CMP_SPR))) {
        return;
    }

    cmp_sprite_t* spr = &cmp_spr[idx];
    float t = cmp_noise_maker[idx].pulse_fx_timer_sec / NOISE_MAKER_PULSE_FX_SEC;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;

    if (t <= 0.0f) {
        spr->fx.highlighted = false;
        spr->fx.front = false;
        spr->fx.highlight_thickness = 1;
        spr->fx.highlight_color = spr->fx.highlight_base_color;
        return;
    }

    spr->fx.highlighted = true;
    spr->fx.front = true;
    spr->fx.highlight_thickness = 2;
    spr->fx.highlight_color = GFX_COLOR(255, 96, 96, (int)(55.0f + (100.0f * t)));
}

static void facing_to_unit_vector(facing_t dir, float* out_x, float* out_y)
{
    static const float k = 0.70710678f;
    float x = 0.0f;
    float y = 1.0f;

    switch (dir) {
        case DIR_NORTH:     x = 0.0f; y = -1.0f; break;
        case DIR_NORTHEAST: x =  k;   y = -k;    break;
        case DIR_EAST:      x = 1.0f; y = 0.0f;  break;
        case DIR_SOUTHEAST: x =  k;   y =  k;    break;
        case DIR_SOUTH:     x = 0.0f; y = 1.0f;  break;
        case DIR_SOUTHWEST: x = -k;   y =  k;    break;
        case DIR_WEST:      x = -1.0f; y = 0.0f; break;
        case DIR_NORTHWEST: x = -k;   y = -k;    break;
    }

    if (out_x) *out_x = x;
    if (out_y) *out_y = y;
}

static void noise_maker_emit_from_idx(int idx)
{
    if (idx < 0) return;
    if ((ecs_mask[idx] & (CMP_MASK(CMP_NOISE_MAKER) | CMP_MASK(CMP_POS)))
        != (CMP_MASK(CMP_NOISE_MAKER) | CMP_MASK(CMP_POS))) {
        return;
    }

    location_area_t area = world_areas_location_at_point(cmp_pos[idx].x, cmp_pos[idx].y);
    ai_hearing_emit_noise(cmp_pos[idx].x, cmp_pos[idx].y, area, cmp_noise_maker[idx].room_hops);
    cmp_noise_maker[idx].pulse_fx_timer_sec = NOISE_MAKER_PULSE_FX_SEC;
    noise_maker_sync_highlight(idx);
    (void)fx_anim_library_spawn(GAME_FX_NOISE_PULSE, (gfx_vec2){ cmp_pos[idx].x, cmp_pos[idx].y });
}

static bool rects_overlap(float ax, float ay, float ahx, float ahy,
                          float bx, float by, float bhx, float bhy)
{
    return fabsf(ax - bx) < (ahx + bhx) && fabsf(ay - by) < (ahy + bhy);
}

static bool noise_maker_spawn_blocked_by_entity(int player_idx, float drop_x, float drop_y)
{
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if (i == player_idx) {
            if ((ecs_mask[i] & (CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL)))
                != (CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL))) {
                continue;
            }
        } else if ((ecs_mask[i] & (CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL))) !=
                   (CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL))) {
            continue;
        }

        if (rects_overlap(drop_x, drop_y, NOISE_MAKER_PLACE_HX, NOISE_MAKER_PLACE_HY,
                          cmp_pos[i].x, cmp_pos[i].y, cmp_col[i].hx, cmp_col[i].hy)) {
            return true;
        }
    }

    return false;
}

static bool noise_maker_can_spawn_at(int player_idx, float drop_x, float drop_y)
{
    if (!world_is_walkable_rect_px(drop_x, drop_y, NOISE_MAKER_PLACE_HX, NOISE_MAKER_PLACE_HY)) {
        return false;
    }

    if (noise_maker_spawn_blocked_by_entity(player_idx, drop_x, drop_y)) {
        return false;
    }

    return true;
}

static bool noise_maker_spawn_at_player(int player_idx)
{
    char x_buf[32];
    char y_buf[32];
    char delay_buf[16];
    char active_buf[16];
    char hops_buf[16];
    char dir_buf[16];

    facing_t dir = DIR_SOUTH;
    float fx = 0.0f;
    float fy = 1.0f;
    if ((ecs_mask[player_idx] & CMP_MASK(CMP_VEL)) != 0) {
        dir = cmp_vel[player_idx].facing.facingDir;
    }
    facing_to_unit_vector(dir, &fx, &fy);

    const float drop_x = cmp_pos[player_idx].x + (fx * NOISE_MAKER_DROP_OFFSET);
    const float drop_y = cmp_pos[player_idx].y + (fy * NOISE_MAKER_DROP_OFFSET);

    if (!noise_maker_can_spawn_at(player_idx, drop_x, drop_y)) {
        ui_toast(0.9f, "Cannot place thumper there");
        return false;
    }

    snprintf(x_buf, sizeof(x_buf), "%.2f", drop_x);
    snprintf(y_buf, sizeof(y_buf), "%.2f", drop_y);
    snprintf(delay_buf, sizeof(delay_buf), "%d", player_tools_noisemaker_delay_seconds());
    snprintf(active_buf, sizeof(active_buf), "%.2f", NOISE_MAKER_ACTIVE_SEC);
    snprintf(hops_buf, sizeof(hops_buf), "%d", player_tools_noisemaker_room_hops());
    snprintf(dir_buf, sizeof(dir_buf), "%d", (int)dir);

    tiled_property_t props[] = {
        { .name = "x", .value = x_buf },
        { .name = "y", .value = y_buf },
        { .name = "NOISE_MAKER.delay_sec", .value = delay_buf },
        { .name = "NOISE_MAKER.active_sec", .value = active_buf },
        { .name = "NOISE_MAKER.room_hops", .value = hops_buf },
        { .name = "NOISE_MAKER.initial_state", .value = "warming_up" },
        { .name = "VEL.dir", .value = dir_buf },
    };
    tiled_object_t obj = {
        .x = drop_x,
        .y = drop_y,
        .property_count = sizeof(props) / sizeof(props[0]),
        .properties = props,
    };

    ecs_entity_t ent = pf_spawn_entity_from_path("assets/prefabs/noise_maker.ent", &obj);
    if (!ecs_alive_handle(ent)) return false;
    {
        int noise_idx = ent_index_checked(ent);
        if (noise_idx >= 0 && (ecs_mask[noise_idx] & CMP_MASK(CMP_VEL)) != 0) {
            cmp_vel[noise_idx].x = fx * NOISE_MAKER_DROP_SPEED;
            cmp_vel[noise_idx].y = fy * NOISE_MAKER_DROP_SPEED;
        }
        noise_maker_sync_sprite(noise_idx);
    }

    player_tools_noisemaker_mark_deployed(ent);
    ui_toast(0.9f, "Thumper placed: %ds / %d door%s",
             player_tools_noisemaker_delay_seconds(),
             player_tools_noisemaker_room_hops(),
             player_tools_noisemaker_room_hops() == 1 ? "" : "s");
    return true;
}

static bool player_in_pickup_range(int player_idx, int noise_idx)
{
    if (player_idx < 0 || noise_idx < 0) return false;
    if ((ecs_mask[player_idx] & CMP_MASK(CMP_POS)) == 0) return false;
    if ((ecs_mask[noise_idx] & CMP_MASK(CMP_POS)) == 0) return false;

    const float dx = cmp_pos[noise_idx].x - cmp_pos[player_idx].x;
    const float dy = cmp_pos[noise_idx].y - cmp_pos[player_idx].y;
    return ((dx * dx) + (dy * dy)) <= (NOISE_MAKER_PICKUP_DIST * NOISE_MAKER_PICKUP_DIST);
}

static int find_pickupable_noise_maker_near_player(int player_idx)
{
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & (CMP_MASK(CMP_NOISE_MAKER) | CMP_MASK(CMP_POS)))
            != (CMP_MASK(CMP_NOISE_MAKER) | CMP_MASK(CMP_POS))) {
            continue;
        }
        if (cmp_noise_maker[i].state != NOISE_MAKER_STATE_DISABLED) continue;
        if (player_in_pickup_range(player_idx, i)) return i;
    }
    return -1;
}

static bool active_noise_maker_near_player(int player_idx)
{
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & (CMP_MASK(CMP_NOISE_MAKER) | CMP_MASK(CMP_POS)))
            != (CMP_MASK(CMP_NOISE_MAKER) | CMP_MASK(CMP_POS))) {
            continue;
        }
        if (cmp_noise_maker[i].state == NOISE_MAKER_STATE_DISABLED) continue;
        if (player_in_pickup_range(player_idx, i)) return true;
    }
    return false;
}

static void noise_maker_try_pickup(int player_idx)
{
    int noise_idx = find_pickupable_noise_maker_near_player(player_idx);
    if (noise_idx < 0) {
        if (active_noise_maker_near_player(player_idx)) {
            ui_toast(0.7f, "Thumper still active");
        }
        return;
    }

    ecs_entity_t noise = handle_from_index(noise_idx);
    player_tools_noisemaker_mark_picked_up();
    ecs_destroy(noise);
    ui_toast(0.8f, "Thumper picked up");
}

static void sys_noise_maker_input_impl(const input_t* in)
{
    if (!in) return;
    if (game_manager_should_block_input()) return;
    if (!player_tools_is_selected(PLAYER_TOOL_NOISEMAKER)) return;

    ecs_entity_t player = ecs_find_player();
    int player_idx = ent_index_checked(player);
    if (player_idx < 0 || (ecs_mask[player_idx] & CMP_MASK(CMP_POS)) == 0) return;

    if (input_pressed(in, ACT_MOUSE_L)) {
        player_tools_noisemaker_cycle_delay();
    }
    if (input_pressed(in, ACT_MOUSE_R)) {
        player_tools_noisemaker_cycle_room_hops();
    }

    if (input_pressed(in, ACT_INTERACT)) {
        noise_maker_try_pickup(player_idx);
    }

    if (!input_pressed(in, ACT_TOOL_USE)) return;

    if (player_tools_noisemaker_is_carried()) {
        noise_maker_spawn_at_player(player_idx);
    }
}

static void sys_noise_maker_tick_impl(float dt)
{
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_NOISE_MAKER)) == 0) continue;

        cmp_noise_maker_t* noise = &cmp_noise_maker[i];
        if (noise->pulse_fx_timer_sec > 0.0f) {
            noise->pulse_fx_timer_sec -= dt;
            if (noise->pulse_fx_timer_sec < 0.0f) noise->pulse_fx_timer_sec = 0.0f;
        }
        noise_maker_sync_sprite(i);
        noise_maker_sync_highlight(i);
        switch (noise->state) {
            case NOISE_MAKER_STATE_WARMING_UP:
                noise->state_timer_sec -= dt;
                if (noise->state_timer_sec <= 0.0f) {
                    noise->state = NOISE_MAKER_STATE_ACTIVE;
                    noise->state_timer_sec = noise->active_sec;
                    noise->pulse_timer_sec = noise->pulse_interval_sec;
                    noise_maker_emit_from_idx(i);
                    noise_maker_sync_sprite(i);
                }
                break;

            case NOISE_MAKER_STATE_ACTIVE:
                noise->state_timer_sec -= dt;
                noise->pulse_timer_sec -= dt;
                while (noise->pulse_timer_sec <= 0.0f && noise->state_timer_sec > 0.0f) {
                    noise_maker_emit_from_idx(i);
                    noise->pulse_timer_sec += noise->pulse_interval_sec;
                }
                if (noise->state_timer_sec <= 0.0f) {
                    if (noise->pulse_fx_timer_sec > 0.0f) {
                        noise->state_timer_sec = -NOISE_MAKER_COOLDOWN_AFTER_LAST_PULSE_SEC;
                    } else {
                        noise->state = NOISE_MAKER_STATE_DISABLED;
                        noise->state_timer_sec = 0.0f;
                        noise->pulse_timer_sec = 0.0f;
                        noise_maker_sync_sprite(i);
                    }
                }
                break;

            case NOISE_MAKER_STATE_DISABLED:
                break;
        }
    }
}

SYSTEMS_ADAPT_INPUT(sys_noise_maker_input_adapt, sys_noise_maker_input_impl)
SYSTEMS_ADAPT_DT(sys_noise_maker_tick_adapt, sys_noise_maker_tick_impl)
