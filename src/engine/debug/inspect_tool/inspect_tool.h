#pragma once

#include <stdbool.h>

#if DEBUG_BUILD
void inspect_tool_set_enabled(bool v);
bool inspect_tool_get_enabled(void);
void inspect_tool_on_click(float world_x, float world_y);
void debug_command_register_inspect_tool(void);
#else
static inline void inspect_tool_set_enabled(bool v)              { (void)v; }
static inline bool inspect_tool_get_enabled(void)                { return false; }
static inline void inspect_tool_on_click(float x, float y)       { (void)x; (void)y; }
static inline void debug_command_register_inspect_tool(void)     {}
#endif
