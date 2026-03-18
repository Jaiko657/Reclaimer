#include "engine/ecs/components/ecs_components_engine.h"

ecs_component_t CMP_TRIGGER;
cmp_trigger_t cmp_trigger[ECS_MAX_ENTITIES];

void ecs_component_trigger_register(void)
{
    CMP_TRIGGER = ecs_component_register("TRIGGER");
}

void cmp_add_trigger(ecs_entity_t e, float pad, ComponentMask target_mask, trigger_match_t match)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    cmp_trigger[i] = (cmp_trigger_t){ .pad = pad, .target_mask = target_mask, .match = match };
    ecs_mask[i] |= CMP_MASK(CMP_TRIGGER);
}
