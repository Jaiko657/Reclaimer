//==== FROM ecs_gravity_gun.c ====
#include "game/ecs/ecs_game.h"
#include "game/ecs/helpers/ecs_player_helpers.h"
#include "engine/ecs/ecs_render.h"
#include "engine/ecs/ecs_proximity.h"
#include "engine/core/input/input.h"
#include "engine/core/input/input_engine_actions.h"
#include "engine/services/toast/toast.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/services/effects/effects.h"
#include "engine/services/effects/fx_anim_library.h"
#include "game/game_fx_ids.h"
#include "engine/core/asset/asset.h"
#include "engine/renderer/renderer.h"
#include "engine/ecs/ecs_physics.h"
#include "engine/world/world_areas.h"
#include "game/game_actions.h"
#include "game/game_manager.h"
#include "game/player_tools.h"
#include "game/ecs/systems/ecs_gravity_gun_debug.h"
#include "engine/core/logger/logger.h"
#include <float.h>
#include <math.h>

enum { GUN_CHARGER_FLASH_TIME_MS = 750 };
static const float GUN_CHARGER_FLASH_TIME = 0.001f * (float)GUN_CHARGER_FLASH_TIME_MS;
static const float GUN_CHARGER_EJECT_DURATION = 0.30f;
static const float GUN_CHARGER_EJECT_SPEED = 60.0f;
static const float DROP_NOISE_HOPS_PER_MASS = 0.35f;
static const int   DROP_NOISE_HOPS_MAX = 4;
static const float DROP_IMPACT_MIN_SPEED = 55.0f;

typedef enum {
    GRAV_GUN_DROP_MANUAL = 0,
    GRAV_GUN_DROP_DESELECT,
    GRAV_GUN_DROP_BREAKOFF,
    GRAV_GUN_DROP_INVALID_HOLDER,
    GRAV_GUN_DROP_TOOL_LOST,
    GRAV_GUN_DROP_CHARGE_DEPLETED,
    GRAV_GUN_DROP_OVERHEATED,
} grav_gun_drop_reason_t;

#if DEBUG_BUILD
static bool g_grav_gun_drop_log_enabled = false;

void grav_gun_drop_log_set_enabled(bool enabled)
{
    g_grav_gun_drop_log_enabled = enabled;
}

bool grav_gun_drop_log_get_enabled(void)
{
    return g_grav_gun_drop_log_enabled;
}
#endif

static void sprite_clear_component(int idx);

static void sync_player_holding_state(int player_idx)
{
    if (player_idx < 0 || !ecs_role_is_player_idx(player_idx)) return;

    player_holding_t holding = PLAYER_HOLDING_NOTHING;
    ecs_entity_t gun = cmp_role[player_idx].transient.player.held_gun;
    int gun_idx = ent_index_checked(gun);
    if (gun_idx >= 0 && (ecs_mask[gun_idx] & CMP_MASK(CMP_GRAV_GUN)) != 0 &&
        cmp_grav_gun[gun_idx].held &&
        player_tools_is_selected(PLAYER_TOOL_GRAV_GUN)) {
        holding = PLAYER_HOLDING_GRAV_GUN;
    }
    cmp_role[player_idx].transient.player.currently_holding = holding;
}

static int player_held_gun_index(ecs_entity_t player)
{
    int player_idx = ent_index_checked(player);
    if (player_idx < 0 || !ecs_role_is_player_idx(player_idx)) return -1;

    ecs_entity_t gun = cmp_role[player_idx].transient.player.held_gun;
    int gun_idx = ent_index_checked(gun);
    if (gun_idx < 0 || (ecs_mask[gun_idx] & CMP_MASK(CMP_GRAV_GUN)) == 0) {
        cmp_role[player_idx].transient.player.held_gun = ecs_null();
        cmp_role[player_idx].transient.player.currently_holding = PLAYER_HOLDING_NOTHING;
        return -1;
    }
    if (!cmp_grav_gun[gun_idx].held) {
        cmp_role[player_idx].transient.player.held_gun = ecs_null();
        cmp_role[player_idx].transient.player.currently_holding = PLAYER_HOLDING_NOTHING;
        return -1;
    }
    if (cmp_grav_gun[gun_idx].holder.idx != player.idx ||
        cmp_grav_gun[gun_idx].holder.gen != player.gen) {
        cmp_role[player_idx].transient.player.held_gun = ecs_null();
        cmp_role[player_idx].transient.player.currently_holding = PLAYER_HOLDING_NOTHING;
        return -1;
    }
    return gun_idx;
}

