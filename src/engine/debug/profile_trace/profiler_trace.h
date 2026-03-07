#pragma once

#include <stdbool.h>
#include <stdint.h>

#define PROF_TRACE_ENABLE_JSON  (1 << 0)

typedef struct render_view_t render_view_t;
typedef struct {
    int tid;
    uint32_t frame_id;
    uint32_t depth;
    bool active;
} ProfilerSubscopeHandle;

#define PROFILE_SUB_BEGIN(name) profiler_subsystem_begin(name)
#define PROFILE_SUB_END(handle) profiler_subsystem_end((handle))

typedef enum {
    PROF_TRACE_METRIC_TICK = 0,
    PROF_TRACE_METRIC_PRESENT,
    PROF_TRACE_METRIC_COUNT
} prof_trace_metric_id_t;

typedef struct {
    bool has_samples;
    double last_ms;
    double avg_ms;
    double min_ms;
    double max_ms;
    uint32_t sample_count;
} prof_trace_metric_stats_t;

#if DEBUG_BUILD

void prof_trace_start(double duration_sec, int flags);
bool prof_trace_stop(const char* out_prefix);
bool prof_trace_is_active(void);
bool prof_trace_get_metric_stats(prof_trace_metric_id_t metric, prof_trace_metric_stats_t* out_stats);
void prof_trace_set_live_window_samples(uint32_t sample_count);
uint32_t prof_trace_get_live_window_samples(void);
void prof_trace_overlay_set(bool v);
bool prof_trace_overlay_get(void);
void prof_trace_overlay_draw(void);
void prof_trace_overlay_layer(const render_view_t* view, void* data);
void prof_trace_subsystems_set(bool enabled);
bool prof_trace_subsystems_get(void);

void prof_trace_frame_begin(uint32_t frame_id);
void prof_trace_frame_end(uint32_t frame_id);
void prof_trace_tick_begin(uint32_t frame_id);
void prof_trace_tick_end(uint32_t frame_id);
void prof_trace_present_begin(uint32_t frame_id);
void prof_trace_present_end(uint32_t frame_id);
void prof_trace_present_end_frame(uint32_t frame_id);
void prof_trace_phase_begin(int tid, uint32_t frame_id, const char* phase_name);
void prof_trace_phase_end(int tid, uint32_t frame_id);
void prof_trace_system_begin(int tid, uint32_t frame_id, const char* system_name);
void prof_trace_system_end(int tid, uint32_t frame_id);
ProfilerSubscopeHandle profiler_subsystem_begin(const char* subsystem_name);
void profiler_subsystem_end(ProfilerSubscopeHandle handle);

#else

static inline void prof_trace_start(double duration_sec, int flags)
{ (void)duration_sec; (void)flags; }

static inline bool prof_trace_stop(const char* out_prefix)
{ (void)out_prefix; return false; }

static inline bool prof_trace_is_active(void)
{ return false; }

static inline bool prof_trace_get_metric_stats(prof_trace_metric_id_t metric, prof_trace_metric_stats_t* out_stats)
{ (void)metric; (void)out_stats; return false; }

static inline void prof_trace_set_live_window_samples(uint32_t sample_count)
{ (void)sample_count; }

static inline uint32_t prof_trace_get_live_window_samples(void)
{ return 0; }

static inline void prof_trace_overlay_set(bool v)
{ (void)v; }

static inline bool prof_trace_overlay_get(void)
{ return false; }

static inline void prof_trace_overlay_draw(void)
{}

static inline void prof_trace_overlay_layer(const render_view_t* view, void* data)
{ (void)view; (void)data; }

static inline void prof_trace_subsystems_set(bool enabled)
{ (void)enabled; }

static inline bool prof_trace_subsystems_get(void)
{ return false; }

static inline void prof_trace_frame_begin(uint32_t frame_id)
{ (void)frame_id; }

static inline void prof_trace_frame_end(uint32_t frame_id)
{ (void)frame_id; }

static inline void prof_trace_tick_begin(uint32_t frame_id)
{ (void)frame_id; }

static inline void prof_trace_tick_end(uint32_t frame_id)
{ (void)frame_id; }

static inline void prof_trace_present_begin(uint32_t frame_id)
{ (void)frame_id; }

static inline void prof_trace_present_end(uint32_t frame_id)
{ (void)frame_id; }

static inline void prof_trace_present_end_frame(uint32_t frame_id)
{ (void)frame_id; }

static inline void prof_trace_phase_begin(int tid, uint32_t frame_id, const char* phase_name)
{ (void)tid; (void)frame_id; (void)phase_name; }

static inline void prof_trace_phase_end(int tid, uint32_t frame_id)
{ (void)tid; (void)frame_id; }

static inline void prof_trace_system_begin(int tid, uint32_t frame_id, const char* system_name)
{ (void)tid; (void)frame_id; (void)system_name; }

static inline void prof_trace_system_end(int tid, uint32_t frame_id)
{ (void)tid; (void)frame_id; }

static inline ProfilerSubscopeHandle profiler_subsystem_begin(const char* subsystem_name)
{
    (void)subsystem_name;
    return (ProfilerSubscopeHandle){
        .tid = 0,
        .frame_id = 0,
        .depth = 0,
        .active = false,
    };
}

static inline void profiler_subsystem_end(ProfilerSubscopeHandle handle)
{ (void)handle; }

#endif
