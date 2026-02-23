#pragma once
#include <stdbool.h>
#include "engine/ecs/ecs.h"

bool engine_init(const char *title, int argc, char** argv);
int  engine_run(void);
void engine_shutdown(void);

// Load TMX collision + bind renderer. No entity spawning or phase runs.
// Used by bootstrap and scene system. Callers handle their own error recovery.
bool engine_load_world(const char* tmx_path);

// Configure which TMX to load at startup (call during GAME_INIT).
bool engine_set_world_tmx_path(const char* tmx_path);
bool engine_has_startup_world_tmx_path(void);

// Returns the current scene TMX path (delegates to engine_scenes).
const char* engine_get_world_tmx_path(void);

#if DEBUG_BUILD
// Debug: reload current TMX, rebuild world-derived services, run SCENE_DID_LOAD.
bool engine_reload_world(void);
#endif
