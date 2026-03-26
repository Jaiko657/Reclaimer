#include "game/ecs/ecs_game.h"

ecs_component_t CMP_SECURITY_NODE;
cmp_security_node_t cmp_security_node[ECS_MAX_ENTITIES];

static void ecs_security_node_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_security_node[idx] = (cmp_security_node_t){0};
}

void ecs_component_security_node_register(void)
{
    CMP_SECURITY_NODE = ecs_component_register("SECURITY_NODE");
    ecs_register_component_destroy_hook(CMP_SECURITY_NODE, ecs_security_node_on_destroy);
}

void cmp_add_security_node(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    cmp_security_node[idx] = (cmp_security_node_t){
        .security_system_handle = {0},
    };

    ecs_mask[idx] |= CMP_MASK(CMP_SECURITY_NODE);
    cmp_add_perception_inbox(e);
    cmp_add_ai_facts(e);
}
