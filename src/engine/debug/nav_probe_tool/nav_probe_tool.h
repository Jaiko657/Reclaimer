#pragma once

#include <stdbool.h>

#if DEBUG_BUILD
void nav_probe_tool_set_enabled(bool v);
bool nav_probe_tool_get_enabled(void);
void nav_probe_tool_on_click(float world_x, float world_y);
void debug_command_register_nav_probe_tool(void);
#else
static inline void nav_probe_tool_set_enabled(bool v)          { (void)v; }
static inline bool nav_probe_tool_get_enabled(void)            { return false; }
static inline void nav_probe_tool_on_click(float x, float y)   { (void)x; (void)y; }
static inline void debug_command_register_nav_probe_tool(void) {}
#endif
