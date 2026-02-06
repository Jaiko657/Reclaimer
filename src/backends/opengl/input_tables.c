#include "engine/core/input/input.h"

#include <GLFW/glfw3.h>
#include <stdbool.h>

bool input_backend_key_to_glfw_code(input_key key, int* out_code, bool* out_mouse)
{
    if (!out_code || !out_mouse) return false;

    *out_mouse = false;
    switch (key) {
    case INPUT_KEY_APOSTROPHE: *out_code = GLFW_KEY_APOSTROPHE; return true;
    case INPUT_KEY_COMMA: *out_code = GLFW_KEY_COMMA; return true;
    case INPUT_KEY_MINUS: *out_code = GLFW_KEY_MINUS; return true;
    case INPUT_KEY_PERIOD: *out_code = GLFW_KEY_PERIOD; return true;
    case INPUT_KEY_SLASH: *out_code = GLFW_KEY_SLASH; return true;
    case INPUT_KEY_ZERO: *out_code = GLFW_KEY_0; return true;
    case INPUT_KEY_ONE: *out_code = GLFW_KEY_1; return true;
    case INPUT_KEY_TWO: *out_code = GLFW_KEY_2; return true;
    case INPUT_KEY_THREE: *out_code = GLFW_KEY_3; return true;
    case INPUT_KEY_FOUR: *out_code = GLFW_KEY_4; return true;
    case INPUT_KEY_FIVE: *out_code = GLFW_KEY_5; return true;
    case INPUT_KEY_SIX: *out_code = GLFW_KEY_6; return true;
    case INPUT_KEY_SEVEN: *out_code = GLFW_KEY_7; return true;
    case INPUT_KEY_EIGHT: *out_code = GLFW_KEY_8; return true;
    case INPUT_KEY_NINE: *out_code = GLFW_KEY_9; return true;
    case INPUT_KEY_SEMICOLON: *out_code = GLFW_KEY_SEMICOLON; return true;
    case INPUT_KEY_EQUAL: *out_code = GLFW_KEY_EQUAL; return true;
    case INPUT_KEY_A: *out_code = GLFW_KEY_A; return true;
    case INPUT_KEY_B: *out_code = GLFW_KEY_B; return true;
    case INPUT_KEY_C: *out_code = GLFW_KEY_C; return true;
    case INPUT_KEY_D: *out_code = GLFW_KEY_D; return true;
    case INPUT_KEY_E: *out_code = GLFW_KEY_E; return true;
    case INPUT_KEY_F: *out_code = GLFW_KEY_F; return true;
    case INPUT_KEY_G: *out_code = GLFW_KEY_G; return true;
    case INPUT_KEY_H: *out_code = GLFW_KEY_H; return true;
    case INPUT_KEY_I: *out_code = GLFW_KEY_I; return true;
    case INPUT_KEY_J: *out_code = GLFW_KEY_J; return true;
    case INPUT_KEY_K: *out_code = GLFW_KEY_K; return true;
    case INPUT_KEY_L: *out_code = GLFW_KEY_L; return true;
    case INPUT_KEY_M: *out_code = GLFW_KEY_M; return true;
    case INPUT_KEY_N: *out_code = GLFW_KEY_N; return true;
    case INPUT_KEY_O: *out_code = GLFW_KEY_O; return true;
    case INPUT_KEY_P: *out_code = GLFW_KEY_P; return true;
    case INPUT_KEY_Q: *out_code = GLFW_KEY_Q; return true;
    case INPUT_KEY_R: *out_code = GLFW_KEY_R; return true;
    case INPUT_KEY_S: *out_code = GLFW_KEY_S; return true;
    case INPUT_KEY_T: *out_code = GLFW_KEY_T; return true;
    case INPUT_KEY_U: *out_code = GLFW_KEY_U; return true;
    case INPUT_KEY_V: *out_code = GLFW_KEY_V; return true;
    case INPUT_KEY_W: *out_code = GLFW_KEY_W; return true;
    case INPUT_KEY_X: *out_code = GLFW_KEY_X; return true;
    case INPUT_KEY_Y: *out_code = GLFW_KEY_Y; return true;
    case INPUT_KEY_Z: *out_code = GLFW_KEY_Z; return true;
    case INPUT_KEY_LEFT_BRACKET: *out_code = GLFW_KEY_LEFT_BRACKET; return true;
    case INPUT_KEY_BACKSLASH: *out_code = GLFW_KEY_BACKSLASH; return true;
    case INPUT_KEY_RIGHT_BRACKET: *out_code = GLFW_KEY_RIGHT_BRACKET; return true;
    case INPUT_KEY_GRAVE: *out_code = GLFW_KEY_GRAVE_ACCENT; return true;
    case INPUT_KEY_SPACE: *out_code = GLFW_KEY_SPACE; return true;
    case INPUT_KEY_ESCAPE: *out_code = GLFW_KEY_ESCAPE; return true;
    case INPUT_KEY_ENTER: *out_code = GLFW_KEY_ENTER; return true;
    case INPUT_KEY_TAB: *out_code = GLFW_KEY_TAB; return true;
    case INPUT_KEY_BACKSPACE: *out_code = GLFW_KEY_BACKSPACE; return true;
    case INPUT_KEY_INSERT: *out_code = GLFW_KEY_INSERT; return true;
    case INPUT_KEY_DELETE: *out_code = GLFW_KEY_DELETE; return true;
    case INPUT_KEY_RIGHT: *out_code = GLFW_KEY_RIGHT; return true;
    case INPUT_KEY_LEFT: *out_code = GLFW_KEY_LEFT; return true;
    case INPUT_KEY_DOWN: *out_code = GLFW_KEY_DOWN; return true;
    case INPUT_KEY_UP: *out_code = GLFW_KEY_UP; return true;
    case INPUT_KEY_PAGE_UP: *out_code = GLFW_KEY_PAGE_UP; return true;
    case INPUT_KEY_PAGE_DOWN: *out_code = GLFW_KEY_PAGE_DOWN; return true;
    case INPUT_KEY_HOME: *out_code = GLFW_KEY_HOME; return true;
    case INPUT_KEY_END: *out_code = GLFW_KEY_END; return true;
    case INPUT_KEY_CAPS_LOCK: *out_code = GLFW_KEY_CAPS_LOCK; return true;
    case INPUT_KEY_SCROLL_LOCK: *out_code = GLFW_KEY_SCROLL_LOCK; return true;
    case INPUT_KEY_NUM_LOCK: *out_code = GLFW_KEY_NUM_LOCK; return true;
    case INPUT_KEY_PRINT_SCREEN: *out_code = GLFW_KEY_PRINT_SCREEN; return true;
    case INPUT_KEY_PAUSE: *out_code = GLFW_KEY_PAUSE; return true;
    case INPUT_KEY_F1: *out_code = GLFW_KEY_F1; return true;
    case INPUT_KEY_F2: *out_code = GLFW_KEY_F2; return true;
    case INPUT_KEY_F3: *out_code = GLFW_KEY_F3; return true;
    case INPUT_KEY_F4: *out_code = GLFW_KEY_F4; return true;
    case INPUT_KEY_F5: *out_code = GLFW_KEY_F5; return true;
    case INPUT_KEY_F6: *out_code = GLFW_KEY_F6; return true;
    case INPUT_KEY_F7: *out_code = GLFW_KEY_F7; return true;
    case INPUT_KEY_F8: *out_code = GLFW_KEY_F8; return true;
    case INPUT_KEY_F9: *out_code = GLFW_KEY_F9; return true;
    case INPUT_KEY_F10: *out_code = GLFW_KEY_F10; return true;
    case INPUT_KEY_F11: *out_code = GLFW_KEY_F11; return true;
    case INPUT_KEY_F12: *out_code = GLFW_KEY_F12; return true;
    case INPUT_KEY_LEFT_SHIFT: *out_code = GLFW_KEY_LEFT_SHIFT; return true;
    case INPUT_KEY_LEFT_CONTROL: *out_code = GLFW_KEY_LEFT_CONTROL; return true;
    case INPUT_KEY_LEFT_ALT: *out_code = GLFW_KEY_LEFT_ALT; return true;
    case INPUT_KEY_LEFT_SUPER: *out_code = GLFW_KEY_LEFT_SUPER; return true;
    case INPUT_KEY_RIGHT_SHIFT: *out_code = GLFW_KEY_RIGHT_SHIFT; return true;
    case INPUT_KEY_RIGHT_CONTROL: *out_code = GLFW_KEY_RIGHT_CONTROL; return true;
    case INPUT_KEY_RIGHT_ALT: *out_code = GLFW_KEY_RIGHT_ALT; return true;
    case INPUT_KEY_RIGHT_SUPER: *out_code = GLFW_KEY_RIGHT_SUPER; return true;
    case INPUT_KEY_KB_MENU: *out_code = GLFW_KEY_MENU; return true;
    case INPUT_KEY_KP_0: *out_code = GLFW_KEY_KP_0; return true;
    case INPUT_KEY_KP_1: *out_code = GLFW_KEY_KP_1; return true;
    case INPUT_KEY_KP_2: *out_code = GLFW_KEY_KP_2; return true;
    case INPUT_KEY_KP_3: *out_code = GLFW_KEY_KP_3; return true;
    case INPUT_KEY_KP_4: *out_code = GLFW_KEY_KP_4; return true;
    case INPUT_KEY_KP_5: *out_code = GLFW_KEY_KP_5; return true;
    case INPUT_KEY_KP_6: *out_code = GLFW_KEY_KP_6; return true;
    case INPUT_KEY_KP_7: *out_code = GLFW_KEY_KP_7; return true;
    case INPUT_KEY_KP_8: *out_code = GLFW_KEY_KP_8; return true;
    case INPUT_KEY_KP_9: *out_code = GLFW_KEY_KP_9; return true;
    case INPUT_KEY_KP_DECIMAL: *out_code = GLFW_KEY_KP_DECIMAL; return true;
    case INPUT_KEY_KP_DIVIDE: *out_code = GLFW_KEY_KP_DIVIDE; return true;
    case INPUT_KEY_KP_MULTIPLY: *out_code = GLFW_KEY_KP_MULTIPLY; return true;
    case INPUT_KEY_KP_SUBTRACT: *out_code = GLFW_KEY_KP_SUBTRACT; return true;
    case INPUT_KEY_KP_ADD: *out_code = GLFW_KEY_KP_ADD; return true;
    case INPUT_KEY_KP_ENTER: *out_code = GLFW_KEY_KP_ENTER; return true;
    case INPUT_KEY_KP_EQUAL: *out_code = GLFW_KEY_KP_EQUAL; return true;
    case INPUT_KEY_MENU: *out_code = GLFW_KEY_MENU; return true;
    case INPUT_KEY_MOUSE_LEFT_BUTTON: *out_mouse = true; *out_code = GLFW_MOUSE_BUTTON_LEFT; return true;
    case INPUT_KEY_MOUSE_RIGHT_BUTTON: *out_mouse = true; *out_code = GLFW_MOUSE_BUTTON_RIGHT; return true;
    case INPUT_KEY_MOUSE_MIDDLE_BUTTON: *out_mouse = true; *out_code = GLFW_MOUSE_BUTTON_MIDDLE; return true;
    case INPUT_KEY_MOUSE_SIDE_BUTTON: *out_mouse = true; *out_code = GLFW_MOUSE_BUTTON_4; return true;
    case INPUT_KEY_MOUSE_EXTRA_BUTTON: *out_mouse = true; *out_code = GLFW_MOUSE_BUTTON_5; return true;
    case INPUT_KEY_MOUSE_FORWARD_BUTTON: *out_mouse = true; *out_code = GLFW_MOUSE_BUTTON_6; return true;
    case INPUT_KEY_MOUSE_BACK_BUTTON: *out_mouse = true; *out_code = GLFW_MOUSE_BUTTON_7; return true;
    case INPUT_KEY_BACK:
    case INPUT_KEY_VOLUME_UP:
    case INPUT_KEY_VOLUME_DOWN:
    case INPUT_KEY_INVALID:
    case INPUT_KEY_COUNT:
        break;
    }

    return false;
}
