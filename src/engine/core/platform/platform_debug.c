#if DEBUG_BUILD

#include "engine/core/platform/platform.h"
#include "engine/debug/debug_commands/debug_command_registry.h"

#include <stdio.h>

static void handle_set_platform_fps(const char* args)
{
    int fps = 0;
    if (sscanf(args, "%d", &fps) != 1 || fps <= 0) {
        dbgcmd_replyf("platform_fps: invalid FPS (must be > 0)\n");
        return;
    }
    platform_set_target_fps(fps);
    dbgcmd_replyf("platform_fps: set to %d\n", fps);
}

static void handle_get_platform_fps(const char* args)
{
    (void)args;
    int fps = platform_get_target_fps();
    dbgcmd_replyf("platform_fps: %d\n", fps);
}

static void handle_run_platform_exit(const char* args)
{
    (void)args;
    platform_request_exit();
    dbgcmd_replyf("platform_exit: requested\n");
}

void debug_command_register_platform(void)
{
    dbgcmd_register_set("platform_fps", handle_set_platform_fps);
    dbgcmd_register_get("platform_fps", handle_get_platform_fps);
    dbgcmd_register_run("platform_exit", handle_run_platform_exit);
}

#endif
