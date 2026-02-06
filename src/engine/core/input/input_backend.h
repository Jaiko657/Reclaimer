#pragma once

#include <stdbool.h>
#include "engine/core/input/input.h"

// Physical input queries for canonical engine keys.
bool input_backend_is_down(input_key key);
bool input_backend_is_pressed(input_key key);
input_vec2 input_backend_mouse_pos(void);
float input_backend_mouse_wheel(void);
