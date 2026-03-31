#include "game/ecs/ecs_game.h"

ecs_component_t CMP_LIFTABLE;
cmp_liftable_t cmp_liftable[ECS_MAX_ENTITIES];

static void ecs_liftable_on_destroy(int idx)
{
    ecs_entity_t liftable = handle_from_index(idx);
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if (!ecs_role_is_player_idx(i)) continue;
        if (cmp_role[i].transient.player.held_liftable.idx == liftable.idx &&
            cmp_role[i].transient.player.held_liftable.gen == liftable.gen) {
            cmp_role[i].transient.player.held_liftable = ecs_null();
        }
    }
}

void ecs_component_liftable_register(void)
{
    CMP_LIFTABLE = ecs_component_register("LIFTABLE");
    ecs_register_component_destroy_hook(CMP_LIFTABLE, ecs_liftable_on_destroy);
}

void cmp_add_liftable(ecs_entity_t e)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    cmp_liftable[i] = (cmp_liftable_t){
        .state              = GRAV_GUN_STATE_FREE,
        .holder             = ecs_null(),
        .pickup_distance    = 0.0f,
        .pickup_radius      = 0.0f,
        .max_hold_distance  = 0.0f,
        .breakoff_distance  = 0.0f,
        .follow_gain        = 0.0f,
        .max_speed          = 0.0f,
        .damping            = 0.0f,
        .hold_vel_x         = 0.0f,
        .hold_vel_y         = 0.0f,
        .grab_offset_x      = 0.0f,
        .grab_offset_y      = 0.0f,
        .just_dropped       = false,
        .recycle_active     = false,
        .recycle_target_y   = 0.0f
    };
    ecs_mask[i] |= CMP_MASK(CMP_LIFTABLE);
}
