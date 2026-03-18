#pragma once

#include <stdbool.h>

#include "engine/renderer/renderer.h"

#if DEBUG_BUILD
void game_debug_door_state_overlay_set(bool v);
bool game_debug_door_state_overlay_get(void);
void draw_game_debug_door_state_overlay(const render_view_t* view);
void game_overlay_door_state_overlay(const render_view_t* view, void* data);
#else
static inline void game_debug_door_state_overlay_set(bool v) { (void)v; }
static inline bool game_debug_door_state_overlay_get(void) { return false; }
static inline void draw_game_debug_door_state_overlay(const render_view_t* view) { (void)view; }
#endif

