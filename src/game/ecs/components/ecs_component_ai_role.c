#include "game/ecs/ecs_game.h"

ecs_component_t CMP_ROLE;
cmp_role_t cmp_role[ECS_MAX_ENTITIES];

static void ecs_ai_role_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_role[idx] = (cmp_role_t){0};
}

void ecs_component_role_register(void)
{
    CMP_ROLE = ecs_component_register("ROLE");
    ecs_register_component_destroy_hook(CMP_ROLE, ecs_ai_role_on_destroy);
}

void cmp_add_role(ecs_entity_t e, role_t role)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    cmp_role[idx] = (cmp_role_t){0};
    cmp_role[idx].role = role;
    cmp_role[idx].global.rng_state =
        (uint32_t)(0xA511E9B3u ^ (uint32_t)idx * 747796405u);
    cmp_role[idx].global.home_initialized = false;

    if (role == ROLE_PLAYER) {
        cmp_role[idx].transient.player = (role_player_transient_t){
            .held_gun = ecs_null(),
            .held_liftable = ecs_null(),
            .currently_holding = PLAYER_HOLDING_NOTHING,
        };
    } else if (role == ROLE_DRONE) {
        /* `base`/`sighted` must be sentinel-valued so accidental pre-link reads
           fail ent_index_checked instead of aliasing entity index 0. */
        cmp_role[idx].transient.drone = (role_drone_transient_t){
            .base             = ecs_null(),
            .mission_active   = false,
            .sighted          = ecs_null(),
            .sighted_loc      = location_point_invalid(),
            .return_loc       = location_point_invalid(),
            .return_loc_valid = false,
        };
    }
    ecs_mask[idx] |= CMP_MASK(CMP_ROLE);
}
