#include "engine/services/visibility/visibility.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"

#define TRANSITION_DURATION .2f

static int   g_current_room   = -1;  // room player is fully in — always alpha 1.0
static int   g_previous_room  = -1;  // room fading out after leaving doorway
static float g_transition_t   = 1.0f;

static bool  g_culling_disabled = false;

static float g_global_fade_alpha = 1.0f;
static float g_global_fade_target = 1.0f;
static float g_global_fade_duration = 0.0f;

static bool  g_in_doorway     = false;
static int   g_doorway_old    = -1;  // room player came from — stays at 1.0
static int   g_doorway_new    = -1;  // room being entered    — fades in
static float g_doorway_t      = 1.0f;

void visibility_init(void)
{
    g_current_room = -1;
    g_previous_room = -1;
    g_transition_t = 1.0f;
    g_in_doorway = false;
    g_doorway_old = -1;
    g_doorway_new = -1;
    g_doorway_t = 1.0f;
    g_global_fade_alpha = 1.0f;
    g_global_fade_target = 1.0f;
    g_global_fade_duration = 0.0f;
}

void visibility_shutdown(void)
{
    g_current_room = -1;
    g_previous_room = -1;
    g_transition_t = 1.0f;
    g_in_doorway = false;
    g_doorway_old = -1;
    g_doorway_new = -1;
    g_doorway_t = 1.0f;
    g_global_fade_alpha = 1.0f;
    g_global_fade_target = 1.0f;
    g_global_fade_duration = 0.0f;
}

void visibility_set_in_doorway(int room_a, int room_b)
{
    if (g_in_doorway) return;

    // Determine which side the player came from based on their current room.
    int old_room = (g_current_room == room_b) ? room_b : room_a;
    int new_room = (g_current_room == room_b) ? room_a : room_b;

    g_in_doorway  = true;
    g_doorway_old = old_room;
    g_doorway_new = new_room;
    g_doorway_t   = 0.0f;
}

void visibility_set_current_room(int room_id)
{
    if (g_in_doorway) {
        g_in_doorway = false;
        int old_room  = g_doorway_old;
        int new_room  = g_doorway_new;
        float fade_t  = g_doorway_t;
        g_doorway_old = -1;
        g_doorway_new = -1;
        if (room_id == g_current_room) {
            // Returned to the room they came from — fade out the partially-visible new room.
            g_previous_room = new_room;
            g_transition_t  = 1.0f - fade_t; // start fade-out from where fade-in stopped
            return;
        }
        // Exiting into new room — new room is already visible, fade out the old one.
        g_previous_room = old_room;
        g_current_room  = room_id;
        g_transition_t  = 0.0f;
        return;
    }
    if (room_id == g_current_room) return;
    g_previous_room = g_current_room;
    g_current_room  = room_id;
    g_transition_t  = 0.0f;
}

void visibility_tick(float dt)
{
    if (g_global_fade_alpha != g_global_fade_target) {
        if (g_global_fade_duration <= 0.0f) {
            g_global_fade_alpha = g_global_fade_target;
        } else {
            float step = dt / g_global_fade_duration;
            if (g_global_fade_alpha < g_global_fade_target) {
                g_global_fade_alpha += step;
                if (g_global_fade_alpha > g_global_fade_target) {
                    g_global_fade_alpha = g_global_fade_target;
                }
            } else {
                g_global_fade_alpha -= step;
                if (g_global_fade_alpha < g_global_fade_target) {
                    g_global_fade_alpha = g_global_fade_target;
                }
            }
        }
    }

    if (g_in_doorway && g_doorway_t < 1.0f) {
        g_doorway_t += dt / TRANSITION_DURATION;
        if (g_doorway_t > 1.0f) g_doorway_t = 1.0f;
    }
    if (g_transition_t < 1.0f) {
        g_transition_t += dt / TRANSITION_DURATION;
        if (g_transition_t > 1.0f) g_transition_t = 1.0f;
    }
}

void visibility_fade_out(float duration_sec)
{
    if (duration_sec < 0.0f) duration_sec = 0.0f;
    g_global_fade_duration = duration_sec;
    g_global_fade_target = 0.0f;
    if (duration_sec <= 0.0f) g_global_fade_alpha = g_global_fade_target;
}

void visibility_fade_in(float duration_sec)
{
    if (duration_sec < 0.0f) duration_sec = 0.0f;
    g_global_fade_duration = duration_sec;
    g_global_fade_target = 1.0f;
    if (duration_sec <= 0.0f) g_global_fade_alpha = g_global_fade_target;
}

void visibility_set_global_fade_alpha(float alpha)
{
    if (alpha < 0.0f) alpha = 0.0f;
    if (alpha > 1.0f) alpha = 1.0f;
    g_global_fade_alpha = alpha;
    g_global_fade_target = alpha;
    g_global_fade_duration = 0.0f;
}

float visibility_global_fade_duration(void)
{
    return g_global_fade_duration;
}

float visibility_global_fade_alpha(void)
{
    return g_global_fade_alpha;
}

bool visibility_is_room_visible(int room_id)
{
    return visibility_get_room_alpha(room_id) > 0.0f;
}

float visibility_get_room_alpha(int room_id)
{
    float alpha = 0.0f;
    if (room_id < 0) return 0.0f;
    if (g_culling_disabled) alpha = 1.0f;
    // Startup safety: map visible to start with
    else if (!g_in_doorway && g_current_room < 0 && g_previous_room < 0) {
        alpha = 1.0f;
    } else if (g_in_doorway) {
        if (room_id == g_doorway_old) alpha = 1.0f;
        else if (room_id == g_doorway_new) alpha = g_doorway_t;
    } else {
        if (room_id == g_current_room) alpha = 1.0f;
        else if (room_id == g_previous_room && g_transition_t < 1.0f) {
            alpha = 1.0f - g_transition_t;
        }
    }

    return alpha * g_global_fade_alpha;
}

bool visibility_is_transition_pair(int room_a, int room_b)
{
    if (g_in_doorway)
        return (room_a == g_doorway_old && room_b == g_doorway_new)
            || (room_a == g_doorway_new && room_b == g_doorway_old);
    if (g_transition_t < 1.0f)
        return (room_a == g_current_room  && room_b == g_previous_room)
            || (room_a == g_previous_room && room_b == g_current_room);
    return false;
}

int visibility_current_room(void)
{
    return g_current_room;
}

#if DEBUG_BUILD
void visibility_set_culling_disabled(bool disabled)
{
    g_culling_disabled = disabled;
}

bool visibility_is_culling_disabled(void)
{
    return g_culling_disabled;
}

#endif

SYSTEMS_ADAPT_DT(sys_visibility_tick_adapt, visibility_tick)
