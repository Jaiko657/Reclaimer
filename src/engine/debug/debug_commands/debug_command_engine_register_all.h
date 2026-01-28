#pragma once

#if DEBUG_BUILD
void debug_command_engine_register_all(void);
#else
static inline void debug_command_engine_register_all(void) {}
#endif

