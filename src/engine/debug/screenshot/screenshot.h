#pragma once

#if DEBUG_BUILD
void screenshot_trigger(void);
void screenshot_post_frame(void);
void debug_command_register_screenshot(void);
#else
static inline void screenshot_trigger(void)                 {}
static inline void screenshot_post_frame(void)              {}
static inline void debug_command_register_screenshot(void)  {}
#endif
