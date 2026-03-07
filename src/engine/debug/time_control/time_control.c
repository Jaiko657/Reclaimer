#if DEBUG_BUILD

#include "engine/debug/time_control/time_control.h"

#include "engine/debug/debug_commands/debug_command_registry.h"

#include <stdio.h>

static float g_time_scale = 1.0f;
static bool g_paused = false;
static uint32_t g_run_ticks_remaining = 0;

void engine_debug_time_set_scale(float scale)
{
    if (scale < 0.0f) scale = 0.0f;
    g_time_scale = scale;
}

float engine_debug_time_get_scale(void)
{
    return g_time_scale;
}

void engine_debug_time_set_paused(bool paused)
{
    g_paused = paused;
}

bool engine_debug_time_get_paused(void)
{
    return g_paused;
}

void engine_debug_time_run_for_ticks(uint32_t tick_count)
{
    if (tick_count == 0) return;
    g_run_ticks_remaining += tick_count;
    g_paused = false;
}

bool engine_debug_time_should_tick_when_paused(void)
{
    return !g_paused || g_run_ticks_remaining > 0;
}

void engine_debug_time_on_tick_advanced(void)
{
    if (g_run_ticks_remaining == 0) return;
    g_run_ticks_remaining--;
    if (g_run_ticks_remaining == 0) {
        g_paused = true;
    }
}

uint32_t engine_debug_time_get_run_ticks_remaining(void)
{
    return g_run_ticks_remaining;
}

float engine_debug_time_scale_frame_dt(float frame_dt)
{
    if (g_paused) return 0.0f;
    return frame_dt * g_time_scale;
}

static void handle_set_engine_time_scale(const char* args)
{
    float scale = 0.0f;
    if (sscanf(args, "%f", &scale) != 1 || scale < 0.0f) {
        dbgcmd_replyf("usage: set engine_time_scale <float>=0+\n");
        return;
    }
    engine_debug_time_set_scale(scale);
    dbgcmd_replyf("engine_time_scale: %.3f\n", g_time_scale);
}

static void handle_get_engine_time_scale(const char* args)
{
    (void)args;
    dbgcmd_replyf("engine_time_scale: %.3f\n", engine_debug_time_get_scale());
}

static void handle_set_engine_pause(const char* args)
{
    int paused = 0;
    if (sscanf(args, "%d", &paused) != 1) {
        dbgcmd_replyf("usage: set engine_pause <0|1>\n");
        return;
    }
    engine_debug_time_set_paused(paused != 0);
    dbgcmd_replyf("engine_pause: %s\n", g_paused ? "true" : "false");
}

static void handle_get_engine_pause(const char* args)
{
    (void)args;
    dbgcmd_replyf("engine_pause: %s\n", engine_debug_time_get_paused() ? "true" : "false");
}

static void handle_run_engine_run_ticks(const char* args)
{
    unsigned int tick_count = 1;
    if (args && *skip_ws(args)) {
        if (sscanf(args, "%u", &tick_count) != 1 || tick_count == 0) {
            dbgcmd_replyf("usage: run engine_run_ticks [count>0]\n");
            return;
        }
    }

    engine_debug_time_run_for_ticks((uint32_t)tick_count);
    dbgcmd_replyf("engine_run_ticks: queued %u\n", tick_count);
}

static void handle_get_engine_run_ticks(const char* args)
{
    (void)args;
    dbgcmd_replyf("engine_run_ticks: %u\n", g_run_ticks_remaining);
}

void debug_command_register_time_control(void)
{
    dbgcmd_register_set("engine_time_scale", handle_set_engine_time_scale);
    dbgcmd_register_get("engine_time_scale", handle_get_engine_time_scale);
    dbgcmd_register_set("engine_pause", handle_set_engine_pause);
    dbgcmd_register_get("engine_pause", handle_get_engine_pause);
    dbgcmd_register_get("engine_run_ticks", handle_get_engine_run_ticks);
    dbgcmd_register_run("engine_run_ticks", handle_run_engine_run_ticks);
}

#endif
