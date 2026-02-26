#pragma once

#include <stdbool.h>

#if DEBUG_BUILD
void location_point_tool_set_enabled(bool v);
bool location_point_tool_get_enabled(void);
void location_point_log(float world_x, float world_y);
void location_point_tool_on_click(float world_x, float world_y);
void debug_command_register_location_point_tool(void);
#else
static inline void location_point_tool_set_enabled(bool v)            { (void)v; }
static inline bool location_point_tool_get_enabled(void)              { return false; }
static inline void location_point_log(float x, float y)               { (void)x; (void)y; }
static inline void location_point_tool_on_click(float x, float y)     { (void)x; (void)y; }
static inline void debug_command_register_location_point_tool(void)    {}
#endif
