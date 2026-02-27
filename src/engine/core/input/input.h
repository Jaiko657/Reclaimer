#pragma once
#include <stdint.h>
#include <stdbool.h>

/*
  REFERENCES:
  - https://gamedev.stackexchange.com/questions/174202/how-to-handle-player-input-with-fixed-rate-variable-fps-time-step
*/

/*
  Logical actions are registered at runtime by engine and game code.
*/

#define INPUT_MAX_ACTIONS 64
#define INPUT_ACTION_INVALID ((input_action)255)

typedef uint8_t input_action;

typedef enum {
    INPUT_KEY_INVALID = 0,
    INPUT_KEY_APOSTROPHE,
    INPUT_KEY_COMMA,
    INPUT_KEY_MINUS,
    INPUT_KEY_PERIOD,
    INPUT_KEY_SLASH,
    INPUT_KEY_ZERO,
    INPUT_KEY_ONE,
    INPUT_KEY_TWO,
    INPUT_KEY_THREE,
    INPUT_KEY_FOUR,
    INPUT_KEY_FIVE,
    INPUT_KEY_SIX,
    INPUT_KEY_SEVEN,
    INPUT_KEY_EIGHT,
    INPUT_KEY_NINE,
    INPUT_KEY_SEMICOLON,
    INPUT_KEY_EQUAL,
    INPUT_KEY_A,
    INPUT_KEY_B,
    INPUT_KEY_C,
    INPUT_KEY_D,
    INPUT_KEY_E,
    INPUT_KEY_F,
    INPUT_KEY_G,
    INPUT_KEY_H,
    INPUT_KEY_I,
    INPUT_KEY_J,
    INPUT_KEY_K,
    INPUT_KEY_L,
    INPUT_KEY_M,
    INPUT_KEY_N,
    INPUT_KEY_O,
    INPUT_KEY_P,
    INPUT_KEY_Q,
    INPUT_KEY_R,
    INPUT_KEY_S,
    INPUT_KEY_T,
    INPUT_KEY_U,
    INPUT_KEY_V,
    INPUT_KEY_W,
    INPUT_KEY_X,
    INPUT_KEY_Y,
    INPUT_KEY_Z,
    INPUT_KEY_LEFT_BRACKET,
    INPUT_KEY_BACKSLASH,
    INPUT_KEY_RIGHT_BRACKET,
    INPUT_KEY_GRAVE,
    INPUT_KEY_SPACE,
    INPUT_KEY_ESCAPE,
    INPUT_KEY_ENTER,
    INPUT_KEY_TAB,
    INPUT_KEY_BACKSPACE,
    INPUT_KEY_INSERT,
    INPUT_KEY_DELETE,
    INPUT_KEY_RIGHT,
    INPUT_KEY_LEFT,
    INPUT_KEY_DOWN,
    INPUT_KEY_UP,
    INPUT_KEY_PAGE_UP,
    INPUT_KEY_PAGE_DOWN,
    INPUT_KEY_HOME,
    INPUT_KEY_END,
    INPUT_KEY_CAPS_LOCK,
    INPUT_KEY_SCROLL_LOCK,
    INPUT_KEY_NUM_LOCK,
    INPUT_KEY_PRINT_SCREEN,
    INPUT_KEY_PAUSE,
    INPUT_KEY_F1,
    INPUT_KEY_F2,
    INPUT_KEY_F3,
    INPUT_KEY_F4,
    INPUT_KEY_F5,
    INPUT_KEY_F6,
    INPUT_KEY_F7,
    INPUT_KEY_F8,
    INPUT_KEY_F9,
    INPUT_KEY_F10,
    INPUT_KEY_F11,
    INPUT_KEY_F12,
    INPUT_KEY_LEFT_SHIFT,
    INPUT_KEY_LEFT_CONTROL,
    INPUT_KEY_LEFT_ALT,
    INPUT_KEY_LEFT_SUPER,
    INPUT_KEY_RIGHT_SHIFT,
    INPUT_KEY_RIGHT_CONTROL,
    INPUT_KEY_RIGHT_ALT,
    INPUT_KEY_RIGHT_SUPER,
    INPUT_KEY_KB_MENU,
    INPUT_KEY_KP_0,
    INPUT_KEY_KP_1,
    INPUT_KEY_KP_2,
    INPUT_KEY_KP_3,
    INPUT_KEY_KP_4,
    INPUT_KEY_KP_5,
    INPUT_KEY_KP_6,
    INPUT_KEY_KP_7,
    INPUT_KEY_KP_8,
    INPUT_KEY_KP_9,
    INPUT_KEY_KP_DECIMAL,
    INPUT_KEY_KP_DIVIDE,
    INPUT_KEY_KP_MULTIPLY,
    INPUT_KEY_KP_SUBTRACT,
    INPUT_KEY_KP_ADD,
    INPUT_KEY_KP_ENTER,
    INPUT_KEY_KP_EQUAL,
    INPUT_KEY_BACK,
    INPUT_KEY_MENU,
    INPUT_KEY_VOLUME_UP,
    INPUT_KEY_VOLUME_DOWN,
    INPUT_KEY_MOUSE_LEFT_BUTTON,
    INPUT_KEY_MOUSE_RIGHT_BUTTON,
    INPUT_KEY_MOUSE_MIDDLE_BUTTON,
    INPUT_KEY_MOUSE_SIDE_BUTTON,
    INPUT_KEY_MOUSE_EXTRA_BUTTON,
    INPUT_KEY_MOUSE_FORWARD_BUTTON,
    INPUT_KEY_MOUSE_BACK_BUTTON,
    INPUT_KEY_COUNT
} input_key;

