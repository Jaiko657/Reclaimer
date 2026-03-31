#include "game/ecs/helpers/ecs_ui_helpers.h"

#include "game/ecs/helpers/ecs_player_helpers.h"
#include "game/ecs/ecs_game.h"

bool ecs_grav_gun_get_charge(float* out_charge, float* out_max)
{
    ecs_entity_t player = ecs_find_player();
    int player_idx = ent_index_checked(player);
    if (player_idx < 0 || !ecs_role_is_player_idx(player_idx)) {
        if (out_charge) *out_charge = 0.0f;
        if (out_max) *out_max = 0.0f;
        return false;
    }

    ecs_entity_t gun = cmp_role[player_idx].transient.player.held_gun;
    int gun_idx = ent_index_checked(gun);
    if (gun_idx < 0 || (ecs_mask[gun_idx] & CMP_MASK(CMP_GRAV_GUN)) == 0) {
        cmp_role[player_idx].transient.player.held_gun = ecs_null();
        cmp_role[player_idx].transient.player.currently_holding = PLAYER_HOLDING_NOTHING;
        if (out_charge) *out_charge = 0.0f;
        if (out_max) *out_max = 0.0f;
        return false;
    }
    if (!cmp_grav_gun[gun_idx].held ||
        cmp_grav_gun[gun_idx].holder.idx != player.idx ||
        cmp_grav_gun[gun_idx].holder.gen != player.gen) {
        cmp_role[player_idx].transient.player.held_gun = ecs_null();
        cmp_role[player_idx].transient.player.currently_holding = PLAYER_HOLDING_NOTHING;
        if (out_charge) *out_charge = 0.0f;
        if (out_max) *out_max = 0.0f;
        return false;
    }

    if (out_charge) *out_charge = cmp_grav_gun[gun_idx].charge;
    if (out_max) *out_max = cmp_grav_gun[gun_idx].max_charge;
    return true;
}

bool ecs_grav_gun_get_heat_ui(grav_gun_heat_ui_t* out_view)
{
    if (!out_view) return false;

    *out_view = (grav_gun_heat_ui_t){0};

    ecs_entity_t player = ecs_find_player();
    int player_idx = ent_index_checked(player);
    if (!ecs_role_is_player_idx(player_idx)) return false;
    if ((ecs_mask[player_idx] & CMP_MASK(CMP_POS)) == 0) return false;

    ecs_entity_t gun = cmp_role[player_idx].transient.player.held_gun;
    int gun_idx = ent_index_checked(gun);
    if (gun_idx < 0 || (ecs_mask[gun_idx] & CMP_MASK(CMP_GRAV_GUN)) == 0) {
        return false;
    }
    if (!cmp_grav_gun[gun_idx].held ||
        cmp_grav_gun[gun_idx].holder.idx != player.idx ||
        cmp_grav_gun[gun_idx].holder.gen != player.gen) {
        return false;
    }

    gfx_vec2 feet = {0};
    if (!ecs_get_feet_position(player, &feet)) {
        feet.x = cmp_pos[player_idx].x;
        feet.y = cmp_pos[player_idx].y;
    }

    bool draining = false;
    ecs_entity_t liftable = cmp_role[player_idx].transient.player.held_liftable;
    int liftable_idx = ent_index_checked(liftable);
    if (liftable_idx >= 0 &&
        (ecs_mask[liftable_idx] & CMP_MASK(CMP_LIFTABLE)) != 0 &&
        cmp_liftable[liftable_idx].state == GRAV_GUN_STATE_HELD) {
        draining = true;
    }

    out_view->visible = draining ||
                        cmp_grav_gun[gun_idx].overheated ||
                        cmp_grav_gun[gun_idx].heat < cmp_grav_gun[gun_idx].max_heat;
    out_view->overheated = cmp_grav_gun[gun_idx].overheated;
    out_view->draining = draining;
    out_view->heat = cmp_grav_gun[gun_idx].heat;
    out_view->max_heat = cmp_grav_gun[gun_idx].max_heat;
    out_view->world_x = feet.x;
    out_view->world_y = feet.y + 2.0f;
    return true;
}
