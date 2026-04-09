#if DEBUG_BUILD

#include "engine/debug/debug_commands/debug_command_engine_register_all.h"
#include "engine/debug/debug_commands/debug_command_exec_file.h"

void debug_command_register_platform(void); // in platform_debug.c
void debug_command_register_renderer(void); // in renderer_debug.c
void debug_command_register_camera(void); // in camera_debug.c
void debug_command_register_inspect_tool(void); // in inspect_tool.c
void debug_command_register_location_point_tool(void); // in nav_probe_tool.c
void debug_command_register_nav_cost_probe(void); // in nav_cost_probe.c
void debug_command_register_asset(void); // in asset_debug.c
void debug_command_register_engine_manager(void); // in engine_manager_debug.c
void debug_command_register_profiler(void); // in profiler_trace.c
void debug_command_register_screenshot(void); // in screenshot.c
void debug_command_register_visibility(void); // in visibility_debug.c
void debug_command_register_ecs(void); // in ecs_engine_debug.c
void debug_command_register_name_entity_map(void); // in name_entity_map.c
void debug_command_register_room_entity_map(void); // in room_entity_map_debug.c
void debug_command_register_logger(void); // in logger_debug.c
void debug_command_register_engine_scenes(void); // in engine_scenes_debug.c
void debug_command_register_input(void); // in input_debug.c
void debug_command_register_room_graph(void); // in room_graph_debug.c
void debug_command_register_time_control(void); // in time_control.c
void debug_command_register_spawn_prefab(void); // in spawn_prefab_debug.c
void debug_command_register_inspect_entity(void); // in inspect_entity_debug.c

void debug_command_engine_register_all(void)
{
    debug_command_register_platform();
    debug_command_register_renderer();
    debug_command_register_camera();
    debug_command_register_inspect_tool();
    debug_command_register_location_point_tool();
    debug_command_register_nav_cost_probe();
    debug_command_register_asset();
    debug_command_register_engine_manager();
    debug_command_register_profiler();
    debug_command_register_screenshot();
    debug_command_register_visibility();
    debug_command_register_ecs();
    debug_command_register_name_entity_map();
    debug_command_register_room_entity_map();
    debug_command_register_logger();
    debug_command_register_engine_scenes();
    debug_command_register_input();
    debug_command_register_room_graph();
    debug_command_register_exec_file();
    debug_command_register_time_control();
    debug_command_register_spawn_prefab();
    debug_command_register_inspect_entity();
}

#endif