/*
  Small 2D vector so the public header does not depend on Raylib.
*/
typedef struct { float x, y; } input_vec2;

/*
  Snapshot of input for systems to read.
  - 'down' is which actions are held during the current frame.
  - 'pressed' captures rising edges (latched for the first fixed tick).
  - 'mouse' is the current mouse position (pixels).
  - 'mouse_wheel' is the scroll delta reported this frame.
*/
typedef struct {
    uint64_t   down;
    uint64_t   pressed;
    input_vec2 mouse;
    float      mouse_wheel;
} input_t;

/*
  Register or look up named logical actions.
*/
input_action input_register_action(const char* name);
input_action input_action_from_name(const char* name);
const char* input_action_name(input_action act);
int input_action_count(void);

/*
  Canonical physical keys shared by all backends and persisted to inputs.ini.
*/
const char* input_key_name(input_key key);
bool input_key_from_name(const char* name, input_key* out_key);

/*
  Initialize input and load bindings from inputs.ini if present.
*/
void input_init(void);

/*
  Add a canonical physical binding to a logical action.
  Action IDs outside the configured count are ignored.
*/
void input_bind(input_action act, input_key keycode);
void input_bind_default(input_action act, input_key keycode);
bool input_unbind(input_action act, input_key keycode);
void input_clear_bindings(input_action act);
int input_binding_count(input_action act);
input_key input_binding_code(input_action act, int index);
bool input_save_bindings_now(void);

/*
  Poll OS input once per render frame and build an internal snapshot.
  Call this before stepping any number of fixed updates.
*/
void input_begin_frame(void);

/*
  Repoll hardware immediately into the same snapshot used by input_for_tick().
  Used when input trace replay ends at EOF mid-frame so the first live tick is not stale.
*/
void input_sync_frame_from_hardware(void);

/*
  Get the per-tick view of input for your fixed update.
  The first tick after input_begin_frame() sees 'pressed' edges and wheel delta;
  subsequent ticks for the same frame see pressed=0 and mouse_wheel=0.
*/
input_t input_for_tick(void);

/*
  Snapshot of the most recent render-frame input.
  Useful for systems that run outside the fixed tick (e.g., debug UI).
*/
const input_t* input_frame_snapshot(void);

/*
  Convenience checks for systems that want simple queries.
*/
static inline bool input_down(const input_t* in, input_action a)
{ return (in->down    & (1ull << a)) != 0; }

static inline bool input_pressed(const input_t* in, input_action a)
{ return (in->pressed & (1ull << a)) != 0; }
