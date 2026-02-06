#include "game/game_actions.h"

#include <math.h>

input_action ACT_LEFT;
input_action ACT_RIGHT;
input_action ACT_UP;
input_action ACT_DOWN;
input_action ACT_INTERACT;
input_action ACT_LIFT;

static void input_actions_register(void)
{
    ACT_LEFT = input_register_action("ACT_LEFT");
    ACT_RIGHT = input_register_action("ACT_RIGHT");
    ACT_UP = input_register_action("ACT_UP");
    ACT_DOWN = input_register_action("ACT_DOWN");
    ACT_INTERACT = input_register_action("ACT_INTERACT");
    ACT_LIFT = input_register_action("ACT_LIFT");
}

static void input_actions_bind_defaults(void)
{
    input_bind_default(ACT_LEFT, INPUT_KEY_LEFT);
    input_bind_default(ACT_LEFT, INPUT_KEY_A);
    input_bind_default(ACT_RIGHT, INPUT_KEY_RIGHT);
    input_bind_default(ACT_RIGHT, INPUT_KEY_D);
    input_bind_default(ACT_UP, INPUT_KEY_UP);
    input_bind_default(ACT_UP, INPUT_KEY_W);
    input_bind_default(ACT_DOWN, INPUT_KEY_DOWN);
    input_bind_default(ACT_DOWN, INPUT_KEY_S);
    input_bind_default(ACT_INTERACT, INPUT_KEY_E);
    input_bind_default(ACT_LIFT, INPUT_KEY_C);
}

void input_actions_game_register(void)
{
    input_actions_register();
    input_actions_bind_defaults();
}

void game_input_move_axis(const input_t* in, float* out_x, float* out_y)
{
    float x = 0.0f;
    float y = 0.0f;

    if (in) {
        x = (input_down(in, ACT_RIGHT) ? 1.0f : 0.0f)
          - (input_down(in, ACT_LEFT) ? 1.0f : 0.0f);
        y = (input_down(in, ACT_DOWN) ? 1.0f : 0.0f)
          - (input_down(in, ACT_UP) ? 1.0f : 0.0f);
    }

    {
        float mag = sqrtf(x * x + y * y);
        if (mag > 0.0f) {
            x /= mag;
            y /= mag;
        }
    }

    if (out_x) *out_x = x;
    if (out_y) *out_y = y;
}
