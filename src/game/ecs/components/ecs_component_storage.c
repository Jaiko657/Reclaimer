#include "game/ecs/helpers/ecs_storage_helpers.h"

#include <limits.h>

ecs_component_t CMP_STORAGE;
cmp_storage_t cmp_storage[ECS_MAX_ENTITIES];

static const int k_storage_default_capacity = INT_MAX;

void ecs_component_storage_register(void)
{
    CMP_STORAGE = ecs_component_register("STORAGE");
}

void cmp_add_storage(ecs_entity_t e, int capacity)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    if (capacity <= 0) capacity = k_storage_default_capacity;
    cmp_storage[i] = (cmp_storage_t){ .counts = {0}, .item_counts = {0}, .capacity = capacity };
    ecs_mask[i] |= CMP_MASK(CMP_STORAGE);
}
