#pragma once

#include <stdbool.h>

typedef struct render_view_t render_view_t;

void game_debug_nav_dynamic_overlay_set(bool v);
bool game_debug_nav_dynamic_overlay_get(void);

#if DEBUG_BUILD
void game_overlay_nav_dynamic_overlay(const render_view_t* view, void* data);
#endif
