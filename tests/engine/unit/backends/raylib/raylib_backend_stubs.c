#include "raylib.h"

static TraceLogCallback g_trace_cb = 0;
static double g_time = 0.0;
static float g_frame_dt = 0.0f;
static int g_fps = 0;

void raylib_backend_stub_reset(void)
{
    g_trace_cb = 0;
    g_time = 0.0;
    g_frame_dt = 0.0f;
    g_fps = 0;
}

TraceLogCallback raylib_backend_stub_trace_callback(void)
{
    return g_trace_cb;
}

void raylib_backend_stub_set_time(double t)
{
    g_time = t;
}

void raylib_backend_stub_set_frame_dt(float dt)
{
    g_frame_dt = dt;
}

void raylib_backend_stub_set_fps(int fps)
{
    g_fps = fps;
}

void SetTraceLogCallback(TraceLogCallback callback)
{
    g_trace_cb = callback;
}

double GetTime(void)
{
    return g_time;
}

float GetFrameTime(void)
{
    return g_frame_dt;
}

int GetFPS(void)
{
    return g_fps;
}
