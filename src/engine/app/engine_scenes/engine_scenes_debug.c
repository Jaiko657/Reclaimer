#if DEBUG_BUILD

#include "engine/app/engine_scenes/engine_scenes.h"

#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/services/toast/toast.h"

#include <stdio.h>

static void handle_run_scene_transition(const char* args)
{
    scene_transition_options_t options;
    scene_load_err_t err;

    (void)args;

    engine_scenes_transition_options_init(&options);
    engine_scenes_transition_options_add(&options, "player", SCENE_TRANSITION_PRESERVE_MOVE);

    err = engine_scenes_transition_to("assets/maps/start2.tmx", &options);
    ui_toast(1.5f, "Scene transition: %s", engine_scenes_err_str(err));
    printf("scene_transition: %s\n", engine_scenes_err_str(err));
}

void debug_command_register_engine_scenes(void)
{
    dbgcmd_register_run("scene_transition", handle_run_scene_transition);
}

#endif
