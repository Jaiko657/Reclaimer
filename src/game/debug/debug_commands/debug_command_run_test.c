#include "engine/debug/debug_commands/debug_command_registry.h"

#if DEBUG_BUILD

/* `run test` — one-shot local test setup (visibility off, free cam, nav target tool, AI log,
 * nav-plan overlay on). */

static void handle_run_test(const char* args)
{
    (void)args;
    debug_command("set visibility_culling 0");
    debug_command("set free_cam_zoom 1");
    debug_command("set free_cam 1");
    debug_command("set nav_target_tool ai_nav exact point");
    debug_command("set ai_log 1");
    debug_command("set show_nav_plan 1");
}

void debug_command_register_run_test(void)
{
    dbgcmd_register_run("test", handle_run_test);
}

#endif
