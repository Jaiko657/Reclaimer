#pragma once

#include "engine/ecs/ecs.h"
#include "engine/core/asset/asset.h"

// Sprite view — used by the painter queue.
typedef struct {
    tex_handle_t tex;
    gfx_rect src;
    float x, y;   // world position
    float ox, oy; // origin
    float rotation_deg;
    float alpha;  // 0.0 = invisible, 1.0 = fully opaque
    gfx_color tint;
    bool highlighted;
    gfx_color highlight_color;
    bool front;
    int highlight_thickness;
} ecs_sprite_view_t;

// Sprite component helpers (render/asset-facing).
void cmp_add_sprite_handle(ecs_entity_t e, tex_handle_t h, gfx_rect src, float ox, float oy, float rotation_deg);
void cmp_add_sprite_path  (ecs_entity_t e, const char* path, gfx_rect src, float ox, float oy, float rotation_deg);
