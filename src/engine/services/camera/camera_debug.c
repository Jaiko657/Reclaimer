#if DEBUG_BUILD

#include "engine/services/camera/camera.h"
#include "engine/debug/debug_commands/debug_command_registry.h"

#include <stdio.h>

static void handle_set_camera_zoom(const char* args)
{
    float z = 0.0f;
    if (sscanf(args, "%f", &z) != 1) return;
    camera_config_t cfg = camera_get_config();
    cfg.zoom = z;
    camera_set_config(&cfg);
}

static void handle_get_camera_zoom(const char* args)
{
    (void)args;
    dbgcmd_replyf("camera_zoom: %.2f\n", camera_get_config().zoom);
}

static void handle_set_camera_target(const char* args)
{
    if (!args) {
        dbgcmd_replyf("usage: set camera_target <entity_name|idx gen>\n");
        return;
    }

    const char* p = skip_ws(args);
    if (!p || *p == '\0') {
        dbgcmd_replyf("usage: set camera_target <entity_name|idx gen>\n");
        return;
    }

    ecs_entity_t e = ecs_null();
    if (!get_handle(&p, &e)) {
        dbgcmd_replyf("camera_target: entity not found (use <entity_name|idx gen>)\n");
        return;
    }

    camera_set_target(e);
    dbgcmd_replyf("camera_target: set to idx=%u gen=%u\n", e.idx, e.gen);
}

static void handle_get_camera_target(const char* args)
{
    (void)args;
    camera_config_t cfg = camera_get_config();
    dbgcmd_replyf("camera_target: idx=%u gen=%u\n", cfg.target.idx, cfg.target.gen);
}

void debug_command_register_camera(void)
{
    dbgcmd_register_set("camera_zoom",   handle_set_camera_zoom);
    dbgcmd_register_get("camera_zoom",   handle_get_camera_zoom);
    dbgcmd_register_set("camera_target", handle_set_camera_target);
    dbgcmd_register_get("camera_target", handle_get_camera_target);
}

#endif
