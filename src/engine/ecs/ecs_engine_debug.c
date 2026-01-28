#if DEBUG_BUILD

#include "engine/ecs/ecs_engine.h"
#include "engine/debug/debug_commands/debug_command_registry.h"
#include "shared/components_meta.h"

#include <stdio.h>

static void handle_get_ecs_details(void)
{
    int alive = 0;
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (ecs_alive_idx(i)) alive++;
    }
    printf("entities_alive: %d\n", alive);
    const size_t n = sizeof(k_component_meta) / sizeof(k_component_meta[0]);
    for (size_t c = 0; c < n; ++c) {
        const ComponentMask m = k_component_meta[c].mask;
        int count = 0;
        for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
            if (ecs_alive_idx(i) && (ecs_mask[i] & m)) count++;
        }
        printf("  %s: %d\n", k_component_meta[c].name, count);
    }
}

void debug_command_register_ecs(void)
{
    dbgcmd_register_get("ecs_details", handle_get_ecs_details);
}

#endif

