#pragma once

#include <stdbool.h>

#if DEBUG_BUILD
void drop_effect_tool_set_enabled(bool v);
bool drop_effect_tool_get_enabled(void);
void drop_effect_tool_on_click(float world_x, float world_y);
void debug_command_register_drop_effect_tool(void);
#else
static inline void drop_effect_tool_set_enabled(bool v) { (void)v; }
static inline bool drop_effect_tool_get_enabled(void) { return false; }
static inline void drop_effect_tool_on_click(float world_x, float world_y) { (void)world_x; (void)world_y; }
static inline void debug_command_register_drop_effect_tool(void) {}
#endif
