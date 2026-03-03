#pragma once

#include <stdbool.h>
#include <stdint.h>

#if DEBUG_BUILD

void engine_debug_time_set_scale(float scale);
float engine_debug_time_get_scale(void);

void engine_debug_time_set_paused(bool paused);
bool engine_debug_time_get_paused(void);

void engine_debug_time_queue_step_ticks(uint32_t tick_count);
uint32_t engine_debug_time_consume_step_ticks(void);

float engine_debug_time_scale_frame_dt(float frame_dt);

void debug_command_register_time_control(void);

#else

static inline void engine_debug_time_set_scale(float scale)
{ (void)scale; }

static inline float engine_debug_time_get_scale(void)
{ return 1.0f; }

static inline void engine_debug_time_set_paused(bool paused)
{ (void)paused; }

static inline bool engine_debug_time_get_paused(void)
{ return false; }

static inline void engine_debug_time_queue_step_ticks(uint32_t tick_count)
{ (void)tick_count; }

static inline uint32_t engine_debug_time_consume_step_ticks(void)
{ return 0; }

static inline float engine_debug_time_scale_frame_dt(float frame_dt)
{ return frame_dt; }

static inline void debug_command_register_time_control(void)
{}

#endif
