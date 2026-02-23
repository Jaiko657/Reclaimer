#pragma once

#include <stdbool.h>

#include "engine/renderer/renderer.h"

#if DEBUG_BUILD
void game_debug_ai_hearing_overlay_set(bool v);
bool game_debug_ai_hearing_overlay_get(void);
void game_debug_ai_hearing_overlay_mark_door(int door_id);
void draw_game_debug_ai_hearing_overlay(const render_view_t* view);
void game_overlay_ai_hearing_overlay(const render_view_t* view, void* data);
#else
static inline void game_debug_ai_hearing_overlay_set(bool v) { (void)v; }
static inline bool game_debug_ai_hearing_overlay_get(void) { return false; }
static inline void game_debug_ai_hearing_overlay_mark_door(int door_id) { (void)door_id; }
static inline void draw_game_debug_ai_hearing_overlay(const render_view_t* view) { (void)view; }
#endif
