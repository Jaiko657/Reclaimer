#include "game/services/level/game_level_manager.h"
#include "game/services/level/map_gen_manager.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/core/logger/logger.h"
#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/services/visibility/visibility.h"
#include "game/ecs/systems/ecs_gravity_gun.h"
#include "game/player_tools.h"

#include <stdio.h>

#define HUB_TMX "assets/maps/start (new).tmx"
#define LEVEL_TRANSITION_FADE_OUT_SEC 0.25f
#define LEVEL_TRANSITION_FADE_IN_SEC 0.5f
#define LEVEL_TRANSITION_LOAD_SCREEN_SEC 1.0f
#define LEVEL_TRANSITION_LOAD_TEXT_FADE_SEC 0.1f

typedef enum {
    LEVEL_TRANSITION_NONE = 0,
    LEVEL_TRANSITION_GO_NEXT,
    LEVEL_TRANSITION_RETURN_HUB,
} level_transition_request_t;

typedef struct {
    level_scene_t scene;
    int           current_level; // 0 = hub
    bool          run_active;
    bool          request_go_next;
    bool          request_return_hub;
    level_transition_request_t transition;
    float         transition_timer_sec;
    bool          waiting_for_ready;
} game_level_manager_t;

static game_level_manager_t g_lm;

// TEMP DEBUG TRANSITION BLOCK: remove after level testing over.
static void game_level_manager_apply_temp_debug_transition_settings(level_scene_t scene)
{
    if (scene == LEVEL_SCENE_MAP) {
        debug_command("set camera_zoom 1");
        debug_command("set visibility_culling 0");
    } else {
        debug_command("set camera_zoom 3");
        debug_command("set visibility_culling 1");
    }
}
// END TEMP DEBUG TRANSITION BLOCK.

void game_level_manager_init(void)
{
    g_lm = (game_level_manager_t){
        .scene         = LEVEL_SCENE_HUB,
        .current_level = 0,
        .run_active    = false,
    };
}

void game_level_manager_shutdown(void)
{
    g_lm = (game_level_manager_t){0};
}

const char* game_level_manager_hub_tmx_path(void)
{
    return HUB_TMX;
}

void game_level_manager_start_run(const char* seed, int ahead_count)
{
    g_lm.run_active    = true;
    g_lm.current_level = 0;
    g_lm.scene         = LEVEL_SCENE_HUB;
    map_gen_manager_start_run(seed, ahead_count);
}

level_scene_t game_level_manager_current_scene(void)
{
    return g_lm.scene;
}

int game_level_manager_current_level(void)
{
    return g_lm.current_level;
}

bool game_level_manager_is_run_active(void)
{
    return g_lm.run_active;
}

bool game_level_manager_transition_view(level_transition_view_t* out)
{
    if (!out) return false;
    *out = (level_transition_view_t){0};
    if (g_lm.transition == LEVEL_TRANSITION_NONE) return false;
    if (g_lm.transition_timer_sec > LEVEL_TRANSITION_LOAD_SCREEN_SEC) return false;

    out->active = true;
    if (g_lm.transition == LEVEL_TRANSITION_GO_NEXT) {
        snprintf(out->title, sizeof(out->title),
                 "Traveling to Factory %d", g_lm.current_level + 1);
        snprintf(out->subtitle, sizeof(out->subtitle), "Routing cargo line");
    } else {
        snprintf(out->title, sizeof(out->title), "Returning to Hub");
        snprintf(out->subtitle, sizeof(out->subtitle), "Recycling route data");
    }

    float timer_sec = g_lm.transition_timer_sec;
    if (timer_sec < 0.0f) timer_sec = 0.0f;
    out->progress = 1.0f - (timer_sec / LEVEL_TRANSITION_LOAD_SCREEN_SEC);
    if (out->progress < 0.0f) out->progress = 0.0f;
    if (out->progress > 1.0f) out->progress = 1.0f;
    out->waiting_for_ready = g_lm.waiting_for_ready;

    const float elapsed_sec = LEVEL_TRANSITION_LOAD_SCREEN_SEC - timer_sec;
    float alpha = 1.0f;
    if (g_lm.waiting_for_ready) {
        alpha = 1.0f;
    } else if (LEVEL_TRANSITION_LOAD_TEXT_FADE_SEC > 0.0f) {
        const float fade_in_alpha = elapsed_sec / LEVEL_TRANSITION_LOAD_TEXT_FADE_SEC;
        const float fade_out_alpha = timer_sec / LEVEL_TRANSITION_LOAD_TEXT_FADE_SEC;
        alpha = fade_in_alpha < fade_out_alpha ? fade_in_alpha : fade_out_alpha;
    }
    if (alpha < 0.0f) alpha = 0.0f;
    if (alpha > 1.0f) alpha = 1.0f;
    out->content_alpha = alpha;
    return true;
}

