
#if DEBUG_BUILD

#include "engine/renderer/renderer.h"
#include "engine/core/input/input.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/debug/debug_hotkeys/debug_hotkeys.h"
#include "engine/debug/inspect_tool/inspect_tool.h"
#include "engine/debug/nav_probe_tool/nav_probe_tool.h"
#include "engine/debug/nav_cost_probe/nav_cost_probe.h"
#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/debug/screenshot/screenshot.h"
#include "engine/services/toast/toast.h"
#include "engine/core/input/input_engine_actions.h"
#include "game/debug/game_debug_nav_plan_overlay.h"

#include <stdio.h>

void sys_debug_binds(const input_t* in)
{

    if (input_pressed(in, ACT_DEBUG_ASSET_PRINT)) {
        debug_command("run assets_reload");
        debug_command("run assets_log");
    }

    if (input_pressed(in, ACT_DEBUG_COLLIDER_ECS)) {
        bool next = !renderer_get_ecs_colliders();
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "set show_ecs_colliders %d", next);
        debug_command(cmd);
        ui_toast(1.0f, "ECS colliders: %s", next ? "on" : "off");
    }

    if (input_pressed(in, ACT_DEBUG_COLLIDER_PHYSICS)) {
        bool next = !renderer_get_phys_colliders();
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "set show_physics_colliders %d", next);
        debug_command(cmd);
        ui_toast(1.0f, "Physics colliders: %s", next ? "on" : "off");
    }

    if (input_pressed(in, ACT_DEBUG_COLLIDER_STATIC)) {
        bool next = !renderer_get_static_colliders();
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "set show_static_colliders %d", next);
        debug_command(cmd);
        ui_toast(1.0f, "Static colliders: %s", next ? "on" : "off");
    }

    if (input_pressed(in, ACT_DEBUG_AREAS)) {
        bool next = !renderer_get_areas();
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "set show_areas %d", next);
        debug_command(cmd);
        ui_toast(1.0f, "Areas overlay: %s", next ? "on" : "off");
    }

    if (input_pressed(in, ACT_DEBUG_TRIGGERS)) {
        bool next = !renderer_get_triggers();
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "set show_triggers %d", next);
        debug_command(cmd);
        ui_toast(1.0f, "Triggers: %s", next ? "on" : "off");
    }

    if (input_pressed(in, ACT_DEBUG_ROOM_GRAPH)) {
        bool next = !renderer_get_room_graph();
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "set show_room_graph %d", next);
        debug_command(cmd);
        ui_toast(1.0f, "Room graph: %s", next ? "on" : "off");
    }

    if (input_pressed(in, ACT_DEBUG_NAV_PLAN)) {
        bool next = !game_debug_nav_plan_overlay_get();
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "set show_nav_plan %d", next ? 1 : 0);
        debug_command(cmd);
        ui_toast(1.0f, "Nav plan overlay: %s", next ? "on" : "off");
    }

    if (input_pressed(in, ACT_DEBUG_RELOAD_TMX)) {
        debug_command("run tiled_reload");
    }

    if (input_pressed(in, ACT_DEBUG_INSPECT)) {
        bool next = !inspect_tool_get_enabled();
        if (next) {
            nav_probe_tool_set_enabled(false);
            debug_command("set nav_probe_mode 0");
        }
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "set inspect_mode %d", next);
        debug_command(cmd);
        ui_toast(1.0f, "Inspect mode: %s", next ? "on" : "off");
    }

    if (input_pressed(in, ACT_DEBUG_NAV_PROBE)) {
        bool next = !nav_probe_tool_get_enabled();
        if (next) {
            inspect_tool_set_enabled(false);
            debug_command("set inspect_mode 0");
            nav_cost_probe_set_enabled(false);
        }
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "set nav_probe_mode %d", next ? 1 : 0);
        debug_command(cmd);
        ui_toast(1.0f, "Nav probe (L-click): %s", next ? "on" : "off");
    }

    if (input_pressed(in, ACT_DEBUG_NAV_COST)) {
        bool next = !nav_cost_probe_get_enabled();
        if (next) {
            inspect_tool_set_enabled(false);
            debug_command("set inspect_mode 0");
            nav_probe_tool_set_enabled(false);
            debug_command("set nav_probe_mode 0");
        }
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "set nav_cost_probe_mode %d", next ? 1 : 0);
        debug_command(cmd);
        ui_toast(1.0f, "Nav cost probe (L-click): %s", next ? "on" : "off");
    }

    if (inspect_tool_get_enabled() && input_pressed(in, ACT_MOUSE_L)) {
        float world_x = 0.0f, world_y = 0.0f;
        renderer_screen_to_world(in->mouse.x, in->mouse.y, &world_x, &world_y);
        inspect_tool_on_click(world_x, world_y);
    } else if (nav_probe_tool_get_enabled() && input_pressed(in, ACT_MOUSE_L)) {
        float world_x = 0.0f, world_y = 0.0f;
        renderer_screen_to_world(in->mouse.x, in->mouse.y, &world_x, &world_y);
        nav_probe_tool_on_click(world_x, world_y);
    } else if (nav_cost_probe_get_enabled() && input_pressed(in, ACT_MOUSE_L)) {
        float world_x = 0.0f, world_y = 0.0f;
        renderer_screen_to_world(in->mouse.x, in->mouse.y, &world_x, &world_y);
        nav_cost_probe_on_click(world_x, world_y);
    }

    if (input_pressed(in, ACT_DEBUG_FPS)) {
        bool next = !renderer_get_fps_overlay();
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "set show_fps %d", next);
        debug_command(cmd);
        ui_toast(1.0f, "FPS overlay: %s", next ? "on" : "off");
    }

    if (input_pressed(in, ACT_DEBUG_TRACE_START)) {
        debug_command("run trace_start");
    }

    if (input_pressed(in, ACT_DEBUG_TRACE_STOP)) {
        debug_command("run trace_end");
    }

    if (input_pressed(in, ACT_DEBUG_SCREENSHOT)) {
        screenshot_trigger();
    }
}

void debug_post_frame(void)
{
    screenshot_post_frame();
}

void debug_hotkeys_init(void)
{
}

SYSTEMS_ADAPT_INPUT(sys_debug_binds_adapt, sys_debug_binds)

#endif
