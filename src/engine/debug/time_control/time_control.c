#if DEBUG_BUILD

#include "engine/debug/time_control/time_control.h"

#include "engine/debug/debug_commands/debug_command_registry.h"

#include <stdio.h>

static float g_time_scale = 1.0f;
static bool g_paused = false;
static uint32_t g_step_ticks = 0;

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

void engine_debug_time_queue_step_ticks(uint32_t tick_count)
{
    if (tick_count == 0) return;
    g_paused = true;
    g_step_ticks += tick_count;
}

uint32_t engine_debug_time_consume_step_ticks(void)
{
    uint32_t tick_count = g_step_ticks;
    g_step_ticks = 0;
    return tick_count;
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

static void handle_run_engine_step_ticks(const char* args)
{
    unsigned int tick_count = 1;
    if (args && *skip_ws(args)) {
        if (sscanf(args, "%u", &tick_count) != 1 || tick_count == 0) {
            dbgcmd_replyf("usage: run engine_step_ticks [count>0]\n");
            return;
        }
    }

    engine_debug_time_queue_step_ticks((uint32_t)tick_count);
    dbgcmd_replyf("engine_step_ticks: queued %u\n", tick_count);
}

static void handle_get_engine_step_ticks(const char* args)
{
    (void)args;
    dbgcmd_replyf("engine_step_ticks: %u\n", g_step_ticks);
}

void debug_command_register_time_control(void)
{
    dbgcmd_register_set("engine_time_scale", handle_set_engine_time_scale);
    dbgcmd_register_get("engine_time_scale", handle_get_engine_time_scale);
    dbgcmd_register_set("engine_pause", handle_set_engine_pause);
    dbgcmd_register_get("engine_pause", handle_get_engine_pause);
    dbgcmd_register_get("engine_step_ticks", handle_get_engine_step_ticks);
    dbgcmd_register_run("engine_step_ticks", handle_run_engine_step_ticks);
}

#endif
