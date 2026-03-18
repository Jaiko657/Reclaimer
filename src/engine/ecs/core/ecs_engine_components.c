#include "engine/ecs/core/ecs_engine_components.h"
#include "engine/ecs/components/ecs_components_engine.h"

void ecs_engine_register_components(void)
{
    ecs_component_pos_register();
    ecs_component_vel_register();
    ecs_component_phys_body_register();
    ecs_component_spr_register();
    ecs_component_anim_register();
    ecs_component_col_register();
    ecs_component_trigger_register();
    ecs_component_billboard_register();
    ecs_component_name_register();
}
