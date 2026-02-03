#include "engine/services/effects/effects.h"

// Lines
static fx_line_t g_lines[FX_MAX_LINES];
static size_t g_line_count = 0;

void fx_lines_clear(void)
{
    g_line_count = 0;
}

bool fx_line_push(gfx_vec2 a, gfx_vec2 b, float width, gfx_color color)
{
    if (g_line_count >= FX_MAX_LINES) return false;
    g_lines[g_line_count++] = (fx_line_t){
        .a = a,
        .b = b,
        .width = width,
        .color = color,
    };
    return true;
}

size_t fx_line_count(void)
{
    return g_line_count;
}

const fx_line_t* fx_line_at(size_t idx)
{
    if (idx >= g_line_count) return NULL;
    return &g_lines[idx];
}

// Circles
static fx_circle_t g_circles[FX_MAX_CIRCLES];
static size_t g_circle_count = 0;

void fx_circles_clear(void)
{
    g_circle_count = 0;
}

bool fx_circle_push(gfx_vec2 center, float radius, float width, gfx_color color, bool filled)
{
    if (g_circle_count >= FX_MAX_CIRCLES) return false;
    g_circles[g_circle_count++] = (fx_circle_t){
        .center = center,
        .radius = radius,
        .width = width,
        .color = color,
        .filled = filled,
    };
    return true;
}

size_t fx_circle_count(void)
{
    return g_circle_count;
}

const fx_circle_t* fx_circle_at(size_t idx)
{
    if (idx >= g_circle_count) return NULL;
    return &g_circles[idx];
}

// Arcs
static fx_arc_t g_arcs[FX_MAX_ARCS];
static size_t g_arc_count = 0;

void fx_arcs_clear(void)
{
    g_arc_count = 0;
}

bool fx_arc_push(gfx_vec2 center, float radius, float start_angle, float end_angle, float width, gfx_color color)
{
    if (g_arc_count >= FX_MAX_ARCS) return false;
    g_arcs[g_arc_count++] = (fx_arc_t){
        .center = center,
        .radius = radius,
        .start_angle = start_angle,
        .end_angle = end_angle,
        .width = width,
        .color = color,
    };
    return true;
}

size_t fx_arc_count(void)
{
    return g_arc_count;
}

const fx_arc_t* fx_arc_at(size_t idx)
{
    if (idx >= g_arc_count) return NULL;
    return &g_arcs[idx];
}
