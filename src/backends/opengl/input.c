#include "engine/core/input/input_backend.h"
#include "opengl_ctx.h"

#include <GLFW/glfw3.h>
#include <stdbool.h>

bool input_backend_key_to_glfw_code(input_key key, int* out_code, bool* out_mouse);

static bool was_down[512];
static bool key_states[512];
static float s_mouse_wheel = 0.0f;

void input_backend_scroll_callback(double xoffset, double yoffset)
{
    (void)xoffset;
    s_mouse_wheel += (float)yoffset;
}

void input_backend_frame_sync(void)
{
    GLFWwindow* win = opengl_ctx_get_window();
    if (!win) return;

    for (int i = 0; i < 512; ++i) {
        bool down = false;
        if (i >= GLFW_MOUSE_BUTTON_1 && i <= GLFW_MOUSE_BUTTON_LAST) {
            down = glfwGetMouseButton(win, i) == GLFW_PRESS;
        } else {
            down = glfwGetKey(win, i) == GLFW_PRESS;
        }
        was_down[i] = key_states[i];
        key_states[i] = down;
    }
}

bool input_backend_is_down(input_key key)
{
    int code = 0;
    bool is_mouse = false;
    if (!input_backend_key_to_glfw_code(key, &code, &is_mouse)) return false;
    if (code < 0 || code >= 512) return false;
    if (!is_mouse && code > GLFW_KEY_LAST) return false;
    return key_states[code];
}

bool input_backend_is_pressed(input_key key)
{
    int code = 0;
    bool is_mouse = false;
    if (!input_backend_key_to_glfw_code(key, &code, &is_mouse)) return false;
    if (code < 0 || code >= 512) return false;
    if (!is_mouse && code > GLFW_KEY_LAST) return false;
    return key_states[code] && !was_down[code];
}

input_vec2 input_backend_mouse_pos(void)
{
    GLFWwindow* win = opengl_ctx_get_window();
    if (!win) return (input_vec2){ .x = 0.0f, .y = 0.0f };

    double x = 0.0;
    double y = 0.0;
    glfwGetCursorPos(win, &x, &y);
    return (input_vec2){ .x = (float)x, .y = (float)y };
}

float input_backend_mouse_wheel(void)
{
    float v = s_mouse_wheel;
    s_mouse_wheel = 0.0f;
    return v;
}