static int player_held_liftable_index(ecs_entity_t player)
{
    int player_idx = ent_index_checked(player);
    if (player_idx < 0 || !ecs_role_is_player_idx(player_idx)) return -1;

    ecs_entity_t liftable = cmp_role[player_idx].transient.player.held_liftable;
    int liftable_idx = ent_index_checked(liftable);
    if (liftable_idx < 0 || (ecs_mask[liftable_idx] & CMP_MASK(CMP_LIFTABLE)) == 0) {
        cmp_role[player_idx].transient.player.held_liftable = ecs_null();
        return -1;
    }
    if (cmp_liftable[liftable_idx].state != GRAV_GUN_STATE_HELD ||
        cmp_liftable[liftable_idx].holder.idx != player.idx ||
        cmp_liftable[liftable_idx].holder.gen != player.gen) {
        cmp_role[player_idx].transient.player.held_liftable = ecs_null();
        return -1;
    }
    return liftable_idx;
}

static int find_grav_gun_near_player(ecs_entity_t player)
{
    ecs_prox_iter_t it = ecs_prox_stay_begin();
    ecs_prox_view_t v;
    while (ecs_prox_stay_next(&it, &v)) {
        int trigger_idx = ent_index_checked(v.trigger_owner);
        int matched_idx = ent_index_checked(v.matched_entity);
        if (trigger_idx < 0 || matched_idx < 0) continue;
        if ((ecs_mask[trigger_idx] & CMP_MASK(CMP_GRAV_GUN)) == 0) continue;
        if (cmp_grav_gun[trigger_idx].held) continue;
        if (v.matched_entity.idx == player.idx && v.matched_entity.gen == player.gen) {
            return trigger_idx;
        }
    }
    return -1;
}

static int find_gun_charger_near_player(ecs_entity_t player)
{
    ecs_prox_iter_t it = ecs_prox_stay_begin();
    ecs_prox_view_t v;
    while (ecs_prox_stay_next(&it, &v)) {
        int trigger_idx = ent_index_checked(v.trigger_owner);
        if (trigger_idx < 0) continue;
        if ((ecs_mask[trigger_idx] & CMP_MASK(CMP_GUN_CHARGER)) == 0) continue;
        if (v.matched_entity.idx == player.idx && v.matched_entity.gen == player.gen) {
            return trigger_idx;
        }
    }
    return -1;
}

static bool charger_can_accept(int charger_idx)
{
    if (charger_idx < 0 || (ecs_mask[charger_idx] & CMP_MASK(CMP_GUN_CHARGER)) == 0) return false;
    return !ecs_alive_handle(cmp_gun_charger[charger_idx].stored_gun);
}

static void clear_charger_for_gun(ecs_entity_t gun)
{
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_GUN_CHARGER)) == 0) continue;
        if (cmp_gun_charger[i].stored_gun.idx == gun.idx && cmp_gun_charger[i].stored_gun.gen == gun.gen) {
            cmp_gun_charger[i].stored_gun = ecs_null();
            cmp_gun_charger[i].flash_timer = 0.0f;
            sprite_clear_component(i);
        }
    }
}

static bool grav_gun_get_mouse_world(const input_t* in, gfx_vec2* out)
{
    if (!in || !out) return false;
    return renderer_screen_to_world(in->mouse.x, in->mouse.y, &out->x, &out->y);
}

static void sprite_clear_component(int idx)
{
    if (idx < 0 || (ecs_mask[idx] & CMP_MASK(CMP_SPR)) == 0) return;
    if (asset_texture_valid(cmp_spr[idx].tex)) {
        asset_release_texture(cmp_spr[idx].tex);
    }
    cmp_spr[idx] = (cmp_sprite_t){ .tex = TEX_HANDLE_INVALID };
    ecs_mask[idx] &= ~CMP_MASK(CMP_SPR);
}

static void charger_assume_gun_sprite(int charger_idx, int gun_idx)
{
    if (charger_idx < 0 || gun_idx < 0) return;
    if ((ecs_mask[gun_idx] & CMP_MASK(CMP_SPR)) == 0) return;
    sprite_clear_component(charger_idx);
    cmp_add_sprite_handle(handle_from_index(charger_idx),
                          cmp_spr[gun_idx].tex,
                          cmp_spr[gun_idx].src,
                          cmp_spr[gun_idx].ox,
                          cmp_spr[gun_idx].oy,
                          cmp_spr[gun_idx].rotation_deg);
}

