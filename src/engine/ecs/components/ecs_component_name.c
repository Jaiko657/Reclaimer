#include "engine/ecs/components/ecs_components_engine.h"

#include "engine/services/name_entity_map/name_entity_map_internal.h"

#include <string.h>

ecs_component_t CMP_NAME;
cmp_name_t cmp_name[ECS_MAX_ENTITIES];

static void ecs_name_destroy_for_entity(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    if (!(ecs_mask[idx] & CMP_MASK(CMP_NAME))) return;
    name_entity_map_on_destroy_entity(idx);
}

void ecs_component_name_register(void)
{
    CMP_NAME = ecs_component_register("NAME");
    ecs_register_component_destroy_hook(CMP_NAME, ecs_name_destroy_for_entity);
}

void cmp_add_name(ecs_entity_t e, const char* name)
{
    int i = ent_index_checked(e);
    if (i < 0) return;

    bool had_name = (ecs_mask[i] & CMP_MASK(CMP_NAME)) && cmp_name[i].name[0] != '\0';
    if (had_name) {
        name_entity_map_on_destroy_entity(i);
    }

    if (!name || name[0] == '\0') {
        cmp_name[i].name[0] = '\0';
        ecs_mask[i] &= ~CMP_MASK(CMP_NAME);
        return;
    }
    strncpy(cmp_name[i].name, name, sizeof(cmp_name[i].name) - 1);
    cmp_name[i].name[sizeof(cmp_name[i].name) - 1] = '\0';
    ecs_mask[i] |= CMP_MASK(CMP_NAME);
    name_entity_map_on_add_component(i);
}
