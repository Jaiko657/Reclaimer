#include "engine/debug/debug_str/debug_str_registry.h"
#include "game/ai/task_selection_debug.h"
#include "game/ecs/ecs_game.h"

#if DEBUG_BUILD

#include "engine/ecs/core/ecs_core.h"

#include <stdio.h>

static bool debug_str_ai_task(ecs_entity_t e, char* out, size_t cap)
{
    int idx = ent_index_checked(e);
    if (idx < 0 || !out || cap == 0) return false;

    const cmp_ai_task_t* task = &cmp_ai_task[idx];
    return snprintf(out, cap, "AI_TASK(type=%s)", task_selection_task_name(task->type)) > 0;
}

void debug_str_register_ai_task(void)
{
    debug_str_register(CMP_AI_TASK, debug_str_ai_task);
}

#endif