static void tool_pickup(int gun_idx, ecs_entity_t player, int player_idx)
{
    clear_charger_for_gun(handle_from_index(gun_idx));
    cmp_grav_gun[gun_idx].held = true;
    cmp_grav_gun[gun_idx].holder = player;
    cmp_grav_gun[gun_idx].toast_pending = false;
    if (ecs_role_is_player_idx(player_idx)) {
        cmp_role[player_idx].transient.player.held_gun = handle_from_index(gun_idx);
    }
    if ((ecs_mask[gun_idx] & CMP_MASK(CMP_POS)) != 0) {
        cmp_pos[gun_idx].x = cmp_pos[player_idx].x;
        cmp_pos[gun_idx].y = cmp_pos[player_idx].y;
        ecs_mask[gun_idx] &= ~CMP_MASK(CMP_POS);
    }
    sync_player_holding_state(player_idx);
}


static void charger_eject_gun(int charger_idx, int gun_idx)
{
    if (charger_idx < 0 || gun_idx < 0) return;
    if (ecs_mask[charger_idx] & CMP_MASK(CMP_POS)) {
        cmp_add_position((ecs_entity_t){ .idx = (uint32_t)gun_idx, .gen = ecs_gen[gun_idx] },
                         cmp_pos[charger_idx].x, cmp_pos[charger_idx].y);
        cmp_grav_gun[gun_idx].eject_timer = GUN_CHARGER_EJECT_DURATION;
        if ((ecs_mask[gun_idx] & CMP_MASK(CMP_GRAV_GUN)) != 0) {
            cmp_grav_gun_t* gun = &cmp_grav_gun[gun_idx];
            if (gun->charge >= gun->max_charge) {
                gun->toast_pending = true;
            }
        }
    }
    cmp_gun_charger[charger_idx].stored_gun = ecs_null();
    cmp_gun_charger[charger_idx].flash_timer = 0.0f;
    sprite_clear_component(charger_idx);
}

static void tool_place_in_charger(int gun_idx, int player_idx, int charger_idx)
{
    cmp_grav_gun[gun_idx].held = false;
    cmp_grav_gun[gun_idx].holder = ecs_null();
    if (ecs_role_is_player_idx(player_idx)) {
        cmp_role[player_idx].transient.player.held_gun = ecs_null();
        cmp_role[player_idx].transient.player.currently_holding = PLAYER_HOLDING_NOTHING;
    }
    if (ecs_mask[gun_idx] & CMP_MASK(CMP_POS)) {
        ecs_mask[gun_idx] &= ~CMP_MASK(CMP_POS);
    }
    charger_assume_gun_sprite(charger_idx, gun_idx);
    cmp_gun_charger[charger_idx].stored_gun = handle_from_index(gun_idx);
    cmp_gun_charger[charger_idx].flash_timer = 0.0f;
    if (cmp_grav_gun[gun_idx].charge >= cmp_grav_gun[gun_idx].max_charge) {
        cmp_gun_charger[charger_idx].flash_timer = GUN_CHARGER_FLASH_TIME;
    }
    sync_player_holding_state(player_idx);
}

static void sys_grav_gun_charger_impl(float dt)
{
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_GUN_CHARGER)) == 0) continue;

        ecs_entity_t stored = cmp_gun_charger[i].stored_gun;
        if (!ecs_alive_handle(stored)) {
            cmp_gun_charger[i].stored_gun = ecs_null();
            cmp_gun_charger[i].flash_timer = 0.0f;
            sprite_clear_component(i);
            continue;
        }

        int gun_idx = ent_index_checked(stored);
        if (gun_idx < 0 || (ecs_mask[gun_idx] & CMP_MASK(CMP_GRAV_GUN)) == 0) {
            cmp_gun_charger[i].stored_gun = ecs_null();
            cmp_gun_charger[i].flash_timer = 0.0f;
            sprite_clear_component(i);
            continue;
        }

        if (cmp_gun_charger[i].flash_timer > 0.0f) {
            cmp_gun_charger[i].flash_timer -= dt;
            if (cmp_gun_charger[i].flash_timer <= 0.0f) {
                charger_eject_gun(i, gun_idx);
            }
            continue;
        }

        cmp_grav_gun_t* gun = &cmp_grav_gun[gun_idx];
        if (gun->max_charge <= 0.0f) continue;

        if (gun->charge < gun->max_charge) {
            float rate = gun->regen_rate;
            if (rate <= 0.0f) rate = 0.25f;
            gun->charge = clampf(gun->charge + rate * dt, 0.0f, gun->max_charge);
            gun->toast_pending = false;
        }

        if (gun->charge >= gun->max_charge && !gun->toast_pending) {
            cmp_gun_charger[i].flash_timer = 2.0f * GUN_CHARGER_FLASH_TIME;
            gun->toast_pending = true;
        }
    }

    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        cmp_grav_gun_t* gun = &cmp_grav_gun[i];
        if (gun->eject_timer <= 0.0f) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_POS)) == 0) continue;
        cmp_pos[i].y += GUN_CHARGER_EJECT_SPEED * dt;
        gun->eject_timer -= dt;
        if (gun->eject_timer <= 0.0f) {
            gun->eject_timer = 0.0f;
            if (gun->toast_pending) {
                ui_toast(2.0f, "Charged!");
                gun->toast_pending = false;
            }
        }
    }
}
static bool grav_gun_hit_test(int idx, float mx, float my, float pad)
{
    if ((ecs_mask[idx] & CMP_MASK(CMP_POS)) == 0) return false;
    const float cx = cmp_pos[idx].x;
    const float cy = cmp_pos[idx].y;

    if (ecs_mask[idx] & CMP_MASK(CMP_COL)) {
        float hx = cmp_col[idx].hx + pad;
        float hy = cmp_col[idx].hy + pad;
        return (mx >= cx - hx && mx <= cx + hx && my >= cy - hy && my <= cy + hy);
    }

    const float dx = mx - cx;
    const float dy = my - cy;
    return (dx * dx + dy * dy) <= (pad * pad);
}

