#include "engine/core/input/input_backend.h"

#if !defined(HEADLESS)

#include "raylib.h"

bool input_backend_key_to_raylib_code(input_key key, int* out_code);

static bool is_mouse_code(int code)
{
    return code >= MOUSE_BUTTON_LEFT && code <= MOUSE_BUTTON_BACK;
}

bool input_backend_is_down(input_key key)
{
    int code = 0;
    if (!input_backend_key_to_raylib_code(key, &code)) return false;
    if (is_mouse_code(code)) return IsMouseButtonDown(code);
    if (code >= KEY_NULL && code <= KEY_KB_MENU) return IsKeyDown(code);
    return false;
}

bool input_backend_is_pressed(input_key key)
{
    int code = 0;
    if (!input_backend_key_to_raylib_code(key, &code)) return false;
    if (is_mouse_code(code)) return IsMouseButtonPressed(code);
    if (code >= KEY_NULL && code <= KEY_KB_MENU) return IsKeyPressed(code);
    return false;
}

input_vec2 input_backend_mouse_pos(void)
{
    Vector2 m = GetMousePosition();
    return (input_vec2){ .x = m.x, .y = m.y };
}

float input_backend_mouse_wheel(void)
{
    return GetMouseWheelMove();
}

#endif
