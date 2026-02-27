#include "engine/core/input/input.h"
#include "engine/core/input/input_backend.h"
#include "engine/core/input/input_trace.h"
#include "engine/core/logger/logger.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#ifndef INPUTS_INI_FILENAME
#define INPUTS_INI_FILENAME "inputs.ini"
#endif

#define MAX_KEYS_PER_ACT 6

typedef struct {
    input_key key;
    const char* name;
} input_key_name_t;

typedef struct {
    input_key keys[MAX_KEYS_PER_ACT];
    int key_count;
} action_binding_t;

static const input_key_name_t k_input_key_names[] = {
    { INPUT_KEY_APOSTROPHE, "KEY_APOSTROPHE" },
    { INPUT_KEY_COMMA, "KEY_COMMA" },
    { INPUT_KEY_MINUS, "KEY_MINUS" },
    { INPUT_KEY_PERIOD, "KEY_PERIOD" },
    { INPUT_KEY_SLASH, "KEY_SLASH" },
    { INPUT_KEY_ZERO, "KEY_ZERO" },
    { INPUT_KEY_ONE, "KEY_ONE" },
    { INPUT_KEY_TWO, "KEY_TWO" },
    { INPUT_KEY_THREE, "KEY_THREE" },
    { INPUT_KEY_FOUR, "KEY_FOUR" },
    { INPUT_KEY_FIVE, "KEY_FIVE" },
    { INPUT_KEY_SIX, "KEY_SIX" },
    { INPUT_KEY_SEVEN, "KEY_SEVEN" },
    { INPUT_KEY_EIGHT, "KEY_EIGHT" },
    { INPUT_KEY_NINE, "KEY_NINE" },
    { INPUT_KEY_SEMICOLON, "KEY_SEMICOLON" },
    { INPUT_KEY_EQUAL, "KEY_EQUAL" },
    { INPUT_KEY_A, "KEY_A" },
    { INPUT_KEY_B, "KEY_B" },
    { INPUT_KEY_C, "KEY_C" },
    { INPUT_KEY_D, "KEY_D" },
    { INPUT_KEY_E, "KEY_E" },
    { INPUT_KEY_F, "KEY_F" },
    { INPUT_KEY_G, "KEY_G" },
    { INPUT_KEY_H, "KEY_H" },
    { INPUT_KEY_I, "KEY_I" },
    { INPUT_KEY_J, "KEY_J" },
    { INPUT_KEY_K, "KEY_K" },
    { INPUT_KEY_L, "KEY_L" },
    { INPUT_KEY_M, "KEY_M" },
    { INPUT_KEY_N, "KEY_N" },
    { INPUT_KEY_O, "KEY_O" },
    { INPUT_KEY_P, "KEY_P" },
    { INPUT_KEY_Q, "KEY_Q" },
    { INPUT_KEY_R, "KEY_R" },
    { INPUT_KEY_S, "KEY_S" },
    { INPUT_KEY_T, "KEY_T" },
    { INPUT_KEY_U, "KEY_U" },
    { INPUT_KEY_V, "KEY_V" },
    { INPUT_KEY_W, "KEY_W" },
    { INPUT_KEY_X, "KEY_X" },
    { INPUT_KEY_Y, "KEY_Y" },
    { INPUT_KEY_Z, "KEY_Z" },
    { INPUT_KEY_LEFT_BRACKET, "KEY_LEFT_BRACKET" },
    { INPUT_KEY_BACKSLASH, "KEY_BACKSLASH" },
    { INPUT_KEY_RIGHT_BRACKET, "KEY_RIGHT_BRACKET" },
    { INPUT_KEY_GRAVE, "KEY_GRAVE" },
    { INPUT_KEY_SPACE, "KEY_SPACE" },
    { INPUT_KEY_ESCAPE, "KEY_ESCAPE" },
    { INPUT_KEY_ENTER, "KEY_ENTER" },
    { INPUT_KEY_TAB, "KEY_TAB" },
    { INPUT_KEY_BACKSPACE, "KEY_BACKSPACE" },
    { INPUT_KEY_INSERT, "KEY_INSERT" },
    { INPUT_KEY_DELETE, "KEY_DELETE" },
    { INPUT_KEY_RIGHT, "KEY_RIGHT" },
    { INPUT_KEY_LEFT, "KEY_LEFT" },
    { INPUT_KEY_DOWN, "KEY_DOWN" },
    { INPUT_KEY_UP, "KEY_UP" },
    { INPUT_KEY_PAGE_UP, "KEY_PAGE_UP" },
    { INPUT_KEY_PAGE_DOWN, "KEY_PAGE_DOWN" },
    { INPUT_KEY_HOME, "KEY_HOME" },
    { INPUT_KEY_END, "KEY_END" },
    { INPUT_KEY_CAPS_LOCK, "KEY_CAPS_LOCK" },
    { INPUT_KEY_SCROLL_LOCK, "KEY_SCROLL_LOCK" },
    { INPUT_KEY_NUM_LOCK, "KEY_NUM_LOCK" },
    { INPUT_KEY_PRINT_SCREEN, "KEY_PRINT_SCREEN" },
    { INPUT_KEY_PAUSE, "KEY_PAUSE" },
    { INPUT_KEY_F1, "KEY_F1" },
    { INPUT_KEY_F2, "KEY_F2" },
    { INPUT_KEY_F3, "KEY_F3" },
    { INPUT_KEY_F4, "KEY_F4" },
    { INPUT_KEY_F5, "KEY_F5" },
    { INPUT_KEY_F6, "KEY_F6" },
    { INPUT_KEY_F7, "KEY_F7" },
    { INPUT_KEY_F8, "KEY_F8" },
    { INPUT_KEY_F9, "KEY_F9" },
    { INPUT_KEY_F10, "KEY_F10" },
    { INPUT_KEY_F11, "KEY_F11" },
    { INPUT_KEY_F12, "KEY_F12" },
    { INPUT_KEY_LEFT_SHIFT, "KEY_LEFT_SHIFT" },
    { INPUT_KEY_LEFT_CONTROL, "KEY_LEFT_CONTROL" },
    { INPUT_KEY_LEFT_ALT, "KEY_LEFT_ALT" },
    { INPUT_KEY_LEFT_SUPER, "KEY_LEFT_SUPER" },
    { INPUT_KEY_RIGHT_SHIFT, "KEY_RIGHT_SHIFT" },
    { INPUT_KEY_RIGHT_CONTROL, "KEY_RIGHT_CONTROL" },
    { INPUT_KEY_RIGHT_ALT, "KEY_RIGHT_ALT" },
    { INPUT_KEY_RIGHT_SUPER, "KEY_RIGHT_SUPER" },
    { INPUT_KEY_KB_MENU, "KEY_KB_MENU" },
    { INPUT_KEY_KP_0, "KEY_KP_0" },
    { INPUT_KEY_KP_1, "KEY_KP_1" },
    { INPUT_KEY_KP_2, "KEY_KP_2" },
    { INPUT_KEY_KP_3, "KEY_KP_3" },
    { INPUT_KEY_KP_4, "KEY_KP_4" },
    { INPUT_KEY_KP_5, "KEY_KP_5" },
    { INPUT_KEY_KP_6, "KEY_KP_6" },
    { INPUT_KEY_KP_7, "KEY_KP_7" },
    { INPUT_KEY_KP_8, "KEY_KP_8" },
    { INPUT_KEY_KP_9, "KEY_KP_9" },
    { INPUT_KEY_KP_DECIMAL, "KEY_KP_DECIMAL" },
    { INPUT_KEY_KP_DIVIDE, "KEY_KP_DIVIDE" },
    { INPUT_KEY_KP_MULTIPLY, "KEY_KP_MULTIPLY" },
    { INPUT_KEY_KP_SUBTRACT, "KEY_KP_SUBTRACT" },
    { INPUT_KEY_KP_ADD, "KEY_KP_ADD" },
    { INPUT_KEY_KP_ENTER, "KEY_KP_ENTER" },
    { INPUT_KEY_KP_EQUAL, "KEY_KP_EQUAL" },
    { INPUT_KEY_BACK, "KEY_BACK" },
    { INPUT_KEY_MENU, "KEY_MENU" },
    { INPUT_KEY_VOLUME_UP, "KEY_VOLUME_UP" },
    { INPUT_KEY_VOLUME_DOWN, "KEY_VOLUME_DOWN" },
    { INPUT_KEY_MOUSE_LEFT_BUTTON, "MOUSE_LEFT_BUTTON" },
    { INPUT_KEY_MOUSE_RIGHT_BUTTON, "MOUSE_RIGHT_BUTTON" },
    { INPUT_KEY_MOUSE_MIDDLE_BUTTON, "MOUSE_MIDDLE_BUTTON" },
    { INPUT_KEY_MOUSE_SIDE_BUTTON, "MOUSE_BUTTON_SIDE" },
    { INPUT_KEY_MOUSE_EXTRA_BUTTON, "MOUSE_BUTTON_EXTRA" },
    { INPUT_KEY_MOUSE_FORWARD_BUTTON, "MOUSE_BUTTON_FORWARD" },
    { INPUT_KEY_MOUSE_BACK_BUTTON, "MOUSE_BUTTON_BACK" },
};

