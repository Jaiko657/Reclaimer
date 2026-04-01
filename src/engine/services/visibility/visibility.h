#pragma once

#include <stdbool.h>

void  visibility_init(void);
void  visibility_shutdown(void);

// Called by the game-layer room tracker each sim tick.
void  visibility_set_current_room(int room_id);
// Called when the player is inside an area-door rect: both rooms are fully
// visible and no transition starts until the player exits the door area.
void  visibility_set_in_doorway(int room_a, int room_b);

// Registered as PHASE_PRE_RENDER system; advances transition_t.
void  visibility_tick(float dt);

// Global screen fade used for scene transitions.
void  visibility_fade_out(float duration_sec);
void  visibility_fade_in(float duration_sec);
void  visibility_set_global_fade_alpha(float alpha);
float visibility_global_fade_duration(void);
float visibility_global_fade_alpha(void);

// Renderer queries — call these per tile/entity.
// room_id == -1 (no room assigned) always returns true / 1.0f.
bool  visibility_is_room_visible(int room_id);
float visibility_get_room_alpha(int room_id);

// Returns true if room_a and room_b are the two rooms currently transitioning
// (either the active doorway pair or the current/previous fade pair).
bool  visibility_is_transition_pair(int room_a, int room_b);

// Utility for other systems (tick suppression, noise propagation).
int   visibility_current_room(void);

#if DEBUG_BUILD
void  visibility_set_culling_disabled(bool disabled);
bool  visibility_is_culling_disabled(void);
#else
static inline void visibility_set_culling_disabled(bool disabled) { (void)disabled; }
static inline bool visibility_is_culling_disabled(void) { return false; }
#endif
