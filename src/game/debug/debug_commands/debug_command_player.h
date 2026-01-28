#pragma once

#if DEBUG_BUILD
void debug_command_register_player(void);
#else
static inline void debug_command_register_player(void) {}
#endif

