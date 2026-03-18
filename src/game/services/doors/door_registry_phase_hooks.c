#include "game/services/doors/door_registry_phase_hooks.h"

#include "engine/app/engine_phases/engine_phase.h"
#include "game/services/doors/door_registry.h"

static void game_doors_scene_did_load(engine_phase_t phase, void* data)
{
    (void)phase;
    (void)data;
    door_registry_rebuild_connectors();
}

void door_registry_phase_hooks_register(void)
{
    // Runs after engine scene prep hooks (which run at -100) so world areas/room
    // graph are ready before rebuilding game-side door connector bindings.
    engine_phase_register(
        ENGINE_PHASE_SCENE_DID_LOAD,
        -50,
        game_doors_scene_did_load,
        NULL,
        "game_doors_scene_did_load");
}
