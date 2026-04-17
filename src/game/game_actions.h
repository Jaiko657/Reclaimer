#pragma once

#include "engine/core/input/input.h"

extern input_action ACT_LEFT;
extern input_action ACT_RIGHT;
extern input_action ACT_UP;
extern input_action ACT_DOWN;
extern input_action ACT_INTERACT;
extern input_action ACT_TOOL_USE;
extern input_action ACT_LIFT;
extern input_action ACT_SLOT_1;
extern input_action ACT_SLOT_2;
extern input_action ACT_SLOT_3;
extern input_action ACT_INVENTORY;

void input_actions_game_register(void);
// Converts the directional input actions into a normalized 2D axis vector. (replaces it in engine input_t)
void game_input_move_axis(const input_t* in, float* out_x, float* out_y);
