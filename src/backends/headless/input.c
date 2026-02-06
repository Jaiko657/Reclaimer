#include "engine/core/input/input_backend.h"

bool input_backend_is_down(input_key key)
{
    (void)key;
    return false;
}

bool input_backend_is_pressed(input_key key)
{
    (void)key;
    return false;
}

input_vec2 input_backend_mouse_pos(void)
{
    return (input_vec2){ .x = 0.0f, .y = 0.0f };
}

float input_backend_mouse_wheel(void)
{
    return 0.0f;
}
