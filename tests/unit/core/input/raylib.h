#pragma once

#include <stdbool.h>

#define KEY_NULL 0
#define KEY_APOSTROPHE 1
#define KEY_COMMA 2
#define KEY_MINUS 3
#define KEY_PERIOD 4
#define KEY_SLASH 5
#define KEY_ZERO 6
#define KEY_ONE 7
#define KEY_TWO 8
#define KEY_THREE 9
#define KEY_FOUR 10
#define KEY_FIVE 11
#define KEY_SIX 12
#define KEY_SEVEN 13
#define KEY_EIGHT 14
#define KEY_NINE 15
#define KEY_SEMICOLON 16
#define KEY_EQUAL 17
#define KEY_A 18
#define KEY_B 19
#define KEY_C 20
#define KEY_D 21
#define KEY_E 22
#define KEY_F 23
#define KEY_G 24
#define KEY_H 25
#define KEY_I 26
#define KEY_J 27
#define KEY_K 28
#define KEY_L 29
#define KEY_M 30
#define KEY_N 31
#define KEY_O 32
#define KEY_P 33
#define KEY_Q 34
#define KEY_R 35
#define KEY_S 36
#define KEY_T 37
#define KEY_U 38
#define KEY_V 39
#define KEY_W 40
#define KEY_X 41
#define KEY_Y 42
#define KEY_Z 43
#define KEY_LEFT_BRACKET 44
#define KEY_BACKSLASH 45
#define KEY_RIGHT_BRACKET 46
#define KEY_GRAVE 47
#define KEY_SPACE 48
#define KEY_ESCAPE 49
#define KEY_ENTER 50
#define KEY_TAB 51
#define KEY_BACKSPACE 52
#define KEY_INSERT 53
#define KEY_DELETE 54
#define KEY_RIGHT 55
#define KEY_LEFT 56
#define KEY_DOWN 57
#define KEY_UP 58
#define KEY_PAGE_UP 59
#define KEY_PAGE_DOWN 60
#define KEY_HOME 61
#define KEY_END 62
#define KEY_CAPS_LOCK 63
#define KEY_SCROLL_LOCK 64
#define KEY_NUM_LOCK 65
#define KEY_PRINT_SCREEN 66
#define KEY_PAUSE 67
#define KEY_F1 68
#define KEY_F2 69
#define KEY_F3 70
#define KEY_F4 71
#define KEY_F5 72
#define KEY_F6 73
#define KEY_F7 74
#define KEY_F8 75
#define KEY_F9 76
#define KEY_F10 77
#define KEY_F11 78
#define KEY_F12 79
#define KEY_LEFT_SHIFT 80
#define KEY_LEFT_CONTROL 81
#define KEY_LEFT_ALT 82
#define KEY_LEFT_SUPER 83
#define KEY_RIGHT_SHIFT 84
#define KEY_RIGHT_CONTROL 85
#define KEY_RIGHT_ALT 86
#define KEY_RIGHT_SUPER 87
#define KEY_KB_MENU 88
#define KEY_KP_0 89
#define KEY_KP_1 90
#define KEY_KP_2 91
#define KEY_KP_3 92
#define KEY_KP_4 93
#define KEY_KP_5 94
#define KEY_KP_6 95
#define KEY_KP_7 96
#define KEY_KP_8 97
#define KEY_KP_9 98
#define KEY_KP_DECIMAL 99
#define KEY_KP_DIVIDE 100
#define KEY_KP_MULTIPLY 101
#define KEY_KP_SUBTRACT 102
#define KEY_KP_ADD 103
#define KEY_KP_ENTER 104
#define KEY_KP_EQUAL 105
#define KEY_BACK 106
#define KEY_MENU 107
#define KEY_VOLUME_UP 108
#define KEY_VOLUME_DOWN 109

#define MOUSE_BUTTON_LEFT 1000
#define MOUSE_BUTTON_RIGHT 1001
#define MOUSE_BUTTON_MIDDLE 1002
#define MOUSE_BUTTON_SIDE 1003
#define MOUSE_BUTTON_EXTRA 1004
#define MOUSE_BUTTON_FORWARD 1005
#define MOUSE_BUTTON_BACK 1006

#define MOUSE_LEFT_BUTTON MOUSE_BUTTON_LEFT
#define MOUSE_RIGHT_BUTTON MOUSE_BUTTON_RIGHT
#define MOUSE_MIDDLE_BUTTON MOUSE_BUTTON_MIDDLE

typedef struct Vector2 { float x; float y; } Vector2;

bool IsKeyDown(int key);
bool IsKeyPressed(int key);
bool IsMouseButtonDown(int button);
bool IsMouseButtonPressed(int button);
Vector2 GetMousePosition(void);
float GetMouseWheelMove(void);

void raylib_stub_reset(void);
void raylib_stub_set_key_down(int key, bool down);
void raylib_stub_set_key_pressed(int key, bool pressed);
void raylib_stub_set_mouse_down(int button, bool down);
void raylib_stub_set_mouse_pressed(int button, bool pressed);
void raylib_stub_set_mouse_pos(float x, float y);
void raylib_stub_set_mouse_wheel(float delta);
