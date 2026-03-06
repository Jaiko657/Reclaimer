#pragma once

#include <stdbool.h>

#include "engine/ecs/ecs.h"
#include "engine/renderer/renderer.h"

#if DEBUG_BUILD
void game_debug_facts_overlay_set(bool v);
bool game_debug_facts_overlay_get(void);
bool game_debug_facts_overlay_set_target(ecs_entity_t e);
void game_debug_facts_overlay_clear_target(void);
bool game_debug_facts_overlay_has_explicit_target(void);
ecs_entity_t game_debug_facts_overlay_get_target(void);
void draw_game_debug_facts_overlay(const render_view_t* view);
void game_overlay_facts_overlay(const render_view_t* view, void* data);
#else
static inline void game_debug_facts_overlay_set(bool v) { (void)v; }
static inline bool game_debug_facts_overlay_get(void) { return false; }
static inline bool game_debug_facts_overlay_set_target(ecs_entity_t e) { (void)e; return false; }
static inline void game_debug_facts_overlay_clear_target(void) {}
static inline bool game_debug_facts_overlay_has_explicit_target(void) { return false; }
static inline ecs_entity_t game_debug_facts_overlay_get_target(void) { return ecs_null(); }
static inline void draw_game_debug_facts_overlay(const render_view_t* view) { (void)view; }
#endif