static const input_key_name_t k_input_key_aliases[] = {
    { INPUT_KEY_ZERO, "KEY_0" },
    { INPUT_KEY_ONE, "KEY_1" },
    { INPUT_KEY_TWO, "KEY_2" },
    { INPUT_KEY_THREE, "KEY_3" },
    { INPUT_KEY_FOUR, "KEY_4" },
    { INPUT_KEY_FIVE, "KEY_5" },
    { INPUT_KEY_SIX, "KEY_6" },
    { INPUT_KEY_SEVEN, "KEY_7" },
    { INPUT_KEY_EIGHT, "KEY_8" },
    { INPUT_KEY_NINE, "KEY_9" },
    { INPUT_KEY_MOUSE_LEFT_BUTTON, "MOUSE_BUTTON_LEFT" },
    { INPUT_KEY_MOUSE_RIGHT_BUTTON, "MOUSE_BUTTON_RIGHT" },
    { INPUT_KEY_MOUSE_MIDDLE_BUTTON, "MOUSE_BUTTON_MIDDLE" },
    { INPUT_KEY_MOUSE_SIDE_BUTTON, "MOUSE_BUTTON_4" },
    { INPUT_KEY_MOUSE_EXTRA_BUTTON, "MOUSE_BUTTON_5" },
    { INPUT_KEY_MOUSE_FORWARD_BUTTON, "MOUSE_BUTTON_6" },
    { INPUT_KEY_MOUSE_BACK_BUTTON, "MOUSE_BUTTON_7" },
    { INPUT_KEY_LEFT, "GLFW_KEY_LEFT" },
    { INPUT_KEY_RIGHT, "GLFW_KEY_RIGHT" },
    { INPUT_KEY_UP, "GLFW_KEY_UP" },
    { INPUT_KEY_DOWN, "GLFW_KEY_DOWN" },
    { INPUT_KEY_A, "GLFW_KEY_A" },
    { INPUT_KEY_B, "GLFW_KEY_B" },
    { INPUT_KEY_C, "GLFW_KEY_C" },
    { INPUT_KEY_D, "GLFW_KEY_D" },
    { INPUT_KEY_E, "GLFW_KEY_E" },
    { INPUT_KEY_F, "GLFW_KEY_F" },
    { INPUT_KEY_G, "GLFW_KEY_G" },
    { INPUT_KEY_H, "GLFW_KEY_H" },
    { INPUT_KEY_I, "GLFW_KEY_I" },
    { INPUT_KEY_J, "GLFW_KEY_J" },
    { INPUT_KEY_K, "GLFW_KEY_K" },
    { INPUT_KEY_L, "GLFW_KEY_L" },
    { INPUT_KEY_M, "GLFW_KEY_M" },
    { INPUT_KEY_N, "GLFW_KEY_N" },
    { INPUT_KEY_O, "GLFW_KEY_O" },
    { INPUT_KEY_P, "GLFW_KEY_P" },
    { INPUT_KEY_Q, "GLFW_KEY_Q" },
    { INPUT_KEY_R, "GLFW_KEY_R" },
    { INPUT_KEY_S, "GLFW_KEY_S" },
    { INPUT_KEY_T, "GLFW_KEY_T" },
    { INPUT_KEY_U, "GLFW_KEY_U" },
    { INPUT_KEY_V, "GLFW_KEY_V" },
    { INPUT_KEY_W, "GLFW_KEY_W" },
    { INPUT_KEY_X, "GLFW_KEY_X" },
    { INPUT_KEY_Y, "GLFW_KEY_Y" },
    { INPUT_KEY_Z, "GLFW_KEY_Z" },
    { INPUT_KEY_SPACE, "GLFW_KEY_SPACE" },
    { INPUT_KEY_ONE, "GLFW_KEY_1" },
    { INPUT_KEY_TWO, "GLFW_KEY_2" },
    { INPUT_KEY_THREE, "GLFW_KEY_3" },
    { INPUT_KEY_FOUR, "GLFW_KEY_4" },
    { INPUT_KEY_FIVE, "GLFW_KEY_5" },
    { INPUT_KEY_SIX, "GLFW_KEY_6" },
    { INPUT_KEY_SEVEN, "GLFW_KEY_7" },
    { INPUT_KEY_EIGHT, "GLFW_KEY_8" },
    { INPUT_KEY_NINE, "GLFW_KEY_9" },
    { INPUT_KEY_ZERO, "GLFW_KEY_0" },
    { INPUT_KEY_GRAVE, "GLFW_KEY_GRAVE_ACCENT" },
    { INPUT_KEY_PRINT_SCREEN, "GLFW_KEY_PRINT_SCREEN" },
    { INPUT_KEY_F9, "GLFW_KEY_F9" },
    { INPUT_KEY_F10, "GLFW_KEY_F10" },
    { INPUT_KEY_MOUSE_LEFT_BUTTON, "GLFW_MOUSE_BUTTON_LEFT" },
    { INPUT_KEY_MOUSE_RIGHT_BUTTON, "GLFW_MOUSE_BUTTON_RIGHT" },
    { INPUT_KEY_MOUSE_MIDDLE_BUTTON, "GLFW_MOUSE_BUTTON_MIDDLE" },
    { INPUT_KEY_MOUSE_SIDE_BUTTON, "GLFW_MOUSE_BUTTON_4" },
    { INPUT_KEY_MOUSE_EXTRA_BUTTON, "GLFW_MOUSE_BUTTON_5" },
    { INPUT_KEY_MOUSE_FORWARD_BUTTON, "GLFW_MOUSE_BUTTON_6" },
    { INPUT_KEY_MOUSE_BACK_BUTTON, "GLFW_MOUSE_BUTTON_7" },
};

