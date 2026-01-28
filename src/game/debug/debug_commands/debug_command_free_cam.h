#pragma once

#if DEBUG_BUILD
void debug_command_register_free_cam(void);
#else
static inline void debug_command_register_free_cam(void) {}
#endif

