#pragma once

#include "game/ecs/helpers/ecs_storage_helpers.h"

bool ecs_grav_gun_get_charge(float* out_charge, float* out_max);

typedef struct {
    bool visible;
    bool overheated;
    bool draining;
    float heat;
    float max_heat;
    float world_x;
    float world_y;
} grav_gun_heat_ui_t;

bool ecs_grav_gun_get_heat_ui(grav_gun_heat_ui_t* out_view);