static int find_grab_candidate(int player_idx, gfx_vec2 mouse_world)
{
    const float px = cmp_pos[player_idx].x;
    const float py = cmp_pos[player_idx].y;

    float best_d2 = FLT_MAX;
    int best_idx = -1;

    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (i == player_idx) continue;
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & (CMP_MASK(CMP_LIFTABLE) | CMP_MASK(CMP_POS) | CMP_MASK(CMP_PHYS_BODY))) != (CMP_MASK(CMP_LIFTABLE) | CMP_MASK(CMP_POS) | CMP_MASK(CMP_PHYS_BODY))) continue;

        cmp_liftable_t* g = &cmp_liftable[i];
        if (g->state != GRAV_GUN_STATE_FREE) continue;

        if (cmp_phys_body[i].type == PHYS_STATIC) continue;

        const float pickup_dist = (g->pickup_distance > 0.0f) ? g->pickup_distance : 48.0f;
        const float dxp = cmp_pos[i].x - px;
        const float dyp = cmp_pos[i].y - py;
        if ((dxp * dxp + dyp * dyp) > (pickup_dist * pickup_dist)) continue;

        const float pad = (g->pickup_radius > 0.0f) ? g->pickup_radius : 8.0f;
        if (!grav_gun_hit_test(i, mouse_world.x, mouse_world.y, pad)) continue;

        const float dxm = cmp_pos[i].x - mouse_world.x;
        const float dym = cmp_pos[i].y - mouse_world.y;
        const float d2 = dxm * dxm + dym * dym;
        if (d2 < best_d2) {
            best_d2 = d2;
            best_idx = i;
        }
    }

    return best_idx;
}

static void grav_gun_set_player_filter(int idx, bool ignore_player)
{
    if ((ecs_mask[idx] & CMP_MASK(CMP_PHYS_BODY)) == 0) return;

    if (ignore_player) {
        unsigned int mask = cmp_phys_body[idx].mask_bits;
        if (mask == 0u) mask = 0xFFFFFFFFu;
        const unsigned int player_bit = phys_tag_bit("player");
        const unsigned int tardas_bit = phys_tag_bit("tardas");
        mask &= ~player_bit;
        if (ecs_mask[idx] & CMP_MASK(CMP_RESOURCE)) {
            mask &= ~tardas_bit;
        }
        cmp_phys_body[idx].mask_bits = mask;
    } else {
        cmp_phys_body[idx].mask_bits = cmp_phys_body[idx].default_mask_bits;
    }
}

static void begin_hold(int idx, ecs_entity_t holder, gfx_vec2 mouse_world)
{
    cmp_liftable_t* g = &cmp_liftable[idx];
    g->holder = holder;
    g->state = GRAV_GUN_STATE_HELD;
    g->just_dropped = false;
    g->grab_offset_x = cmp_pos[idx].x - mouse_world.x;
    g->grab_offset_y = cmp_pos[idx].y - mouse_world.y;
    g->hold_vel_x = 0.0f;
    g->hold_vel_y = 0.0f;
    int holder_idx = ent_index_checked(holder);
    if (holder_idx >= 0 && ecs_role_is_player_idx(holder_idx)) {
        cmp_role[holder_idx].transient.player.held_liftable = handle_from_index(idx);
    }

    if ((ecs_mask[idx] & CMP_MASK(CMP_VEL)) == 0) {
        cmp_add_velocity(handle_from_index(idx), 0.0f, 0.0f, DIR_SOUTH);
    } else {
        cmp_vel[idx].x = 0.0f;
        cmp_vel[idx].y = 0.0f;
    }

    grav_gun_set_player_filter(idx, true);
    sync_player_holding_state(holder_idx);
}

