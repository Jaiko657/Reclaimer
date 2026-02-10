#include "engine/app/engine_phases/engine_phase_engine_hooks.h"

#include "engine/app/engine_phases/engine_phase.h"
#include "engine/core/logger/logger.h"
#include "engine/services/room_graph/room_graph.h"
#include "engine/world/world_areas.h"
#include "engine/world/world_map.h"
#include "game/doors/door_registry.h"

// Engine-side scene finalization runs before game hooks so game code can rely on
// fresh world-derived services (areas/room graph/door connectors).
static void engine_scene_did_load(engine_phase_t phase, void* data)
{
    (void)phase;
    (void)data;

    const world_map_t* map = world_get_map();
    if (!map) {
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR, "scene_did_load(engine): no world map loaded");
        return;
    }

    if (!world_areas_load(map)) {
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR, "scene_did_load(engine): world_areas_load failed");
        return;
    }
    if (!room_graph_rebuild_from_world_areas()) {
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR, "scene_did_load(engine): room_graph rebuild failed");
        return;
    }

    door_registry_rebuild_connectors();
}

void engine_phase_register_engine_hooks(void)
{
    engine_phase_register(
        ENGINE_PHASE_SCENE_DID_LOAD,
        -100,
        engine_scene_did_load,
        NULL,
        "engine_scene_did_load");
}
