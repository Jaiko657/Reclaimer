#pragma once

#include "engine/ecs/core/ecs_registry.h"

extern ecs_component_t CMP_POS;
extern ecs_component_t CMP_VEL;
extern ecs_component_t CMP_SPR;
extern ecs_component_t CMP_ANIM;
extern ecs_component_t CMP_COL;
extern ecs_component_t CMP_TRIGGER;
extern ecs_component_t CMP_BILLBOARD;
extern ecs_component_t CMP_NAME;
extern ecs_component_t CMP_PHYS_BODY;

void ecs_engine_register_components(void);