static action_binding_t g_bindings[INPUT_MAX_ACTIONS];
static action_binding_t g_default_bindings[INPUT_MAX_ACTIONS];
static const char* g_action_names[INPUT_MAX_ACTIONS];
static int g_action_count = 0;
static uint64_t s_prev_down_bits = 0;
static input_t s_frame_input;
static bool s_edges_available = false;
static uint64_t s_latched_pressed = 0;
static float s_latched_wheel = 0.0f;

#define ACTION_BIT(a) (1ull << (a))

static bool input_action_valid(input_action act)
{
    return act != INPUT_ACTION_INVALID && (int)act < g_action_count;
}

static char* input_dup_string(const char* s)
{
    size_t len = strlen(s) + 1;
    char* copy = malloc(len);
    if (!copy) {
        abort();
    }
    memcpy(copy, s, len);
    return copy;
}

static void reset_frame_state(void)
{
    s_prev_down_bits = 0;
    s_edges_available = false;
    s_latched_pressed = 0;
    s_latched_wheel = 0.0f;
    s_frame_input = (input_t){0};
}

static bool binding_add(action_binding_t bindings[INPUT_MAX_ACTIONS], input_action act, input_key key)
{
    action_binding_t* binding = NULL;

    if (!input_action_valid(act) || key <= INPUT_KEY_INVALID || key >= INPUT_KEY_COUNT) {
        return false;
    }

    binding = &bindings[act];
    for (int i = 0; i < binding->key_count; ++i) {
        if (binding->keys[i] == key) {
            return true;
        }
    }

    if (binding->key_count >= MAX_KEYS_PER_ACT) {
        return false;
    }

    binding->keys[binding->key_count++] = key;
    return true;
}

