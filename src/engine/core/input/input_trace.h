#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/core/input/input.h"

#if DEBUG_BUILD

/*
  Text trace of per-tick input_t (logical actions, not keybinds).

  One line per tick:
    <tick> <tokens...> mx <x> my <y> mw <w>

  Action tokens:
    ACT_NAME     — held in input_t.down (not an edge this tick)
    +ACT_NAME    — input_t.pressed and input_t.down for this tick

  Mouse is optional; if omitted, mouse x/y are 0 and wheel 0.

  Replay reads the next non-comment line each scheduler tick and fills input_t.
*/

bool input_trace_open_replay(const char* path);
void input_trace_close_replay(void);
bool input_trace_is_replay_active(void);

bool input_trace_open_record(const char* path);
void input_trace_close_record(void);
bool input_trace_is_record_active(void);

/* Closes active replay/record sessions if open. */
void input_trace_stop_active(void);

/* If replay is active, fill out with replay input for current trace tick.
 * On replay file EOF: closes replay, repolls hardware, returns false so input_for_tick uses live input. */
bool input_trace_fill_input_for_tick(input_t* out);

/* Returns false on EOF or unrecoverable parse error; out is cleared on false. */
bool input_trace_read_next_input(input_t* out, uint64_t expected_tick);

void input_trace_write_tick(uint64_t tick, const input_t* in);

void input_trace_shutdown(void);

#else

static inline bool input_trace_open_replay(const char* path) { (void)path; return false; }
static inline void input_trace_close_replay(void) {}
static inline bool input_trace_is_replay_active(void) { return false; }

static inline bool input_trace_open_record(const char* path) { (void)path; return false; }
static inline void input_trace_close_record(void) {}
static inline bool input_trace_is_record_active(void) { return false; }

static inline void input_trace_stop_active(void) {}
static inline bool input_trace_fill_input_for_tick(input_t* out) { (void)out; return false; }
static inline bool input_trace_read_next_input(input_t* out, uint64_t expected_tick)
{
    (void)out;
    (void)expected_tick;
    return false;
}
static inline void input_trace_write_tick(uint64_t tick, const input_t* in)
{
    (void)tick;
    (void)in;
}
static inline void input_trace_shutdown(void) {}

#endif
