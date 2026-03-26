#include "game/ecs/ecs_game.h"

ecs_component_t CMP_SECURITY_SYSTEM;
cmp_security_system_t cmp_security_system[ECS_MAX_ENTITIES];

static void ecs_security_system_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_security_system[idx] = (cmp_security_system_t){0};
}

void ecs_component_security_system_register(void)
{
    CMP_SECURITY_SYSTEM = ecs_component_register("SECURITY_SYSTEM");
    ecs_register_component_destroy_hook(CMP_SECURITY_SYSTEM, ecs_security_system_on_destroy);
}

void cmp_add_security_system(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    cmp_security_system[idx] = (cmp_security_system_t){
        .mech_count  = 0,
        .is_disabled = false,
        .disable_timer = 0.0f,
    };
    for (int i = 0; i < SECURITY_SYSTEM_MAX_MECHS; ++i)
        cmp_security_system[idx].mech_handles[i] = ecs_null();

    ecs_mask[idx] |= CMP_MASK(CMP_SECURITY_SYSTEM);
    cmp_add_perception_inbox(e);
}
