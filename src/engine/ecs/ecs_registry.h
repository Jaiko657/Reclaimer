#pragma once

#include <stdbool.h>
#include <stdint.h>

#define ECS_MAX_COMPONENTS 64

typedef uint16_t ecs_component_t;
typedef uint64_t ComponentMask;

#define CMP_MASK(c) ((ComponentMask)1ull << (c))

typedef struct {
    const char* name;
    ecs_component_t id;
    ComponentMask mask;
} ecs_component_info_t;

void ecs_component_registry_init(void);

ecs_component_t ecs_component_register(const char* name);

ComponentMask ecs_component_mask(ecs_component_t id);

const char* ecs_component_name(ecs_component_t id);

bool ecs_component_from_string(const char* s, ecs_component_t* out);

int ecs_component_count(void);
