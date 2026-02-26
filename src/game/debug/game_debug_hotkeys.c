#if DEBUG_BUILD

#include "engine/core/input/input.h"
#include "engine/core/input/input_engine_actions.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/debug/inspect_tool/inspect_tool.h"
#include "engine/debug/nav_probe_tool/nav_probe_tool.h"
#include "engine/debug/nav_cost_probe/nav_cost_probe.h"
#include "engine/renderer/renderer.h"
#include "engine/services/toast/toast.h"
#include "game/debug/overlays/game_debug_nav_plan_overlay.h"
#include "game/debug/overlays/game_debug_ai_hearing_overlay.h"
#include "game/debug/overlays/game_debug_ai_sight_overlay.h"
#include "game/debug/door_lock_tool/door_lock_tool.h"
#include "game/debug/drop_effect_tool/drop_effect_tool.h"

#include <stdio.h>

static void sys_game_debug_hotkeys(const input_t* in)
{
    if (input_pressed(in, ACT_DEBUG_NAV_PLAN)) {
        bool next = !game_debug_nav_plan_overlay_get();
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "set show_nav_plan %d", next ? 1 : 0);
        debug_command(cmd);
        ui_toast(1.0f, "Nav plan overlay: %s", next ? "on" : "off");
    }

    if (input_pressed(in, ACT_DEBUG_DOOR_TOOL)) {
        bool next = !door_lock_toggle_tool_get_enabled();
        if (next) {
            inspect_tool_set_enabled(false);
            location_point_tool_set_enabled(false);
            nav_cost_probe_set_enabled(false);
            drop_effect_tool_set_enabled(false);
            debug_command("set location_point_tool 0");
            debug_command("set effect_spawn_tool 0");
        }
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "set door_lock_toggle_tool %d", next ? 1 : 0);
        debug_command(cmd);
        ui_toast(1.0f, "Door lock toggle tool: %s", next ? "on" : "off");
    }

    if (input_pressed(in, ACT_DEBUG_AI_HEARING_OVERLAY)) {
        bool next = !game_debug_ai_hearing_overlay_get();
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "set show_ai_hearing %d", next ? 1 : 0);
        debug_command(cmd);
        ui_toast(1.0f, "AI hearing overlay: %s", next ? "on" : "off");
    }

    if (input_pressed(in, ACT_DEBUG_AI_SIGHT_OVERLAY)) {
        bool next = !game_debug_ai_sight_overlay_get();
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "set show_ai_sight %d", next ? 1 : 0);
        debug_command(cmd);
        ui_toast(1.0f, "AI sight overlay: %s", next ? "on" : "off");
    }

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
