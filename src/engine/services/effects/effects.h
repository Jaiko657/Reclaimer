#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "engine/core/gfx/gfx.h"

enum {
    FX_MAX_LINES = 128,
    FX_MAX_CIRCLES = 128,
    FX_MAX_ARCS = 128,
};

typedef struct {
    gfx_vec2 a;
    gfx_vec2 b;
    float width;
    gfx_color color;
} fx_line_t;

typedef struct {
    gfx_vec2 center;
    float radius;
    float width;
    gfx_color color;
    bool filled;
} fx_circle_t;

typedef struct {
    gfx_vec2 center;
    float radius;
    float start_angle;  // degrees
    float end_angle;    // degrees
    float width;
    gfx_color color;
} fx_arc_t;

// Lines
void fx_lines_clear(void);
bool fx_line_push(gfx_vec2 a, gfx_vec2 b, float width, gfx_color color);
size_t fx_line_count(void);
const fx_line_t* fx_line_at(size_t idx);

// Circles
void fx_circles_clear(void);
bool fx_circle_push(gfx_vec2 center, float radius, float width, gfx_color color, bool filled);
size_t fx_circle_count(void);
const fx_circle_t* fx_circle_at(size_t idx);

// Arcs
void fx_arcs_clear(void);
bool fx_arc_push(gfx_vec2 center, float radius, float start_angle, float end_angle, float width, gfx_color color);
size_t fx_arc_count(void);
const fx_arc_t* fx_arc_at(size_t idx);
