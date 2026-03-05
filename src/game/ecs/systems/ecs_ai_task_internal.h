#ifndef GAME_ECS_SYSTEMS_ECS_AI_TASK_INTERNAL_H
#define GAME_ECS_SYSTEMS_ECS_AI_TASK_INTERNAL_H

#include "game/ecs/ecs_game.h"

void ai_apply_state_for_task(int idx, cmp_ai_state_t* ai, cmp_ai_facts_t* facts,
                             ai_task_type_t task);
void ai_task_switch(int idx, cmp_ai_task_t* task, cmp_ai_task_meta_t* meta,
                    cmp_ai_state_t* ai, cmp_ai_facts_t* facts, ai_task_type_t next_task);
ai_role_t ai_role_for_idx(int idx);
ai_task_type_t ai_default_task_for_role(ai_role_t role);

#endif
