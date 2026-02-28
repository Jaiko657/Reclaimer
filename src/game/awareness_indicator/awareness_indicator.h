#pragma once

#include <stdbool.h>

#include "engine/ecs/ecs.h"

void awareness_indicator_init(void);
void awareness_indicator_shutdown(void);
void awareness_indicator_register_ui_layer(void);

/* Inbox dispatch (ecs_perception_process): push when an applied event should cue the player. */
void awareness_indicator_push_sound_heard(ecs_entity_t hearer);
void awareness_indicator_push_mech_report(ecs_entity_t mech);

#if DEBUG_BUILD
void awareness_indicator_debug_show_rail_set(bool on);
bool awareness_indicator_debug_show_rail_get(void);
#else
static inline void awareness_indicator_debug_show_rail_set(bool on) { (void)on; }
static inline bool awareness_indicator_debug_show_rail_get(void) { return false; }
#endif
