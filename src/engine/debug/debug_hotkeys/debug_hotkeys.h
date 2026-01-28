#pragma once


#if DEBUG_BUILD
void debug_post_frame(void);
void debug_hotkeys_init(void);
#else
static inline void debug_post_frame(void) { }
static inline void debug_hotkeys_init(void) { }
#endif
