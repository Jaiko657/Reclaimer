#include "game/game_manager.h"

#include "game/services/level/game_level_manager.h"
#include "engine/app/engine_scenes/engine_scenes.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/core/logger/logger.h"
#include "engine/core/time/time.h"
#include "engine/services/camera/camera.h"
#include "engine/services/visibility/visibility.h"
#include "game/ecs/ecs_game.h"
#include "game/ecs/helpers/ecs_player_helpers.h"
#include "game/game_actions.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#define GAME_OVER_INTRO_SEC      1.35f
#define GAME_OVER_RETRY_DELAY_SEC 5.0f
#define GAME_OVER_RETRY_FADE_SEC  0.4f
#define GAME_OVER_TARGET_ZOOM_MUL 1.45f
#define GAME_MANAGER_STARTUP_TMX "assets/maps/start.tmx"

typedef struct {
    game_manager_state_t state;
    game_over_reason_t reason;
    float t_sec;
    float start_zoom;
    float target_zoom;
    gfx_vec2 focus;
    bool has_focus;
    game_over_view_t view;
} game_manager_t;

typedef struct {
    const char* const* messages;
    size_t message_count;
} game_over_message_group_t;

static game_manager_t g_game_manager;
static uint32_t s_game_over_rng_state;

static float clamp01(float v)
{
    if (v < 0.0f) return 0.0f;
    if (v > 1.0f) return 1.0f;
    return v;
}

static float smoothstep01(float t)
{
    t = clamp01(t);
    return t * t * (3.0f - 2.0f * t);
}

static float lerpf(float a, float b, float t)
{
    return a + (b - a) * t;
}

static uint32_t game_over_rng_next(void)
{
    if (s_game_over_rng_state == 0u) {
        uintptr_t a = (uintptr_t)&g_game_manager;
        uintptr_t b = (uintptr_t)&s_game_over_rng_state;
        uint32_t seed = (uint32_t)(a ^ (a >> 32) ^ b ^ (b >> 17));
        seed ^= (uint32_t)(time_now() * 1000.0);
        if (seed == 0u) seed = 0xA511E9B3u;
        s_game_over_rng_state = seed;
    }

    s_game_over_rng_state = s_game_over_rng_state * 1664525u + 1013904223u;
    return s_game_over_rng_state;
}

static const char* game_over_pick_message_from_group(const game_over_message_group_t* group)
{
    if (!group || !group->messages || group->message_count == 0) return NULL;
    if (group->message_count == 1) return group->messages[0];
    return group->messages[game_over_rng_next() % group->message_count];
}

void game_manager_init(void)
{
    game_manager_reset_to_playing();
}

void game_manager_shutdown(void)
{
    game_manager_reset_to_playing();
}

const char* game_manager_startup_tmx_path(void)
{
    return GAME_MANAGER_STARTUP_TMX;
}

static const char* game_manager_subtitle_for_reason(game_over_reason_t reason)
{
    static const char* const acid_room_subtitles[] = {
        "Pro tip: corrosive fumes are not breathable.",
        "The green vapor was not part of the ventilation plan.",
        "Air quality: chemically hostile.",
        "Your lungs have declined further participation.",
        "Containment failed. So did you.",
        "Next time, avoid the acid vapor.",
        "Warning labels were not decorative.",
        "You have been dissolved into a valuable lesson.",
        "Corrosive atmosphere detected. Too late.",
        "This area is best observed from outside.",
        "Industrial hygiene score: catastrophic.",
        "The ventilation system sends its regards.",
        "Exposure limit exceeded.",
        "Hazardous materials: 1. You: 0.",
        "You stayed past the recommended exposure time.",
        "The factory appreciates your contribution to safety statistics.",
        "Acid vapor is not a suggested gameplay feature.",
        "You have been officially overexposed.",
    };
    static const game_over_message_group_t acid_room_group = {
        .messages = acid_room_subtitles,
        .message_count = sizeof(acid_room_subtitles) / sizeof(acid_room_subtitles[0]),
    };

    static const char* const mech_shock_subtitles[] = {
        "Watch out for the mech. He is SHOCKING.",
        "You stood too close. The mech noticed.",
        "Electrical discharge: lethal. Distance: insufficient.",
        "The mech does not appreciate proximity.",
        "Next time, respect the charge radius.",
        "High voltage. No warning label needed.",
    };
    static const game_over_message_group_t mech_shock_group = {
        .messages = mech_shock_subtitles,
        .message_count = sizeof(mech_shock_subtitles) / sizeof(mech_shock_subtitles[0]),
    };

    switch (reason) {
        case REASON_NONE:
            return NULL;
        case REASON_ACID_ROOM:
            return game_over_pick_message_from_group(&acid_room_group);
        case REASON_MECH_SHOCK:
            return game_over_pick_message_from_group(&mech_shock_group);
    }

    return NULL;
}

void game_manager_reset_to_playing(void)
{
    g_game_manager = (game_manager_t){
        .state = GAME_MANAGER_STATE_PLAYING,
        .reason = REASON_NONE,
        .start_zoom = 1.0f,
        .target_zoom = 1.0f,
    };
}

