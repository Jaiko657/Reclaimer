#include "engine/debug/screenshot/screenshot.h"

#if DEBUG_BUILD

#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/core/platform/platform.h"
#include "engine/services/toast/toast.h"

#include <stdio.h>

static bool s_pending = false;

void screenshot_trigger(void)
{
    s_pending = true;
}

void screenshot_post_frame(void)
{
    if (!s_pending) return;
    s_pending = false;

    const char* dir = "screenshots";
    if (!platform_dir_exists(dir)) {
        if (!platform_make_dir(dir)) {
            ui_toast(2.0f, "Screenshot failed: can't create '%s'", dir);
            return;
        }
    }

    static int s_next = 0;
    char path[512];
    for (int attempt = 0; attempt < 10000; ++attempt) {
        int idx = s_next + attempt;
        snprintf(path, sizeof(path), "%s/screenshot_%05d.png", dir, idx);
        if (platform_file_exists(path)) continue;

        if (!platform_take_screenshot(path)) {
            ui_toast(2.0f, "Screenshot failed: capture error");
            return;
        }
        s_next = idx + 1;
        ui_toast(2.0f, "Saved screenshot: %s", path);
        return;
    }

    ui_toast(2.0f, "Screenshot failed: no free filename");
}

static void handle_run_screenshot(const char* args)
{
    (void)args;
    screenshot_trigger();
}

void debug_command_register_screenshot(void)
{
    dbgcmd_register_run("screenshot", handle_run_screenshot);
}

#endif
