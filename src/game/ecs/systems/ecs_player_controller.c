//==== FROM ecs_input_system.c ====
#include "game/ecs/ecs_game.h"
#include "engine/core/input/input.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "game/game_actions.h"
#include "game/debug/debug_commands/debug_command_free_cam.h"
#include "game/game_manager.h"
#include "game/player_tools.h"

static facing_t dir_from_axis(float move_x, float move_y, facing_t fallback)
{
    if (move_x == 0.0f && move_y == 0.0f) {
        return fallback;
    }

    if (move_y < 0.0f) {                 // NORTH half
        if      (move_x < 0.0f) return DIR_NORTHWEST;
        else if (move_x > 0.0f) return DIR_NORTHEAST;
        else                       return DIR_NORTH;
    }
    else if (move_y > 0.0f) {           // SOUTH half
        if      (move_x < 0.0f) return DIR_SOUTHWEST;
        else if (move_x > 0.0f) return DIR_SOUTHEAST;
        else                       return DIR_SOUTH;
    }
    else {                                 // Horizontal only
        if      (move_x < 0.0f) return DIR_WEST;
        else if (move_x > 0.0f) return DIR_EAST;
    }
    // Shuts up compiler, but not sure if it's even possible to get here.
    return fallback;
}

void sys_player_controller(float dt, const input_t* in)
{
    const float DEFAULT_PLAYER_MOVE_SPEED = 120.0f;
    const float CHANGE_TIME = 0.04f;   // 40 ms

    if (game_manager_should_block_input()) {
        for (int e = 0; e < ECS_MAX_ENTITIES; ++e) {
            if (!ecs_alive_idx(e)) continue;
            if ((ecs_mask[e] & (CMP_MASK(CMP_PLAYER) | CMP_MASK(CMP_VEL)))
                != (CMP_MASK(CMP_PLAYER) | CMP_MASK(CMP_VEL))) {
                continue;
            }
            cmp_vel[e].x = 0.0f;
            cmp_vel[e].y = 0.0f;
        }
        return;
    }

    player_tools_handle_input(in);

    for (int e = 0; e < ECS_MAX_ENTITIES; ++e) {
        if (!ecs_alive_idx(e)) continue;
        if ((ecs_mask[e] & (CMP_MASK(CMP_PLAYER) | CMP_MASK(CMP_VEL))) != (CMP_MASK(CMP_PLAYER) | CMP_MASK(CMP_VEL))) continue;
        if ((ecs_mask[e] & CMP_MASK(CMP_CONVEYOR_RIDER)) && cmp_conveyor_rider[e].active_count > 0 &&
            cmp_conveyor_rider[e].block_player_input) {
            cmp_vel[e].x = 0.0f;
            cmp_vel[e].y = 0.0f;
            continue;
        }

        cmp_velocity_t*      v = &cmp_vel[e];
        smoothed_facing_t*   f = &v->facing;
        float move_x = 0.0f;
        float move_y = 0.0f;

        if (freecam_get()) {
            v->x = 0.0f;
            v->y = 0.0f;
            f->rawDir        = f->facingDir;
            f->candidateDir  = f->facingDir;
            f->candidateTime = 0.0f;
            break;
        }

        game_input_move_axis(in, &move_x, &move_y);

        float speed = v->move_speed > 0.0f ? v->move_speed : DEFAULT_PLAYER_MOVE_SPEED;
        v->x = move_x * speed;
        v->y = move_y * speed;

        const int hasInput = (move_x != 0.0f || move_y != 0.0f);
        if (!hasInput) {
            f->rawDir        = f->facingDir;
            f->candidateDir  = f->facingDir;
            f->candidateTime = 0.0f;
            break;
        }
        facing_t newRaw = dir_from_axis(move_x, move_y, f->facingDir);
        f->rawDir = newRaw;
        if (newRaw == f->facingDir) {
            f->candidateDir  = f->facingDir;
            f->candidateTime = 0.0f;
            break;
        }

        // Add time
        if (newRaw == f->candidateDir) {
            f->candidateTime += dt;
        } else {
            f->candidateDir  = newRaw;
            f->candidateTime = dt;
        }

        // Threshold hit
        if (f->candidateTime >= CHANGE_TIME) {
            f->facingDir     = f->candidateDir;
            f->candidateTime = 0.0f;
        }
    }
}

SYSTEMS_ADAPT_BOTH(sys_player_controller_adapt, sys_player_controller)