static const char* input_ini_path(void)
{
    return INPUTS_INI_FILENAME;
}

static char* trim_ws(char* s)
{
    while (*s && isspace((unsigned char)*s)) ++s;
    if (*s == '\0') return s;
    char* end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1])) --end;
    *end = '\0';
    return s;
}

static bool input_key_name_from_table(const input_key_name_t* table, size_t count, const char* name, input_key* out_key)
{
    if (!name || !out_key) return false;
    for (size_t i = 0; i < count; ++i) {
        if (strcasecmp(table[i].name, name) == 0) {
            *out_key = table[i].key;
            return true;
        }
    }
    return false;
}

#if !DEBUG_BUILD
static bool is_debug_action_name(const char* name)
{
    if (!name) return false;
    return strncmp(name, "ACT_DEBUG_", 10) == 0;
}
#endif

const char* input_key_name(input_key key)
{
    for (size_t i = 0; i < sizeof(k_input_key_names) / sizeof(k_input_key_names[0]); ++i) {
        if (k_input_key_names[i].key == key) {
            return k_input_key_names[i].name;
        }
    }
    return NULL;
}

bool input_key_from_name(const char* name, input_key* out_key)
{
    if (input_key_name_from_table(k_input_key_names,
                                  sizeof(k_input_key_names) / sizeof(k_input_key_names[0]),
                                  name,
                                  out_key))
    {
        return true;
    }

    return input_key_name_from_table(k_input_key_aliases,
                                     sizeof(k_input_key_aliases) / sizeof(k_input_key_aliases[0]),
                                     name,
                                     out_key);
}