void game_manager_game_over(game_over_reason_t reason)
{
    if (g_game_manager.state == GAME_MANAGER_STATE_GAME_OVER) return;

    camera_config_t cfg = camera_get_config();
    g_game_manager.state = GAME_MANAGER_STATE_GAME_OVER;
    g_game_manager.reason = reason;
    g_game_manager.t_sec = 0.0f;
    g_game_manager.start_zoom = cfg.zoom > 0.0f ? cfg.zoom : 1.0f;
    g_game_manager.target_zoom = g_game_manager.start_zoom * GAME_OVER_TARGET_ZOOM_MUL;
    g_game_manager.focus = cfg.position;
    g_game_manager.has_focus = false;
    g_game_manager.view = (game_over_view_t){0};
    g_game_manager.view.subtitle = game_manager_subtitle_for_reason(reason);

    ecs_entity_t player = ecs_find_player();
    gfx_vec2 player_pos = {0};
    if (ecs_get_position(player, &player_pos)) {
        g_game_manager.focus = player_pos;
        g_game_manager.has_focus = true;
    }
}

static bool game_manager_retry_pressed(const input_t* in)
{
    if (!in) return false;
    return input_pressed(in, ACT_LEFT)
        || input_pressed(in, ACT_RIGHT)
        || input_pressed(in, ACT_UP)
        || input_pressed(in, ACT_DOWN);
}

bool game_manager_retry_from_game_over(void)
{
    if (!game_manager_is_game_over()) return false;
    if (g_game_manager.t_sec < GAME_OVER_RETRY_DELAY_SEC) return false;

    visibility_set_global_fade_alpha(0.0f);
    scene_load_err_t err = game_level_manager_reset_run();
    if (err != SCENE_LOAD_ERR_NONE) {
        visibility_set_global_fade_alpha(1.0f);
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR,
             "game_manager: retry failed (%s)", engine_scenes_err_str(err));
        g_game_manager.view.show_retry_prompt = true;
        g_game_manager.view.retry_prompt_alpha = 1.0f;
        return false;
    }

    game_manager_reset_to_playing();
    visibility_fade_in(GAME_OVER_RETRY_FADE_SEC);
    return true;
}

game_manager_state_t game_manager_state(void)
{
    return g_game_manager.state;
}

bool game_manager_is_game_over(void)
{
    return g_game_manager.state == GAME_MANAGER_STATE_GAME_OVER;
}

bool game_manager_should_hide_hud(void)
{
    return game_manager_is_game_over();
}

bool game_manager_should_block_input(void)
{
    return game_manager_is_game_over();
}

game_over_view_t game_manager_game_over_view(void)
{
    return g_game_manager.view;
}

static void game_manager_freeze_player_motion(void)
{
    if (!game_manager_is_game_over()) return;

    for (int e = 0; e < ECS_MAX_ENTITIES; ++e) {
        if (!ecs_alive_idx(e)) continue;
        if (!ecs_role_is_player_idx(e)) continue;
        if ((ecs_mask[e] & CMP_MASK(CMP_VEL)) == 0) continue;
        cmp_vel[e].x = 0.0f;
        cmp_vel[e].y = 0.0f;
    }
}

static void game_manager_present(float dt)
{
    if (!game_manager_is_game_over()) return;

    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.10f) dt = 0.10f;
    g_game_manager.t_sec += dt;

    const float t = smoothstep01(g_game_manager.t_sec / GAME_OVER_INTRO_SEC);
    g_game_manager.view.overlay_alpha = lerpf(0.0f, 0.66f, t);
    g_game_manager.view.title_alpha = smoothstep01((g_game_manager.t_sec - 0.20f) / 0.80f);
    g_game_manager.view.red_pulse = (sinf(g_game_manager.t_sec * 7.5f) + 1.0f) * 0.5f;
    g_game_manager.view.show_retry_prompt = g_game_manager.t_sec >= GAME_OVER_RETRY_DELAY_SEC;
    g_game_manager.view.retry_prompt_alpha =
        smoothstep01((g_game_manager.t_sec - GAME_OVER_RETRY_DELAY_SEC) / GAME_OVER_RETRY_FADE_SEC);

    ecs_entity_t player = ecs_find_player();
    gfx_vec2 player_pos = {0};
    if (ecs_get_position(player, &player_pos)) {
        g_game_manager.focus = player_pos;
        g_game_manager.has_focus = true;
    }

    if (g_game_manager.has_focus) {
        camera_config_t cfg = camera_get_config();
        cfg.target = ecs_null();
        cfg.position = g_game_manager.focus;
        cfg.deadzone_x = 0.0f;
        cfg.deadzone_y = 0.0f;
        cfg.zoom = lerpf(g_game_manager.start_zoom, g_game_manager.target_zoom, t);
        camera_set_config(&cfg);
    }
}

static void game_manager_tick(float dt)
{
    (void)dt;
    game_manager_freeze_player_motion();
}

static void game_manager_input(float dt, const input_t* in)
{
    (void)dt;
    if (!game_manager_is_game_over()) return;
    if (g_game_manager.t_sec < GAME_OVER_RETRY_DELAY_SEC) return;
    if (!game_manager_retry_pressed(in)) return;
    (void)game_manager_retry_from_game_over();
}

SYSTEMS_ADAPT_BOTH(sys_game_manager_input_adapt, game_manager_input)
SYSTEMS_ADAPT_DT(sys_game_manager_tick_adapt, game_manager_tick)
SYSTEMS_ADAPT_DT(sys_game_manager_present_adapt, game_manager_present)
