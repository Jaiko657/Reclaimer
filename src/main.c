#include "engine/app/engine_manager/engine_manager.h"
#include "engine/app/engine_phases/engine_phase.h"
#include "engine/core/backend/backend_init.h"
#include "game/game.h"

#include <stddef.h>

static void game_init_phase(engine_phase_t phase, void* data)
{
    (void)phase;
    (void)data;
    game_init();
}

static void game_shutdown_phase(engine_phase_t phase, void* data)
{
    (void)phase;
    (void)data;
    game_shutdown();
}

int main(int argc, char** argv)
{
    init_backend();

    engine_phase_register(ENGINE_PHASE_GAME_INIT, 0, game_init_phase, NULL, "game_init");
    engine_phase_register(ENGINE_PHASE_PRE_SHUTDOWN, 0, game_shutdown_phase, NULL, "game_shutdown");

    if (!engine_init("Eco Reclaimer: 0.7", argc, argv)) {
        return 1;
    }

    int code = engine_run();
    engine_shutdown();
    return code;
}