static void sample_drop_velocity(int idx, const cmp_liftable_t* g, float* out_vx, float* out_vy)
{
    float vx = 0.0f;
    float vy = 0.0f;

    /* For held objects, hold_vel is the authoritative commanded motion. */
    if (g && g->state == GRAV_GUN_STATE_HELD) {
        vx = g->hold_vel_x;
        vy = g->hold_vel_y;
    } else if ((ecs_mask[idx] & CMP_MASK(CMP_VEL)) != 0) {
        vx = cmp_vel[idx].x;
        vy = cmp_vel[idx].y;
    }

    if (out_vx) *out_vx = vx;
    if (out_vy) *out_vy = vy;
}

static bool drop_reason_forces_loud_impact(grav_gun_drop_reason_t reason)
{
    return reason == GRAV_GUN_DROP_CHARGE_DEPLETED ||
           reason == GRAV_GUN_DROP_OVERHEATED;
}

#if DEBUG_BUILD
static const char* drop_reason_str(grav_gun_drop_reason_t reason)
{
    switch (reason) {
        case GRAV_GUN_DROP_MANUAL:          return "manual";
        case GRAV_GUN_DROP_DESELECT:        return "deselect";
        case GRAV_GUN_DROP_BREAKOFF:        return "breakoff";
        case GRAV_GUN_DROP_INVALID_HOLDER:  return "invalid_holder";
        case GRAV_GUN_DROP_TOOL_LOST:       return "tool_lost";
        case GRAV_GUN_DROP_CHARGE_DEPLETED: return "charge_depleted";
        case GRAV_GUN_DROP_OVERHEATED:      return "overheated";
    }
    return "unknown";
}
#endif

static bool should_emit_drop_impact(float vx, float vy, grav_gun_drop_reason_t reason)
{
    if (drop_reason_forces_loud_impact(reason)) return true;
    const float speed2 = vx * vx + vy * vy;
    return speed2 >= (DROP_IMPACT_MIN_SPEED * DROP_IMPACT_MIN_SPEED);
}

static void emit_drop_impact(int idx)
{
    float mass = 1.0f;
    if (ecs_mask[idx] & CMP_MASK(CMP_PHYS_BODY)) {
        mass = cmp_phys_body[idx].mass;
        if (mass < 0.0f) mass = 0.0f;
    }

    int noise_hops = 1 + (int)(mass * DROP_NOISE_HOPS_PER_MASS);
    if (noise_hops < 0) noise_hops = 0;
    if (noise_hops > DROP_NOISE_HOPS_MAX) noise_hops = DROP_NOISE_HOPS_MAX;

    gfx_vec2 feet = { .x = cmp_pos[idx].x, .y = cmp_pos[idx].y };
    (void)ecs_get_feet_position(handle_from_index(idx), &feet);
    location_area_t area = world_areas_location_at_point(feet.x, feet.y);
    ai_hearing_emit_noise(feet.x, feet.y, area, noise_hops);
    (void)fx_anim_library_spawn(GAME_FX_DROP_DUST, feet);
}

static void release_hold(int idx, grav_gun_drop_reason_t reason)
{
    cmp_liftable_t* g = &cmp_liftable[idx];
    float vx = 0.0f;
    float vy = 0.0f;
    sample_drop_velocity(idx, g, &vx, &vy);
    bool emit_impact = should_emit_drop_impact(vx, vy, reason);

    ecs_entity_t holder = g->holder;
    int holder_idx = ent_index_checked(holder);
    if (holder_idx >= 0 && ecs_role_is_player_idx(holder_idx)) {
        cmp_role[holder_idx].transient.player.held_liftable = ecs_null();
    }
    g->holder = ecs_null();
    g->state = GRAV_GUN_STATE_FREE;
    g->just_dropped = true;
    g->hold_vel_x = 0.0f;
    g->hold_vel_y = 0.0f;
    grav_gun_set_player_filter(idx, false);
    sync_player_holding_state(holder_idx);

    if (emit_impact) {
        emit_drop_impact(idx);
    }

#if DEBUG_BUILD
    if (g_grav_gun_drop_log_enabled) {
        float speed = sqrtf(vx * vx + vy * vy);
        LOGC(LOGCAT_AI, LOG_LVL_DEBUG,
             "grav_gun_drop: entity=%u:%u speed=%.2f vx=%.2f vy=%.2f reason=%s impact=%d threshold=%.2f",
             handle_from_index(idx).idx, handle_from_index(idx).gen,
             speed, vx, vy,
             drop_reason_str(reason),
             emit_impact ? 1 : 0,
             DROP_IMPACT_MIN_SPEED);
    }
#endif
}

