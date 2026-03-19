#include "game/ecs/ecs_game.h"

ecs_component_t CMP_AI_ROLE;
cmp_ai_role_t cmp_ai_role[ECS_MAX_ENTITIES];

static void ecs_ai_role_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_ai_role[idx] = (cmp_ai_role_t){0};
}

void ecs_component_ai_role_register(void)
{
    CMP_AI_ROLE = ecs_component_register("AI_ROLE");
    ecs_register_component_destroy_hook(CMP_AI_ROLE, ecs_ai_role_on_destroy);
}

void cmp_add_ai_role(ecs_entity_t e, ai_role_t role)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    /* `base`/`sighted` must be sentinel-valued so any accidental read before
       the post-spawn link job runs fails the ent_index_checked gate (gen==0
       rejects these) rather than aliasing entity index 0. */
    cmp_ai_role[idx] = (cmp_ai_role_t){
        .role = role,
        .global = {
            .rng_state = (uint32_t)(0xA511E9B3u ^ (uint32_t)idx * 747796405u),
            .home_initialized = false,
        },
        .transient = { .drone = {
            .base             = ecs_null(),
            .mission_active   = false,
            .sighted          = ecs_null(),
            .sighted_loc      = location_point_invalid(),
            .return_loc       = location_point_invalid(),
            .return_loc_valid = false,
        } },
    };
    ecs_mask[idx] |= CMP_MASK(CMP_AI_ROLE);
}
