#pragma once

#if DEBUG_BUILD
void debug_command_register_exec_file(void);
void debug_exec_file_on_frame(void);
void debug_exec_file_on_tick(void);
#else
static inline void debug_command_register_exec_file(void) {}
static inline void debug_exec_file_on_frame(void) {}
static inline void debug_exec_file_on_tick(void) {}
#endif
