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

static void handle_run_visibility_fade_out(const char* args)
{
    float duration_sec = 0.0f;
    if (sscanf(args, "%f", &duration_sec) != 1) {
        dbgcmd_replyf("usage: run visibility_fade_out <duration_sec>\n");
        return;
    }
    visibility_fade_out(duration_sec);
    dbgcmd_replyf("visibility_fade_out: duration=%.3f alpha=%.3f\n",
                  visibility_global_fade_duration(),
                  visibility_global_fade_alpha());
}

static void handle_run_visibility_fade_in(const char* args)
{
    float duration_sec = 0.0f;
    if (sscanf(args, "%f", &duration_sec) != 1) {
        dbgcmd_replyf("usage: run visibility_fade_in <duration_sec>\n");
        return;
    }
    visibility_fade_in(duration_sec);
    dbgcmd_replyf("visibility_fade_in: duration=%.3f alpha=%.3f\n",
                  visibility_global_fade_duration(),
                  visibility_global_fade_alpha());
}

static void handle_get_visibility_fade(const char* args)
{
    (void)args;
    dbgcmd_replyf("visibility_fade: duration=%.3f alpha=%.3f\n",
                  visibility_global_fade_duration(),
                  visibility_global_fade_alpha());
}

static void handle_set_visibility_fade(const char* args)
{
    float alpha = 1.0f;
    if (sscanf(args, "%f", &alpha) != 1) {
        dbgcmd_replyf("usage: set visibility_fade <0..1>\n");
        return;
    }
    visibility_set_global_fade_alpha(alpha);
    dbgcmd_replyf("visibility_fade: duration=%.3f alpha=%.3f\n",
                  visibility_global_fade_duration(),
                  visibility_global_fade_alpha());
}

void debug_command_register_visibility(void)
{
    dbgcmd_register_set("visibility_culling", handle_set_visibility_culling);
    dbgcmd_register_get("visibility_culling", handle_get_visibility_culling);
    dbgcmd_register_run("visibility_fade_out", handle_run_visibility_fade_out);
    dbgcmd_register_run("visibility_fade_in", handle_run_visibility_fade_in);
    dbgcmd_register_get("visibility_fade", handle_get_visibility_fade);
    dbgcmd_register_set("visibility_fade", handle_set_visibility_fade);
}

#endif
