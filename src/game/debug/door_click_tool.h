#pragma once

#include <stdbool.h>

#if DEBUG_BUILD
void door_lock_toggle_tool_set_enabled(bool v);
bool door_lock_toggle_tool_get_enabled(void);
void door_lock_toggle_tool_on_click(float world_x, float world_y);
void debug_command_register_door_lock_toggle_tool(void);
#else
static inline void door_lock_toggle_tool_set_enabled(bool v) { (void)v; }
static inline bool door_lock_toggle_tool_get_enabled(void) { return false; }
static inline void door_lock_toggle_tool_on_click(float world_x, float world_y) { (void)world_x; (void)world_y; }
static inline void debug_command_register_door_lock_toggle_tool(void) {}
#endif