input_action input_register_action(const char* name)
{
    if (!name || name[0] == '\0') {
        abort();
    }

    input_action existing = input_action_from_name(name);
    if (existing != INPUT_ACTION_INVALID) {
        return existing;
    }

    if (g_action_count >= INPUT_MAX_ACTIONS) {
        abort();
    }

    input_action act = (input_action)g_action_count++;
    g_action_names[act] = input_dup_string(name);
    return act;
}

input_action input_action_from_name(const char* name)
{
    if (!name) return INPUT_ACTION_INVALID;
    for (int i = 0; i < g_action_count; ++i) {
        const char* registered = g_action_names[i];
        if (registered && strcmp(registered, name) == 0) {
            return (input_action)i;
        }
    }
    return INPUT_ACTION_INVALID;
}

const char* input_action_name(input_action act)
{
    if (!input_action_valid(act)) return NULL;
    return g_action_names[act];
}

int input_action_count(void)
{
    return g_action_count;
}

static void input_init_defaults(void)
{
    reset_frame_state();
    memset(g_bindings, 0, sizeof(g_bindings));

    for (int a = 0; a < g_action_count; ++a) {
        for (int i = 0; i < g_default_bindings[a].key_count; ++i) {
            binding_add(g_bindings, (input_action)a, g_default_bindings[a].keys[i]);
        }
    }
}

static bool input_save_bindings(void)
{
    FILE* f = fopen(input_ini_path(), "w");
    if (!f) return false;

    fprintf(f, "# inputs.ini\n");
    fprintf(f, "# ACT_NAME=KEY_NAME[,KEY_NAME...]\n");
    for (int a = 0; a < g_action_count; ++a) {
        const char* action_name = input_action_name((input_action)a);
        if (!action_name) continue;

        fprintf(f, "%s=", action_name);
        for (int i = 0; i < g_bindings[a].key_count; ++i) {
            const char* key_name = input_key_name(g_bindings[a].keys[i]);
            if (!key_name) continue;
            if (i > 0) fputc(',', f);
            fputs(key_name, f);
        }
        fputc('\n', f);
    }

    fclose(f);
    return true;
}

bool input_save_bindings_now(void)
{
    return input_save_bindings();
}

static bool input_load_bindings(void)
{
    FILE* f = fopen(input_ini_path(), "r");
    if (!f) return false;

    // Start from defaults so newly added actions are still available
    // when loading older inputs.ini files that don't mention them.
    input_init_defaults();

    int line_no = 0;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        ++line_no;
        char* p = trim_ws(line);
        if (*p == '\0' || *p == '#') continue;

        char* eq = strchr(p, '=');
        if (!eq) {
            LOGC(LOGCAT(INPUT), LOG_LVL_FATAL, "inputs.ini:%d missing '='", line_no);
            abort();
        }

        *eq = '\0';
        char* action_name = trim_ws(p);
        input_action act = input_action_from_name(action_name);
        if (act == INPUT_ACTION_INVALID) {
#if !DEBUG_BUILD
            if (is_debug_action_name(action_name)) {
                continue;
            }
#endif
            LOGC(LOGCAT(INPUT), LOG_LVL_FATAL, "inputs.ini:%d unknown action '%s'", line_no, action_name);
            abort();
        }

        // File entries override defaults. Empty value keeps action unbound.
        input_clear_bindings(act);
        char* tok = trim_ws(eq + 1);
        while (tok && *tok) {
            char* comma = strchr(tok, ',');
            input_key key = INPUT_KEY_INVALID;
            if (comma) *comma = '\0';

            if (!input_key_from_name(trim_ws(tok), &key)) {
                LOGC(LOGCAT(INPUT), LOG_LVL_FATAL,
                     "inputs.ini:%d unknown key '%s' for %s",
                     line_no,
                     trim_ws(tok),
                     action_name);
                abort();
            }

            binding_add(g_bindings, act, key);
            if (!comma) break;
            tok = comma + 1;
        }
    }

    if (ferror(f)) {
        LOGC(LOGCAT(INPUT), LOG_LVL_FATAL, "inputs.ini: read error");
        abort();
    }

    fclose(f);
    return true;
}

