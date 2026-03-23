#include "engine/ecs/ecs_engine.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/core/logger/logger.h"

static void sys_anim_sprite_impl(float dt)
{
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i)
    {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & (CMP_MASK(CMP_SPR) | CMP_MASK(CMP_ANIM))) != (CMP_MASK(CMP_SPR) | CMP_MASK(CMP_ANIM))) continue;

        cmp_anim_t*   a = &cmp_anim[i];
        cmp_sprite_t* s = &cmp_spr[i];

        if (!a->frames_per_anim || !a->anim_offsets || !a->frames) continue;

        int anim = a->current_anim;
        if (anim < 0 || anim >= a->anim_count) continue;

        int seq_len = a->frames_per_anim[anim];
        if (seq_len <= 0) continue;

        // --- advance time and frame index ---
        a->current_time += dt;
        while (a->current_time >= a->frame_duration) {
            a->current_time -= a->frame_duration;
            a->frame_index++;
            if (a->frame_index >= seq_len) {
                bool loop = !a->loops_per_anim || a->loops_per_anim[anim];
                if (loop) {
                    a->frame_index = 0;
                } else {
                    a->frame_index = seq_len - 1;
                    a->current_time = 0.0f;
                    break;
                }
            }
        }

        int offset = a->anim_offsets[anim];
        anim_frame_coord_t fc = a->frames[offset + a->frame_index];
        int frame_w = a->frame_w;
        int frame_h = a->frame_h;
        int x = fc.col * frame_w;
        int y = fc.row * frame_h;

        s->src = gfx_rect_xywh((float)x, (float)y, (float)frame_w, (float)frame_h);
    }
}

SYSTEMS_ADAPT_DT(sys_anim_sprite_adapt, sys_anim_sprite_impl)
