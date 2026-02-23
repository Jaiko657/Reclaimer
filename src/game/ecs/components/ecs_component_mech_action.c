#include "game/ecs/ecs_game.h"

ecs_component_t CMP_MECH_ACTION;
cmp_mech_action_t cmp_mech_action[ECS_MAX_ENTITIES];

static void ecs_mech_action_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_mech_action[idx] = (cmp_mech_action_t){0};
}

void ecs_component_mech_action_register(void)
{
    CMP_MECH_ACTION = ecs_component_register("MECH_ACTION");
    ecs_register_component_destroy_hook(CMP_MECH_ACTION, ecs_mech_action_on_destroy);
}

void cmp_add_mech_action(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    cmp_mech_action[idx] = (cmp_mech_action_t){
        .action_type = MECH_ACTION_NONE,
        .attack_phase = MECH_ATTACK_PHASE_NOTHING,
        .phase_timer = 0.0f,
        .is_acting = false,
    };
    ecs_mask[idx] |= CMP_MASK(CMP_MECH_ACTION);
}
