#include "game/ecs/ecs_game.h"

#include <string.h>

ecs_component_t CMP_REPAIRABLE_OBJECTIVE;
cmp_repairable_objective_t cmp_repairable_objective[ECS_MAX_ENTITIES];

void ecs_component_repairable_objective_register(void)
{
    CMP_REPAIRABLE_OBJECTIVE = ecs_component_register("REPAIRABLE_OBJECTIVE");
}

void cmp_add_repairable_objective(ecs_entity_t e, const char* objective_name,
                                  resource_type_t cost_type, int cost_count)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    cmp_repairable_objective_t v = {0};
    if (objective_name) {
        strncpy(v.objective_name, objective_name, sizeof(v.objective_name) - 1);
    } else {
        strncpy(v.objective_name, "objective", sizeof(v.objective_name) - 1);
    }
    v.spark_timer = 5.0f;
    v.cost_type = cost_type;
    v.cost_count = cost_count < 0 ? 0 : cost_count;
    cmp_repairable_objective[i] = v;
    ecs_mask[i] |= CMP_MASK(CMP_REPAIRABLE_OBJECTIVE);
}