static bool input_has_any_binding(void)
{
    for (int a = 0; a < g_action_count; ++a) {
        if (g_bindings[a].key_count > 0) return true;
    }
    return false;
}

void input_init(void)
{
    reset_frame_state();
    if (!input_load_bindings() || !input_has_any_binding()) {
        input_init_defaults();
        input_save_bindings();
    }
}

void input_bind(input_action act, input_key keycode)
{
    binding_add(g_bindings, act, keycode);
}

void input_bind_default(input_action act, input_key keycode)
{
    binding_add(g_default_bindings, act, keycode);
}

bool input_unbind(input_action act, input_key keycode)
{
    if (!input_action_valid(act)) return false;

    action_binding_t* binding = &g_bindings[act];
    for (int i = 0; i < binding->key_count; ++i) {
        if (binding->keys[i] != keycode) continue;
        for (int j = i + 1; j < binding->key_count; ++j) {
            binding->keys[j - 1] = binding->keys[j];
        }
        binding->key_count--;
        return true;
    }

    return false;
}

void input_clear_bindings(input_action act)
{
    if (!input_action_valid(act)) return;
    g_bindings[act].key_count = 0;
}

int input_binding_count(input_action act)
{
    if (!input_action_valid(act)) return 0;
    return g_bindings[act].key_count;
}

input_key input_binding_code(input_action act, int index)
{
    if (!input_action_valid(act)) return INPUT_KEY_INVALID;
    if (index < 0 || index >= g_bindings[act].key_count) return INPUT_KEY_INVALID;
    return g_bindings[act].keys[index];
}

static void input_capture_hardware_snapshot(void)
{
    input_t in = {0};

    uint64_t down_bits = 0;
    for (int a = 0; a < g_action_count; ++a) {
        for (int i = 0; i < g_bindings[a].key_count; ++i) {
            if (input_backend_is_down(g_bindings[a].keys[i])) {
                down_bits |= ACTION_BIT(a);
                break;
            }
        }
    }

    uint64_t pressed_now = down_bits & ~s_prev_down_bits;
    for (int a = 0; a < g_action_count; ++a) {
        bool any_pressed = false;
        for (int i = 0; i < g_bindings[a].key_count; ++i) {
            if (input_backend_is_pressed(g_bindings[a].keys[i])) {
                any_pressed = true;
                break;
            }
        }
        if (any_pressed) pressed_now |= ACTION_BIT(a);
    }

    s_latched_pressed |= pressed_now;
    s_latched_wheel += input_backend_mouse_wheel();
    s_prev_down_bits = down_bits;

    input_vec2 mouse = input_backend_mouse_pos();
    in.down = down_bits;
    in.pressed = s_latched_pressed;
    in.mouse = mouse;
    in.mouse_wheel = s_latched_wheel;

    s_frame_input = in;
    s_edges_available = true;
}

void input_sync_frame_from_hardware(void)
{
    input_capture_hardware_snapshot();
}

void input_begin_frame(void)
{
    if (input_trace_is_replay_active()) {
        return;
    }

    input_capture_hardware_snapshot();
}

input_t input_for_tick(void)
{
    input_t replay_in = {0};
    if (input_trace_fill_input_for_tick(&replay_in)) {
        return replay_in;
    }

    input_t out = s_frame_input;
    if (!s_edges_available) {
        out.pressed = 0;
        out.mouse_wheel = 0.0f;
    }

    s_edges_available = false;
    s_latched_pressed = 0;
    s_latched_wheel = 0.0f;
    return out;
}

const input_t* input_frame_snapshot(void)
{
    return &s_frame_input;
}
