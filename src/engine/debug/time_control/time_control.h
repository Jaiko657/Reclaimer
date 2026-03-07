#pragma once

#include <stdbool.h>
#include <stdint.h>

#if DEBUG_BUILD

void engine_debug_time_set_scale(float scale);
float engine_debug_time_get_scale(void);

void engine_debug_time_set_paused(bool paused);
bool engine_debug_time_get_paused(void);

void engine_debug_time_run_for_ticks(uint32_t tick_count);
bool engine_debug_time_should_tick_when_paused(void);
void engine_debug_time_on_tick_advanced(void);
uint32_t engine_debug_time_get_run_ticks_remaining(void);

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

static inline void engine_debug_time_run_for_ticks(uint32_t tick_count)
{ (void)tick_count; }

static inline bool engine_debug_time_should_tick_when_paused(void)
{ return false; }

static inline void engine_debug_time_on_tick_advanced(void)
{}

static inline uint32_t engine_debug_time_get_run_ticks_remaining(void)
{ return 0; }

static inline float engine_debug_time_scale_frame_dt(float frame_dt)
{ return frame_dt; }

static inline void debug_command_register_time_control(void)
{}

#endif
