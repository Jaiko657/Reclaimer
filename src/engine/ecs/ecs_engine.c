#include "engine/ecs/ecs_engine.h"
#include "engine/debug/debug_commands/debug_command_engine_register_all.h"
#include "engine/debug/debug_str/debug_str_engine_register_all.h"

void ecs_anim_reset_allocator(void);
void ecs_anim_shutdown_allocator(void);

void ecs_engine_init(void)
{
    ecs_anim_reset_allocator();
    debug_str_engine_register_all();
    debug_command_engine_register_all();
}

void ecs_engine_shutdown(void)
{
    ecs_anim_shutdown_allocator();
}
