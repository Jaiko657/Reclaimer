#include "engine/ecs/ecs_engine_components.h"

ecs_component_t CMP_POS;
ecs_component_t CMP_VEL;
ecs_component_t CMP_SPR;
ecs_component_t CMP_ANIM;
ecs_component_t CMP_COL;
ecs_component_t CMP_TRIGGER;
ecs_component_t CMP_BILLBOARD;
ecs_component_t CMP_NAME;
ecs_component_t CMP_PHYS_BODY;

void ecs_engine_register_components(void)
{
    CMP_POS = ecs_component_register("POS");
    CMP_VEL = ecs_component_register("VEL");
    CMP_PHYS_BODY = ecs_component_register("PHYS_BODY");
    CMP_SPR = ecs_component_register("SPR");
    CMP_ANIM = ecs_component_register("ANIM");
    CMP_COL = ecs_component_register("COL");
    CMP_TRIGGER = ecs_component_register("TRIGGER");
    CMP_BILLBOARD = ecs_component_register("BILLBOARD");
    CMP_NAME = ecs_component_register("NAME");
}
