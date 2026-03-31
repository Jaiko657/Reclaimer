#include "game/ecs/ecs_game.h"

ecs_component_t CMP_GRAV_GUN;
cmp_grav_gun_t cmp_grav_gun[ECS_MAX_ENTITIES];

static void ecs_grav_gun_on_destroy(int idx)
{
    ecs_entity_t gun = handle_from_index(idx);
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if (!ecs_role_is_player_idx(i)) continue;
        if (cmp_role[i].transient.player.held_gun.idx == gun.idx && cmp_role[i].transient.player.held_gun.gen == gun.gen) {
            cmp_role[i].transient.player.held_gun = ecs_null();
            cmp_role[i].transient.player.currently_holding = PLAYER_HOLDING_NOTHING;
        }
    }
}

void ecs_component_grav_gun_register(void)
{
    CMP_GRAV_GUN = ecs_component_register("GRAV_GUN");
    ecs_register_component_destroy_hook(CMP_GRAV_GUN, ecs_grav_gun_on_destroy);
}

void cmp_add_grav_gun(ecs_entity_t e)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    cmp_grav_gun[i] = (cmp_grav_gun_t){
        .held = false,
        .holder = ecs_null(),
        .charge = 1.0f,
        .max_charge = 1.0f,
        .heat = 1.0f,
        .max_heat = 1.0f,
        .drain_rate = 0.15f,
        .regen_rate = 0.25f,
        .heat_drain_rate = 0.55f,
        .heat_cool_rate = 0.35f,
        .eject_timer = 0.0f,
        .overheated = false,
        .toast_pending = false
    };
    ecs_mask[i] |= CMP_MASK(CMP_GRAV_GUN);
}
