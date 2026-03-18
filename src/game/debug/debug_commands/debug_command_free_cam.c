#include "game/ecs/ecs_game.h"
#include "game/ecs/helpers/ecs_player_helpers.h"
#include "game/debug/debug_commands/debug_command_free_cam.h"
#include "game/game_actions.h"
#include "engine/ecs/ecs.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/services/camera/camera.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"

#include <stdio.h>

#if DEBUG_BUILD

#include "engine/debug/debug_commands/debug_command_registry.h"

static bool g_freecam_active = false;
static float g_freecam_zoom = 3.0f;
static float g_freecam_speed = 220.0f;
static ecs_entity_t g_ghost = { .idx = UINT32_MAX, .gen = 0 };
static camera_config_t g_saved_camera_config;

void freecam_integrate(float dt, const input_t* in)
{
    if (!g_freecam_active) return;
    int gi = ent_index_checked(g_ghost);
    if (gi < 0 || !(ecs_mask[gi] & (CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL)))) return;

    float move_x = 0.0f;
    float move_y = 0.0f;
    game_input_move_axis(in, &move_x, &move_y);
    cmp_vel[gi].x = move_x * g_freecam_speed;
    cmp_vel[gi].y = move_y * g_freecam_speed;

    cmp_pos[gi].x += cmp_vel[gi].x * dt;
    cmp_pos[gi].y += cmp_vel[gi].y * dt;
    cmp_vel[gi].x = 0.0f;
    cmp_vel[gi].y = 0.0f;
}

SYSTEMS_ADAPT_BOTH(sys_freecam_integrate_adapt, freecam_integrate)

static void freecam_enter(void)
{
    ecs_entity_t player = ecs_find_player();
    int pi = ent_index_checked(player);
    if (pi < 0 || !(ecs_mask[pi] & CMP_MASK(CMP_PLAYER))) return;

    g_saved_camera_config = camera_get_config();

    gfx_vec2 pos = { 0.0f, 0.0f };
    if (!ecs_get_position(player, &pos)) return;

    ecs_entity_t ghost = ecs_create();
    if (ghost.idx == UINT32_MAX) return;
    cmp_add_position(ghost, pos.x, pos.y);
    cmp_add_velocity(ghost, 0.0f, 0.0f, DIR_SOUTH);

    g_ghost = ghost;
    g_freecam_active = true;

    camera_set_target(ghost);
    camera_config_t cfg = g_saved_camera_config;
    cfg.target = ghost;
    cfg.zoom = g_freecam_zoom;
    cfg.deadzone_x = 0.0f;
    cfg.deadzone_y = 0.0f;
    camera_set_config(&cfg);
}

static void freecam_exit(void)
{
    if (!g_freecam_active) return;
    ecs_entity_t player = ecs_find_player();
    camera_set_target(player);
    camera_set_config(&g_saved_camera_config);
    ecs_destroy(g_ghost);
    g_ghost = (ecs_entity_t){ .idx = UINT32_MAX, .gen = 0 };
    g_freecam_active = false;
}

void freecam_set(int on)
{
    if (on) {
        if (g_freecam_active) return;
        freecam_enter();
    } else {
        freecam_exit();
    }
}

int freecam_get(void)
{
    return g_freecam_active ? 1 : 0;
}

static void handle_set_free_cam(const char* args)
{
    int v = 0;
    if (sscanf(args, "%d", &v) != 1) return;
    freecam_set(v != 0);
}

static void handle_get_free_cam(const char* args)
{
    (void)args;
    dbgcmd_replyf("free_cam: %d\n", freecam_get());
}

static void handle_set_free_cam_zoom(const char* args)
{
    float z = 0.0f;
    if (sscanf(args, "%f", &z) != 1) return;
    if (z <= 0.0f) z = 1.0f;
    g_freecam_zoom = z;
    if (g_freecam_active) {
        camera_config_t cfg = camera_get_config();
        cfg.zoom = g_freecam_zoom;
        camera_set_config(&cfg);
    }
}

static void handle_get_free_cam_zoom(const char* args)
{
    (void)args;
    dbgcmd_replyf("free_cam_zoom: %.2f\n", g_freecam_zoom);
}

void debug_command_register_free_cam(void)
{
    dbgcmd_register_set("free_cam", handle_set_free_cam);
    dbgcmd_register_get("free_cam", handle_get_free_cam);
    dbgcmd_register_set("free_cam_zoom", handle_set_free_cam_zoom);
    dbgcmd_register_get("free_cam_zoom", handle_get_free_cam_zoom);
}

#else

void sys_freecam_integrate_adapt(float dt, const input_t* in)
{
    (void)dt;
    (void)in;
}

void freecam_set(int on)
{
    (void)on;
}

int freecam_get(void)
{
    return 0;
}

#endif
