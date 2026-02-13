#pragma once

#include "engine/core/input/input.h"

#include <stdbool.h>

void sys_nav_plan_strategic_adapt(float dt, const input_t* in);
void sys_nav_plan_segment_adapt(float dt, const input_t* in);

#if DEBUG_BUILD
#include "game/ecs/ecs_game.h"
void nav_plan_debug_set_logging(bool v);
bool nav_plan_debug_get_logging(void);
void nav_plan_debug_set_door_phase2(bool v);
bool nav_plan_debug_get_door_phase2(void);
/* Same area classification as nav probe tool (see world_areas_debug_log_point). */
void nav_plan_debug_log_area_context(const char* reason,
                                     float entity_x, float entity_y,
                                     float goal_x, float goal_y,
                                     const cmp_nav_plan_t* plan);
#else
static inline void nav_plan_debug_set_logging(bool v) { (void)v; }
static inline bool nav_plan_debug_get_logging(void) { return false; }
static inline void nav_plan_debug_set_door_phase2(bool v) { (void)v; }
static inline bool nav_plan_debug_get_door_phase2(void) { return true; }
#endif
