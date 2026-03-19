#include "engine/core/platform/platform.h"
#include "engine/core/input/input.h"
#include "engine/core/input/input_engine_actions.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"

void sys_platform_binds(const input_t* in)
{
    if (input_pressed(in, ACT_PLATFORM_TOGGLE_FULLSCREEN)) {
        platform_toggle_fullscreen();
    }
}

SYSTEMS_ADAPT_INPUT(sys_platform_binds_adapt, sys_platform_binds)