static void sys_grav_gun_input_impl(const input_t* in)
{
    if (!in) return;
    if (game_manager_should_block_input()) return;

    ecs_entity_t player = ecs_find_player();
    int player_idx = ent_index_checked(player);
    if (player_idx < 0 || (ecs_mask[player_idx] & CMP_MASK(CMP_POS)) == 0) return;
    sync_player_holding_state(player_idx);

    if (!player_tools_is_selected(PLAYER_TOOL_GRAV_GUN)) return;

    int tool_idx = player_held_gun_index(player);
    if (tool_idx < 0) return;
    if (cmp_grav_gun[tool_idx].overheated) {
        if (input_pressed(in, ACT_MOUSE_L)) {
            ui_toast(1.0f, "Overheated");
        }
        return;
    }
    if (cmp_grav_gun[tool_idx].charge <= 0.0f) {
        ui_toast(1.0f, "No Charge, Recharge at Station");
        return;
    }

    int held_idx = player_held_liftable_index(player);
    if (held_idx >= 0) {
        if (!input_down(in, ACT_MOUSE_L)) {
            release_hold(held_idx, GRAV_GUN_DROP_MANUAL);
        }
        return;
    }

    if (!input_pressed(in, ACT_MOUSE_L)) return;

    gfx_vec2 mouse_world = gfx_vec2_make(0.0f, 0.0f);
    if (!grav_gun_get_mouse_world(in, &mouse_world)) return;

    int pickup_idx = find_grab_candidate(player_idx, mouse_world);
    if (pickup_idx >= 0) {
        begin_hold(pickup_idx, player, mouse_world);
    }
}

static void sys_grav_gun_tool_impl(const input_t* in)
{
    if (!in || !input_pressed(in, ACT_INTERACT)) return;

    ecs_entity_t player = ecs_find_player();
    int player_idx = ent_index_checked(player);
    if (player_idx < 0 || (ecs_mask[player_idx] & CMP_MASK(CMP_POS)) == 0) return;

    int held_tool_idx = player_held_gun_index(player);
    if (held_tool_idx >= 0) {
        int held_resource_idx = player_held_liftable_index(player);
        if (held_resource_idx >= 0) {
            release_hold(held_resource_idx, GRAV_GUN_DROP_MANUAL);
        }
        int charger_idx = find_gun_charger_near_player(player);
        if (charger_idx >= 0 && charger_can_accept(charger_idx)) {
            tool_place_in_charger(held_tool_idx, player_idx, charger_idx);
        }
        return;
    }

    int pickup_idx = find_grav_gun_near_player(player);
    if (pickup_idx >= 0) {
        tool_pickup(pickup_idx, player, player_idx);
    }
}

static void update_held(int idx, cmp_liftable_t* g, float dt, const input_t* in)
{
    if (!player_tools_is_selected(PLAYER_TOOL_GRAV_GUN)) {
        release_hold(idx, GRAV_GUN_DROP_DESELECT);
        return;
    }

    int holder_idx = ent_index_checked(g->holder);
    if (holder_idx < 0 || (ecs_mask[holder_idx] & CMP_MASK(CMP_POS)) == 0) {
        release_hold(idx, GRAV_GUN_DROP_INVALID_HOLDER);
        return;
    }

    int tool_idx = player_held_gun_index(g->holder);
    if (tool_idx < 0) {
        release_hold(idx, GRAV_GUN_DROP_TOOL_LOST);
        return;
    }
    if (cmp_grav_gun[tool_idx].overheated) {
        release_hold(idx, GRAV_GUN_DROP_OVERHEATED);
        return;
    }
    if (cmp_grav_gun[tool_idx].charge <= 0.0f) {
        release_hold(idx, GRAV_GUN_DROP_CHARGE_DEPLETED);
        return;
    }

    if (!in || !input_down(in, ACT_MOUSE_L)) {
        release_hold(idx, GRAV_GUN_DROP_MANUAL);
        return;
    }

    const float breakoff = g->breakoff_distance;
    if (breakoff > 0.0f) {
        const float dx = cmp_pos[idx].x - cmp_pos[holder_idx].x;
        const float dy = cmp_pos[idx].y - cmp_pos[holder_idx].y;
        const float dist2 = dx * dx + dy * dy;
        if (dist2 > breakoff * breakoff) {
            release_hold(idx, GRAV_GUN_DROP_BREAKOFF);
            return;
        }
    }

    gfx_vec2 mouse_world = gfx_vec2_make(0.0f, 0.0f);
    if (!grav_gun_get_mouse_world(in, &mouse_world)) return;

    float target_x = mouse_world.x + g->grab_offset_x;
    float target_y = mouse_world.y + g->grab_offset_y;

    const float px = cmp_pos[holder_idx].x;
    const float py = cmp_pos[holder_idx].y;
    const float max_hold = g->max_hold_distance;
    if (max_hold > 0.0f) {
        float dx = target_x - px;
        float dy = target_y - py;
        float dist2 = dx * dx + dy * dy;
        float max2 = max_hold * max_hold;
        if (dist2 > max2 && dist2 > 0.0001f) {
            float dist = sqrtf(dist2);
            float scale = max_hold / dist;
            target_x = px + dx * scale;
            target_y = py + dy * scale;
        }
    }

    const float ex = target_x - cmp_pos[idx].x;
    const float ey = target_y - cmp_pos[idx].y;

    float desired_x = ex * g->follow_gain;
    float desired_y = ey * g->follow_gain;

    float max_speed = g->max_speed;
    if (max_speed > 0.0f) {
        float speed2 = desired_x * desired_x + desired_y * desired_y;
        float max2 = max_speed * max_speed;
        if (speed2 > max2 && speed2 > 0.0001f) {
            float speed = sqrtf(speed2);
            float scale = max_speed / speed;
            desired_x *= scale;
            desired_y *= scale;
        }
    }

    float blend = clampf(g->damping * dt, 0.0f, 1.0f);
    g->hold_vel_x = g->hold_vel_x + (desired_x - g->hold_vel_x) * blend;
    g->hold_vel_y = g->hold_vel_y + (desired_y - g->hold_vel_y) * blend;

    if ((ecs_mask[idx] & CMP_MASK(CMP_VEL)) == 0) {
        cmp_add_velocity(handle_from_index(idx), g->hold_vel_x, g->hold_vel_y, DIR_SOUTH);
    } else {
        cmp_vel[idx].x = g->hold_vel_x;
        cmp_vel[idx].y = g->hold_vel_y;
    }
}

