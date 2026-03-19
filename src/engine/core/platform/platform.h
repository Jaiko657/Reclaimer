#pragma once
#include <stdbool.h>

typedef struct platform_window platform_window;

typedef struct platform_init_opts {
    // Optional working directory override. If NULL/empty, backend default is used.
    const char* work_dir;
} platform_init_opts_t;

// Headless builds may need to normalize the working directory for relative asset paths.
void platform_init(const platform_init_opts_t* opts);

// Window lifecycle.
platform_window* platform_window_create(int width, int height, const char* title, int target_fps);
void platform_window_destroy(platform_window* window);
bool platform_window_ready(const platform_window* window);
bool platform_window_should_close(const platform_window* window);
int platform_window_width(const platform_window* window);
int platform_window_height(const platform_window* window);
void platform_poll_events(void);
bool platform_should_close(void);
void platform_request_exit(void);

// Filesystem helpers.
bool platform_dir_exists(const char* path);
bool platform_make_dir(const char* path);
bool platform_file_exists(const char* path);

// Screenshot capture (path should be a writable file).
bool platform_take_screenshot(const char* path);

// FPS control.
void platform_set_target_fps(int fps);
int platform_get_target_fps(void);

// Window state.
void platform_toggle_fullscreen(void);

/* Exit after this many game ticks (counted per outer loop frame). Works on all backends.
   Headless time_frame_dt() is fixed at 1/60 so 1 frame == 1 tick exactly.
   Windowed backends at 60 fps vsync are also ~1 tick per frame. */
void platform_headless_set_max_ticks(int ticks);
