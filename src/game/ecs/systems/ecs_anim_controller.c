//==== FROM ecs_anim_controller.c ====
#include "game/ecs/ecs_game.h"
#include "engine/core/logger/logger.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"

static void sys_anim_controller_impl(void)
{
    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        if ((ecs_mask[idx] & (CMP_MASK(CMP_ANIM) | CMP_MASK(CMP_VEL))) != (CMP_MASK(CMP_ANIM) | CMP_MASK(CMP_VEL))) {
            continue;
        }

        cmp_anim_t* a = &cmp_anim[idx];
        cmp_velocity_t* v = &cmp_vel[idx];

        float vx = v->x;
        float vy = v->y;
        float speed2 = vx * vx + vy * vy;

        int dir = (int)v->facing.facingDir;
        const float IDLE_THRESHOLD_SQ = 0.1f * 0.1f;  /* Speed must be below 0.1 units/frame to be idle */
        int new_anim = (speed2 < IDLE_THRESHOLD_SQ) ? (8 + dir) : dir;

        if (new_anim >= MAX_ANIMS) {
            LOGC(LOGCAT_ECS, LOG_LVL_ERROR, "New animation: %i outside of max animation %i", new_anim, MAX_ANIMS);
            continue;
        }
        if (new_anim != a->current_anim) {
            a->current_anim = new_anim;
            a->frame_index = 0;
            a->current_time = 0.0f;
        }

        if (!a->frames_per_anim || !a->anim_offsets || !a->frames) continue;

        int seq_len = a->frames_per_anim[a->current_anim];
        if (seq_len <= 0) continue;
    }
}

SYSTEMS_ADAPT_VOID(sys_anim_controller_adapt, sys_anim_controller_impl)
