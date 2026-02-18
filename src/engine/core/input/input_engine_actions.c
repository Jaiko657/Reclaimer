#include "engine/core/input/input_engine_actions.h"

input_action ACT_MOUSE_L;
input_action ACT_MOUSE_R;

#if DEBUG_BUILD
input_action ACT_DEBUG_ASSET_PRINT;
input_action ACT_DEBUG_COLLIDER_ECS;
input_action ACT_DEBUG_COLLIDER_PHYSICS;
input_action ACT_DEBUG_COLLIDER_STATIC;
input_action ACT_DEBUG_AREAS;
input_action ACT_DEBUG_TRIGGERS;
input_action ACT_DEBUG_INSPECT;
input_action ACT_DEBUG_RELOAD_TMX;
input_action ACT_DEBUG_FPS;
input_action ACT_DEBUG_TRACE_START;
input_action ACT_DEBUG_TRACE_STOP;
input_action ACT_DEBUG_SCREENSHOT;
input_action ACT_DEBUG_ROOM_GRAPH;
input_action ACT_DEBUG_NAV_PLAN;
input_action ACT_DEBUG_DOOR_TOOL;
input_action ACT_DEBUG_AI_HEARING_OVERLAY;
input_action ACT_DEBUG_AI_SIGHT_OVERLAY;
#endif

void input_engine_register_actions(void)
{
    ACT_MOUSE_L = input_register_action("ACT_MOUSE_L");
    ACT_MOUSE_R = input_register_action("ACT_MOUSE_R");

#if DEBUG_BUILD
    ACT_DEBUG_ASSET_PRINT = input_register_action("ACT_DEBUG_ASSET_PRINT");
    ACT_DEBUG_COLLIDER_ECS = input_register_action("ACT_DEBUG_COLLIDER_ECS");
    ACT_DEBUG_COLLIDER_PHYSICS = input_register_action("ACT_DEBUG_COLLIDER_PHYSICS");
    ACT_DEBUG_COLLIDER_STATIC = input_register_action("ACT_DEBUG_COLLIDER_STATIC");
    ACT_DEBUG_AREAS = input_register_action("ACT_DEBUG_AREAS");
    ACT_DEBUG_TRIGGERS = input_register_action("ACT_DEBUG_TRIGGERS");
    ACT_DEBUG_INSPECT = input_register_action("ACT_DEBUG_INSPECT");
    ACT_DEBUG_RELOAD_TMX = input_register_action("ACT_DEBUG_RELOAD_TMX");
    ACT_DEBUG_FPS = input_register_action("ACT_DEBUG_FPS");
    ACT_DEBUG_TRACE_START = input_register_action("ACT_DEBUG_TRACE_START");
    ACT_DEBUG_TRACE_STOP = input_register_action("ACT_DEBUG_TRACE_STOP");
    ACT_DEBUG_SCREENSHOT = input_register_action("ACT_DEBUG_SCREENSHOT");
    ACT_DEBUG_ROOM_GRAPH = input_register_action("ACT_DEBUG_ROOM_GRAPH");
    ACT_DEBUG_NAV_PLAN = input_register_action("ACT_DEBUG_NAV_PLAN");
    ACT_DEBUG_DOOR_TOOL = input_register_action("ACT_DEBUG_DOOR_TOOL");
    ACT_DEBUG_AI_HEARING_OVERLAY = input_register_action("ACT_DEBUG_AI_HEARING_OVERLAY");
    ACT_DEBUG_AI_SIGHT_OVERLAY = input_register_action("ACT_DEBUG_AI_SIGHT_OVERLAY");
#endif
}

void input_engine_bind_defaults(void)
{
    input_bind_default(ACT_MOUSE_L, INPUT_KEY_MOUSE_LEFT_BUTTON);
    input_bind_default(ACT_MOUSE_R, INPUT_KEY_MOUSE_RIGHT_BUTTON);

#if DEBUG_BUILD
    input_bind_default(ACT_DEBUG_ASSET_PRINT, INPUT_KEY_F11);
    input_bind_default(ACT_DEBUG_COLLIDER_ECS, INPUT_KEY_F1);
    input_bind_default(ACT_DEBUG_COLLIDER_PHYSICS, INPUT_KEY_F2);
    input_bind_default(ACT_DEBUG_COLLIDER_STATIC, INPUT_KEY_F3);
    input_bind_default(ACT_DEBUG_AREAS, INPUT_KEY_F4);
    input_bind_default(ACT_DEBUG_TRIGGERS, INPUT_KEY_F5);
    input_bind_default(ACT_DEBUG_INSPECT, INPUT_KEY_F6);
    input_bind_default(ACT_DEBUG_ROOM_GRAPH, INPUT_KEY_F7);
    input_bind_default(ACT_DEBUG_NAV_PLAN, INPUT_KEY_ONE);
    input_bind_default(ACT_DEBUG_DOOR_TOOL, INPUT_KEY_TWO);
    input_bind_default(ACT_DEBUG_AI_HEARING_OVERLAY, INPUT_KEY_THREE);
    input_bind_default(ACT_DEBUG_AI_SIGHT_OVERLAY, INPUT_KEY_FOUR);
    input_bind_default(ACT_DEBUG_RELOAD_TMX, INPUT_KEY_F8);
    input_bind_default(ACT_DEBUG_FPS, INPUT_KEY_F12);
    input_bind_default(ACT_DEBUG_TRACE_START, INPUT_KEY_F9);
    input_bind_default(ACT_DEBUG_TRACE_STOP, INPUT_KEY_F10);
    input_bind_default(ACT_DEBUG_SCREENSHOT, INPUT_KEY_PRINT_SCREEN);
#endif
}
