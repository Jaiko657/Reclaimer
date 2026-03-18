#include "engine/ecs/core/ecs_registry.h"

#include "engine/core/logger/logger.h"

#include <stdlib.h>
#include <strings.h>

static ecs_component_info_t g_components[ECS_MAX_COMPONENTS];
static ecs_component_t g_component_count = 0;

void ecs_component_registry_init(void)
{
    for (int i = 0; i < ECS_MAX_COMPONENTS; ++i) {
        g_components[i] = (ecs_component_info_t){0};
    }
    g_component_count = 0;
}

ecs_component_t ecs_component_register(const char* name)
{
    if (!name || name[0] == '\0') {
        LOGC(LOGCAT_ECS, LOG_LVL_FATAL, "ecs: component name is required");
        abort();
    }

    for (ecs_component_t i = 0; i < g_component_count; ++i) {
        if (strcasecmp(g_components[i].name, name) == 0) {
            return g_components[i].id;
        }
    }

    if (g_component_count >= ECS_MAX_COMPONENTS) {
        LOGC(LOGCAT_ECS, LOG_LVL_FATAL, "ecs: component limit reached (%d)", ECS_MAX_COMPONENTS);
        abort();
    }

    ecs_component_t id = g_component_count++;
    g_components[id] = (ecs_component_info_t){
        .name = name,
        .id = id,
        .mask = CMP_MASK(id),
    };
    return id;
}

ComponentMask ecs_component_mask(ecs_component_t id)
{
    if (id >= g_component_count) return 0;
    return g_components[id].mask;
}

const char* ecs_component_name(ecs_component_t id)
{
    if (id >= g_component_count) return NULL;
    return g_components[id].name;
}

bool ecs_component_from_string(const char* s, ecs_component_t* out)
{
    if (!s || !out) return false;
    for (ecs_component_t i = 0; i < g_component_count; ++i) {
        const char* name = g_components[i].name;
        if (name && strcasecmp(name, s) == 0) {
            *out = i;
            return true;
        }
    }
    return false;
}

int ecs_component_count(void)
{
    return (int)g_component_count;
}
