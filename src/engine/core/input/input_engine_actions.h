#pragma once

#include "engine/core/input/input.h"

extern input_action ACT_MOUSE_L;
extern input_action ACT_MOUSE_R;
extern input_action ACT_PLATFORM_TOGGLE_FULLSCREEN;

#if DEBUG_BUILD
extern input_action ACT_DEBUG_ASSET_PRINT;
extern input_action ACT_DEBUG_COLLIDER_ECS;
extern input_action ACT_DEBUG_COLLIDER_PHYSICS;
extern input_action ACT_DEBUG_COLLIDER_STATIC;
extern input_action ACT_DEBUG_AREAS;
extern input_action ACT_DEBUG_TRIGGERS;
extern input_action ACT_DEBUG_INSPECT;
extern input_action ACT_DEBUG_RELOAD_TMX;
extern input_action ACT_DEBUG_FPS;
extern input_action ACT_DEBUG_TRACE_START;
extern input_action ACT_DEBUG_TRACE_STOP;
extern input_action ACT_DEBUG_SCREENSHOT;
extern input_action ACT_DEBUG_ROOM_GRAPH;
extern input_action ACT_DEBUG_NAV_PLAN;
extern input_action ACT_DEBUG_DOOR_TOOL;
extern input_action ACT_DEBUG_AI_HEARING_OVERLAY;
extern input_action ACT_DEBUG_AI_SIGHT_OVERLAY;
#endif

void input_engine_register_actions(void);
void input_engine_bind_defaults(void);
