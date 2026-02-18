#if DEBUG_BUILD

#include "engine/services/visibility/visibility.h"
#include "engine/debug/debug_commands/debug_command_registry.h"

#include <stdio.h>

static void handle_set_visibility_culling(const char* args)
{
    int v = 1;
    if (sscanf(args, "%d", &v) != 1) return;
    visibility_set_culling_disabled(v == 0);
}

static void handle_get_visibility_culling(const char* args)
{
    (void)args;
    dbgcmd_replyf("visibility_culling: %d\n", visibility_is_culling_disabled() ? 0 : 1);
}

void debug_command_register_visibility(void)
{
    dbgcmd_register_set("visibility_culling", handle_set_visibility_culling);
    dbgcmd_register_get("visibility_culling", handle_get_visibility_culling);
}

#endif