void game_level_manager_request_go_to_next_level(void)
{
    if (g_lm.transition != LEVEL_TRANSITION_NONE) return;
    g_lm.request_go_next = true;
}

void game_level_manager_request_return_to_hub(void)
{
    if (g_lm.transition != LEVEL_TRANSITION_NONE) return;
    g_lm.request_return_hub = true;
}

bool game_level_manager_is_next_level_ready(void)
{
    if (!g_lm.run_active) return false;
    return map_gen_manager_is_ready(g_lm.current_level + 1);
}

scene_load_err_t game_level_manager_go_to_next_level(void)
{
    if (!game_level_manager_is_next_level_ready()) {
        LOGC(LOGCAT_MAIN, LOG_LVL_INFO,
             "game_level_manager: level %d is not ready yet",
             g_lm.current_level + 1);
        return SCENE_LOAD_ERR_WORLD_LOAD_FAILED;
    }

    // Gather anything the player left behind in the hub so it isn't destroyed
    // with the scene: force-equip an unpicked-up gun (carried via PRESERVE)
    // and vacuum dropped thumpers back into the inventory count.
    grav_gun_force_equip_unheld_to_player();
    player_tools_noisemaker_gather_world();

    int next = g_lm.current_level + 1;
    const char* path = map_gen_manager_level_path(next);

    // Update state BEFORE calling the engine — SCENE_DID_LOAD fires synchronously
    // inside engine_scenes_transition_to, so callers see the new state immediately.
    int prev_level   = g_lm.current_level;
    g_lm.current_level = next;
    g_lm.scene         = LEVEL_SCENE_MAP;

    scene_transition_options_t opts;
    engine_scenes_transition_options_init(&opts);
    engine_scenes_transition_options_add(&opts, "player",       SCENE_TRANSITION_PRESERVE_MOVE);
    engine_scenes_transition_options_add(&opts, "tardas",       SCENE_TRANSITION_PRESERVE_MOVE);
    engine_scenes_transition_options_add(&opts, "gravity_gun",  SCENE_TRANSITION_PRESERVE);

    scene_load_err_t err = engine_scenes_transition_to(path, &opts);
    if (err != SCENE_LOAD_ERR_NONE) {
        g_lm.current_level = prev_level;
        g_lm.scene         = LEVEL_SCENE_HUB;
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR,
             "game_level_manager: transition to level %d failed (%s)",
             next, engine_scenes_err_str(err));
        return err;
    }

    map_gen_manager_consume(next);
    game_level_manager_apply_temp_debug_transition_settings(LEVEL_SCENE_MAP);
    return SCENE_LOAD_ERR_NONE;
}

scene_load_err_t game_level_manager_return_to_hub(void)
{
    // Update state BEFORE calling the engine for the same reason as go_to_next_level.
    // current_level is intentionally NOT reset — player keeps their level progression.
    level_scene_t prev_scene = g_lm.scene;
    g_lm.scene = LEVEL_SCENE_HUB;

    scene_transition_options_t opts;
    engine_scenes_transition_options_init(&opts);
    engine_scenes_transition_options_add(&opts, "player",      SCENE_TRANSITION_PRESERVE_MOVE);
    engine_scenes_transition_options_add(&opts, "tardas",      SCENE_TRANSITION_PRESERVE_MOVE);
    engine_scenes_transition_options_add(&opts, "gravity_gun", SCENE_TRANSITION_PRESERVE);

    scene_load_err_t err = engine_scenes_transition_to(HUB_TMX, &opts);
    if (err != SCENE_LOAD_ERR_NONE) {
        g_lm.scene = prev_scene;
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR,
             "game_level_manager: return to hub failed (%s)", engine_scenes_err_str(err));
        return err;
    }
    game_level_manager_apply_temp_debug_transition_settings(LEVEL_SCENE_HUB);
    return SCENE_LOAD_ERR_NONE;
}

