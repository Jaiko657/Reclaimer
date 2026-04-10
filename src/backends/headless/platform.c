#include "engine/core/platform/platform.h"
#include "engine/core/logger/logger.h"

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include <limits.h>
#include <sched.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef PATH_MAX
#define PATH_MAX 4096
#endif

struct platform_window {
    int width;
    int height;
};

static platform_window g_window = {0};
static int g_target_fps = 60;
static int g_ticks_remaining = 0;
static bool g_exit_requested = false;

void platform_headless_set_max_ticks(int ticks)
{
    if (ticks > 0) {
        g_ticks_remaining = ticks;
    }
}

void platform_on_game_tick(void)
{
    if (g_ticks_remaining <= 0) return;
    if (--g_ticks_remaining == 0) platform_request_exit();
}

static void log_working_dir(void)
{
    char buf[PATH_MAX];
    if (getcwd(buf, sizeof(buf))) {
        LOGC(LOGCAT_MAIN, LOG_LVL_INFO, "SYSTEM: Working Directory: %s", buf);
    }
}

void platform_init(const platform_init_opts_t* opts)
{
    g_ticks_remaining = 0;
    g_exit_requested = false;
    if (opts && opts->work_dir && opts->work_dir[0]) {
        if (chdir(opts->work_dir) != 0) {
            LOGC(LOGCAT_MAIN, LOG_LVL_FATAL,
                 "platform: failed to set working directory to '%s': %s",
                 opts->work_dir, strerror(errno));
        }
    } else {
        // Normalize CWD so relative paths like "assets/..." work when running build/src/game_headless.
        char exe[PATH_MAX];
        ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
        if (n > 0) {
            exe[n] = '\0';
            char* last_slash = strrchr(exe, '/');
            if (last_slash) {
                *last_slash = '\0';
                (void)chdir(exe);
            }
        }
    }

    log_working_dir();
}

platform_window* platform_window_create(int width, int height, const char* title, int target_fps)
{
    (void)title;
    (void)target_fps;
    g_window.width = width > 0 ? width : 0;
    g_window.height = height > 0 ? height : 0;
    return &g_window;
}

void platform_window_destroy(platform_window* window)
{
    (void)window;
}

bool platform_window_ready(const platform_window* window)
{
    return window != NULL;
}

bool platform_window_should_close(const platform_window* window)
{
    (void)window;
    return g_exit_requested;
}

bool platform_should_close(void)
{
    return platform_window_should_close(&g_window);
}

void platform_request_exit(void)
{
    g_exit_requested = true;
}

int platform_window_width(const platform_window* window)
{
    return window ? window->width : 0;
}

int platform_window_height(const platform_window* window)
{
    return window ? window->height : 0;
}

void platform_poll_events(void)
{
    // Headless runs event loop as fast as possible. Yield once per frame so
    // background worker threads (e.g. map_gen_manager's pthread) get a chance and arent starvwd
    sched_yield();
}

bool platform_dir_exists(const char* path)
{
    if (!path) return false;
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

bool platform_make_dir(const char* path)
{
    if (!path) return false;
    return mkdir(path, 0755) == 0 || errno == EEXIST;
}

bool platform_file_exists(const char* path)
{
    if (!path) return false;
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

bool platform_take_screenshot(const char* path)
{
    (void)path;
    return false;
}

void platform_set_target_fps(int fps)
{
    if (fps > 0) {
        g_target_fps = fps;
    }
}

int platform_get_target_fps(void)
{
    return g_target_fps;
}

void platform_toggle_fullscreen(void)
{
    /* Headless backend has no window */
}
