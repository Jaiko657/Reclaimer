#pragma once

#include <stdbool.h>

#if DEBUG_BUILD

void nav_cost_probe_set_enabled(bool v);
bool nav_cost_probe_get_enabled(void);
void nav_cost_probe_on_click(float world_x, float world_y);
void debug_command_register_nav_cost_probe(void);

#endif