static void sys_grav_gun_motion_impl(float dt, const input_t* in)
{
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_GRAV_GUN)) == 0) continue;

        cmp_grav_gun_t* gun = &cmp_grav_gun[i];
        if (gun->max_charge <= 0.0f || gun->max_heat <= 0.0f) continue;

        bool draining = false;
        int holder_idx = -1;
        int liftable_idx = -1;
        if (gun->held && ecs_alive_handle(gun->holder)) {
            holder_idx = ent_index_checked(gun->holder);
            if (holder_idx >= 0 && ecs_role_is_player_idx(holder_idx)) {
                sync_player_holding_state(holder_idx);
                ecs_entity_t liftable = cmp_role[holder_idx].transient.player.held_liftable;
                liftable_idx = ent_index_checked(liftable);
                if (liftable_idx >= 0 &&
                    (ecs_mask[liftable_idx] & CMP_MASK(CMP_LIFTABLE)) != 0 &&
                    cmp_liftable[liftable_idx].state == GRAV_GUN_STATE_HELD) {
                    draining = !gun->overheated;
                } else {
                    cmp_role[holder_idx].transient.player.held_liftable = ecs_null();
                    sync_player_holding_state(holder_idx);
                }
            }
        }

        float delta = draining ? -gun->drain_rate : 0.0f;
        gun->charge = clampf(gun->charge + delta * dt, 0.0f, gun->max_charge);
        if (gun->charge < gun->max_charge) {
            gun->toast_pending = false;
        }

        if (draining) {
            gun->heat = clampf(gun->heat - gun->heat_drain_rate * dt, 0.0f, gun->max_heat);
            if (gun->heat <= 0.0f && !gun->overheated) {
                gun->overheated = true;
                ui_toast(1.0f, "Grav Gun Overheated");
                if (liftable_idx >= 0 &&
                    (ecs_mask[liftable_idx] & CMP_MASK(CMP_LIFTABLE)) != 0 &&
                    cmp_liftable[liftable_idx].state == GRAV_GUN_STATE_HELD) {
                    release_hold(liftable_idx, GRAV_GUN_DROP_OVERHEATED);
                }
            }
        } else if (gun->heat < gun->max_heat) {
            gun->heat = clampf(gun->heat + gun->heat_cool_rate * dt, 0.0f, gun->max_heat);
            if (gun->overheated && gun->heat >= gun->max_heat) {
                gun->overheated = false;
            }
        }
    }

    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_LIFTABLE)) == 0) continue;

        cmp_liftable_t* g = &cmp_liftable[i];
        if (g->state == GRAV_GUN_STATE_HELD) {
            update_held(i, g, dt, in);
        }
    }
}

