#pragma once

#include <stdbool.h>

#include "engine/app/engine_scenes/engine_scenes.h"

typedef enum {
    LEVEL_SCENE_HUB = 0,
    LEVEL_SCENE_MAP,
} level_scene_t;

typedef struct {
    bool active;
    char title[64];
    char subtitle[64];
    float progress;
    float content_alpha;
    bool waiting_for_ready;
} level_transition_view_t;

void game_level_manager_init(void);
void game_level_manager_shutdown(void);

// Path to the hub TMX. This is also the startup world — the engine boots into
// the hub, and return_to_hub / reset_run reload this same map.
const char* game_level_manager_hub_tmx_path(void);

// Start a run: kicks off background generation for ahead_count levels.
// seed is sanitized to a 16-character map seed before generation. ahead_count must be >= 1.
void game_level_manager_start_run(const char* seed, int ahead_count);

level_scene_t game_level_manager_current_scene(void);
int           game_level_manager_current_level(void); // 0 = hub, 1+ = level number

bool game_level_manager_is_run_active(void);
bool game_level_manager_transition_view(level_transition_view_t* out);

// Queue a scene transition to be processed by game_level_manager_update().
void game_level_manager_request_go_to_next_level(void);
void game_level_manager_request_return_to_hub(void);

// Main-thread service tick. Processes queued transition requests.
void game_level_manager_update(float dt);

// True if the next level's TMX file exists on disk and can be loaded immediately.
bool game_level_manager_is_next_level_ready(void);

// Transition to the next generated level (preserves player entity via PRESERVE_MOVE).
scene_load_err_t game_level_manager_go_to_next_level(void);

// Return to hub world. Keeps current_level as run progression.
scene_load_err_t game_level_manager_return_to_hub(void);

// Full run reset: cancels worker, resets level counter, reloads hub.
// Called by game_manager on retry. Caller must call start_run() to begin a new run.
scene_load_err_t game_level_manager_reset_run(void);
