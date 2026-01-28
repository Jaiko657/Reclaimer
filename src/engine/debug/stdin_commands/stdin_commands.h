#pragma once

#if DEBUG_BUILD && defined(__linux__)
void debug_stdin_init(void);
void debug_stdin_shutdown(void);
#else
static inline void debug_stdin_init(void) { }
static inline void debug_stdin_shutdown(void) { }
#endif