scene_load_err_t game_level_manager_reset_run(void)
{
    map_gen_manager_cancel_run();
    g_lm.run_active    = false;
    g_lm.current_level = 0;
    g_lm.scene         = LEVEL_SCENE_HUB;

    scene_load_err_t err = engine_scenes_reload_fresh(HUB_TMX);
    if (err != SCENE_LOAD_ERR_NONE) {
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR,
             "game_level_manager: reset_run reload hub failed (%s)", engine_scenes_err_str(err));
    } else {
        game_level_manager_apply_temp_debug_transition_settings(LEVEL_SCENE_HUB);
    }
    return err;
}

static void game_level_manager_begin_transition(level_transition_request_t transition)
{
    g_lm.transition = transition;
    g_lm.transition_timer_sec =
        LEVEL_TRANSITION_FADE_OUT_SEC + LEVEL_TRANSITION_LOAD_SCREEN_SEC;
    g_lm.waiting_for_ready = false;
    visibility_fade_out(LEVEL_TRANSITION_FADE_OUT_SEC);

    /* Advance the prefetch horizon at the moment the transition starts so
       generation of the level beyond the destination overlaps with the
       cosmetic load screen instead of running serially after the destination
       map is loaded. consume() is idempotent and the call at the end of
       go_to_next_level() remains as a defensive backstop. */
    if (transition == LEVEL_TRANSITION_GO_NEXT && g_lm.run_active) {
        map_gen_manager_consume(g_lm.current_level + 1);
    }
}

static void game_level_manager_finish_transition(void)
{
    level_transition_request_t transition = g_lm.transition;
    g_lm.transition = LEVEL_TRANSITION_NONE;
    g_lm.transition_timer_sec = 0.0f;
    g_lm.waiting_for_ready = false;

    switch (transition) {
        case LEVEL_TRANSITION_GO_NEXT:
            (void)game_level_manager_go_to_next_level();
            break;

        case LEVEL_TRANSITION_RETURN_HUB:
            (void)game_level_manager_return_to_hub();
            break;

        case LEVEL_TRANSITION_NONE:
        default:
            break;
    }

    visibility_fade_in(LEVEL_TRANSITION_FADE_IN_SEC);
}

void game_level_manager_update(float dt)
{
    if (g_lm.transition != LEVEL_TRANSITION_NONE) {
        if (g_lm.transition_timer_sec > 0.0f) {
            g_lm.transition_timer_sec -= dt;
        }
        if (g_lm.transition_timer_sec <= 0.0f) {
            g_lm.transition_timer_sec = 0.0f;
            if (g_lm.transition == LEVEL_TRANSITION_GO_NEXT &&
                !game_level_manager_is_next_level_ready()) {
                g_lm.waiting_for_ready = true;
                return;
            }
            game_level_manager_finish_transition();
        }
        return;
    }

    if (g_lm.request_return_hub) {
        g_lm.request_return_hub = false;
        game_level_manager_begin_transition(LEVEL_TRANSITION_RETURN_HUB);
        return;
    }

    if (g_lm.request_go_next) {
        g_lm.request_go_next = false;
        if (!g_lm.run_active) {
            LOGC(LOGCAT_MAIN, LOG_LVL_INFO,
                 "game_level_manager: ignored next-level request with no active run");
            return;
        }
        game_level_manager_begin_transition(LEVEL_TRANSITION_GO_NEXT);
    }
}

SYSTEMS_ADAPT_DT(sys_game_level_manager_update_adapt, game_level_manager_update)