static void sys_grav_gun_fx_impl(void)
{
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & (CMP_MASK(CMP_LIFTABLE) | CMP_MASK(CMP_POS))) != (CMP_MASK(CMP_LIFTABLE) | CMP_MASK(CMP_POS))) continue;

        cmp_liftable_t* g = &cmp_liftable[i];
        if (g->state != GRAV_GUN_STATE_HELD) continue;

        int holder_idx = ent_index_checked(g->holder);
        if (holder_idx < 0 || (ecs_mask[holder_idx] & CMP_MASK(CMP_POS)) == 0) continue;

        gfx_color color = (gfx_color){ .r = 0.470588f, .g = 0.784314f, .b = 1.0f, .a = 1.0f  };
        int thickness = 1;
        if (ecs_mask[i] & CMP_MASK(CMP_SPR)) {
            cmp_spr[i].fx.highlighted = true;
            color = cmp_spr[i].fx.highlight_base_color;
            if (color.a <= 0.0f) {
                color = cmp_spr[i].fx.highlight_color;
            }
            thickness = cmp_spr[i].fx.highlight_thickness;
            cmp_spr[i].fx.front = true;
        }
        if (thickness < 1) thickness = 1;

        int tool_idx = player_held_gun_index(g->holder);
        if (tool_idx >= 0) {
            cmp_grav_gun_t* tool = &cmp_grav_gun[tool_idx];
            if (tool->max_charge > 0.0f) {
                float ratio = tool->charge / tool->max_charge;
                if (ratio < 0.3f) {
                    float t = (0.3f - ratio) / 0.3f;
                    if (t < 0.0f) t = 0.0f;
                    if (t > 1.0f) t = 1.0f;
                    gfx_color low = (gfx_color){ .r = 1.0f, .g = 0.2f, .b = 0.2f, .a = 1.0f  };
                    color.r = color.r + (low.r - color.r) * t;
                    color.g = color.g + (low.g - color.g) * t;
                    color.b = color.b + (low.b - color.b) * t;
                }
            }
        }

        if (ecs_mask[i] & CMP_MASK(CMP_SPR)) {
            cmp_spr[i].fx.highlight_color = color;
        }

        gfx_vec2 start = gfx_vec2_make(cmp_pos[holder_idx].x, cmp_pos[holder_idx].y);
        gfx_vec2 end = gfx_vec2_make(cmp_pos[i].x, cmp_pos[i].y);
        fx_line_push(start, end, (float)thickness, color);
    }

    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_GUN_CHARGER)) == 0) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_SPR)) == 0) continue;
        if (!ecs_alive_handle(cmp_gun_charger[i].stored_gun)) continue;
        cmp_spr[i].fx.front = true;
        if (cmp_gun_charger[i].flash_timer <= 0.0f) continue;
        cmp_spr[i].fx.highlighted = true;
        cmp_spr[i].fx.highlight_color = (gfx_color){ .r = 0.2f, .g = 1.0f, .b = 0.2f, .a = 1.0f  };
    }

    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_GRAV_GUN)) == 0) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_SPR)) == 0) continue;
        if (cmp_grav_gun[i].eject_timer <= 0.0f) continue;
        cmp_spr[i].fx.front = true;
    }
}

SYSTEMS_ADAPT_INPUT(sys_grav_gun_input_adapt, sys_grav_gun_input_impl)
SYSTEMS_ADAPT_INPUT(sys_grav_gun_tool_adapt, sys_grav_gun_tool_impl)
SYSTEMS_ADAPT_BOTH(sys_grav_gun_motion_adapt, sys_grav_gun_motion_impl)
SYSTEMS_ADAPT_DT(sys_grav_gun_charger_adapt, sys_grav_gun_charger_impl)
SYSTEMS_ADAPT_VOID(sys_grav_gun_fx_adapt, sys_grav_gun_fx_impl)

void grav_gun_equip_player_if_needed(void)
{
    ecs_entity_t player = ecs_find_player();
    int player_idx = ent_index_checked(player);
    if (player_idx < 0) return;
    if (player_held_gun_index(player) >= 0) return;

    // Re-link an already-held gun if the player's handle was dropped across a
    // scene transition. Do NOT auto-pickup unheld guns — pickup is player-driven.
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_GRAV_GUN)) == 0) continue;
        if (!cmp_grav_gun[i].held) continue;
        if (cmp_grav_gun[i].holder.idx == player.idx && cmp_grav_gun[i].holder.gen == player.gen) {
            cmp_role[player_idx].transient.player.held_gun = handle_from_index(i);
            sync_player_holding_state(player_idx);
            return;
        }
    }
}

void grav_gun_force_equip_unheld_to_player(void)
{
    ecs_entity_t player = ecs_find_player();
    int player_idx = ent_index_checked(player);
    if (player_idx < 0) return;
    if (player_held_gun_index(player) >= 0) return;

    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_GRAV_GUN)) == 0) continue;
        if (cmp_grav_gun[i].held) continue;
        tool_pickup(i, player, player_idx);
        return;
    }
}
