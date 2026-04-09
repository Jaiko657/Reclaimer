#if DEBUG_BUILD

#include "engine/core/input/input.h"
#include "engine/core/input/input_engine_actions.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/renderer/renderer.h"
#include "game/debug/door_lock_tool/door_lock_tool.h"
#include "game/debug/drop_effect_tool/drop_effect_tool.h"

static void sys_game_debug_hotkeys(const input_t* in)
{
    /* Click routing for tools that are toggled from the console. */
    if (door_lock_toggle_tool_get_enabled() && input_pressed(in, ACT_MOUSE_L)) {
        float world_x = 0.0f, world_y = 0.0f;
        renderer_screen_to_world(in->mouse.x, in->mouse.y, &world_x, &world_y);
        door_lock_toggle_tool_on_click(world_x, world_y);
    } else if (drop_effect_tool_get_enabled() && input_pressed(in, ACT_MOUSE_L)) {
        float world_x = 0.0f, world_y = 0.0f;
        renderer_screen_to_world(in->mouse.x, in->mouse.y, &world_x, &world_y);
        drop_effect_tool_on_click(world_x, world_y);
    }
}

SYSTEMS_ADAPT_INPUT(sys_game_debug_hotkeys_adapt, sys_game_debug_hotkeys)

#endif
