#include "engine/core/platform/platform.h"
#include "engine/core/logger/logger.h"

#include "raylib.h"
#include <stddef.h>

struct platform_window {
    int width;
    int height;
};

static platform_window g_window = {0};
static int g_ticks_remaining = 0;
static bool g_exit_requested = false;
static int g_target_fps = 0;

void platform_init(const platform_init_opts_t* opts)
{
    const char* work_dir = (opts && opts->work_dir && opts->work_dir[0])
        ? opts->work_dir
        : GetApplicationDirectory();
    if (!ChangeDirectory(work_dir)) {
        LOGC(LOGCAT_MAIN, LOG_LVL_FATAL,
             "platform: failed to set working directory to '%s'", work_dir);
    }
    g_ticks_remaining = 0;
    g_exit_requested = false;
}

platform_window* platform_window_create(int width, int height, const char* title, int target_fps)
{
    // SetConfigFlags(FLAG_WINDOW_RESIZABLE);  // TODO: allow manual window resizing
    InitWindow(width, height, title ? title : "Game");
    if (!IsWindowReady()) {
        CloseWindow();
        return NULL;
    }
    SetExitKey(KEY_NULL); // I dont like escape closing window

    g_window.width = width;
    g_window.height = height;
    g_target_fps = target_fps >= 0 ? target_fps : 60;
    SetTargetFPS(g_target_fps);
    return &g_window;
}

void platform_window_destroy(platform_window* window)
{
    (void)window;
    if (IsWindowReady()) CloseWindow();
}

bool platform_window_ready(const platform_window* window)
{
    (void)window;
    return IsWindowReady();
}

bool platform_window_should_close(const platform_window* window)
{
    (void)window;
    if (g_exit_requested) return true;
    if (!IsWindowReady()) return true;
    return WindowShouldClose();
}

int platform_window_width(const platform_window* window)
{
    (void)window;
    return GetScreenWidth();
}

int platform_window_height(const platform_window* window)
{
    (void)window;
    return GetScreenHeight();
}

void platform_poll_events(void)
{
    PollInputEvents();
}

bool platform_should_close(void)
{
    return platform_window_should_close(&g_window);
}

void platform_request_exit(void)
{
    g_exit_requested = true;
}

bool platform_dir_exists(const char* path)
{
    return path && DirectoryExists(path);
}

bool platform_make_dir(const char* path)
{
    return path && (MakeDirectory(path) == 0);
}

bool platform_file_exists(const char* path)
{
    return path && FileExists(path);
}

bool platform_take_screenshot(const char* path)
{
    if (!path) return false;
    TakeScreenshot(path);
    return true;
}

void platform_set_target_fps(int fps)
{
    if (fps > 0) {
        g_target_fps = fps;
        SetTargetFPS(fps);
    }
}

int platform_get_target_fps(void)
{
    return g_target_fps;
}

void platform_toggle_fullscreen(void)
{
    ToggleFullscreen();
}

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
