#include "game/ecs/ecs_game.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/core/gfx/gfx.h"
#include "engine/ecs/ecs_proximity.h"
#include "engine/services/effects/fx_anim_library.h"
#include "game/game_fx_ids.h"
#include "game/game_manager.h"
#include "game/services/doors/door_registry.h"

#include <math.h>

#define ACID_WARMUP_SEC        (90.0f / 60.0f)
#define ACID_LOCKED_SEC        (300.0f / 60.0f)
#define ACID_COOLDOWN_SEC      (300.0f / 60.0f)
#define ACID_EFFECT_PERIOD_SEC   0.15f
#define ACID_TILE_SIZE           32.0f

static void acid_emitter_spawn_effect(float x, float y)
{
    (void)fx_anim_library_spawn(GAME_FX_ACID_PULSE, (gfx_vec2){ x, y });
}

static void acid_emitter_spawn_effects_for_entity(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    if ((ecs_mask[idx] & CMP_MASK(CMP_POS)) == 0) return;

    if ((ecs_mask[idx] & CMP_MASK(CMP_COL)) == 0 || cmp_col[idx].hx <= 0.0f || cmp_col[idx].hy <= 0.0f) {
        acid_emitter_spawn_effect(cmp_pos[idx].x, cmp_pos[idx].y);
        return;
    }

    const float cx = cmp_pos[idx].x;
    const float cy = cmp_pos[idx].y;
    const float hx = cmp_col[idx].hx;
    const float hy = cmp_col[idx].hy;

    const int min_tx = (int)floorf((cx - hx) / ACID_TILE_SIZE);
    const int max_tx = (int)floorf((cx + hx - 0.001f) / ACID_TILE_SIZE);
    const int min_ty = (int)floorf((cy - hy) / ACID_TILE_SIZE);
    const int max_ty = (int)floorf((cy + hy - 0.001f) / ACID_TILE_SIZE);

    for (int ty = min_ty; ty <= max_ty; ++ty) {
        const float py = ((float)ty * ACID_TILE_SIZE) + (ACID_TILE_SIZE * 0.5f);
        for (int tx = min_tx; tx <= max_tx; ++tx) {
            const float px = ((float)tx * ACID_TILE_SIZE) + (ACID_TILE_SIZE * 0.5f);
            acid_emitter_spawn_effect(px, py);
        }
    }
}

static bool acid_emitter_player_in_trigger(int emitter_idx)
{
    ecs_entity_t owner = handle_from_index(emitter_idx);
    ecs_prox_iter_t it;

    it = ecs_prox_enter_begin();
    ecs_prox_view_t v;
    while (ecs_prox_enter_next(&it, &v)) {
        if (v.trigger_owner.idx != owner.idx || v.trigger_owner.gen != owner.gen) continue;
        int mi = ent_index_checked(v.matched_entity);
        if (mi >= 0 && (ecs_mask[mi] & CMP_MASK(CMP_PLAYER))) return true;
    }

    it = ecs_prox_stay_begin();
    while (ecs_prox_stay_next(&it, &v)) {
        if (v.trigger_owner.idx != owner.idx || v.trigger_owner.gen != owner.gen) continue;
        int mi = ent_index_checked(v.matched_entity);
        if (mi >= 0 && (ecs_mask[mi] & CMP_MASK(CMP_PLAYER))) return true;
    }

    return false;
}

static void sys_acid_emitter_tick_impl(float dt)
{
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if (!(ecs_mask[i] & CMP_MASK(CMP_ACID_EMITTER))) continue;

        cmp_acid_emitter_t* ge = &cmp_acid_emitter[i];

        switch (ge->state) {
            case ACID_STATE_IDLE:
                ge->effect_timer_sec = 0.0f;
                if (acid_emitter_player_in_trigger(i)) {
                    ge->state = ACID_STATE_WARMUP;
                    ge->state_timer_sec = ACID_WARMUP_SEC;
                    ge->effect_timer_sec = 0.0f;
                }
                break;

            case ACID_STATE_WARMUP:
                ge->state_timer_sec -= dt;
                if (ge->state_timer_sec <= 0.0f) {
                    door_registry_set_room_doors_locked((room_id_t)ge->room_id, true);
                    ge->state = ACID_STATE_LOCKED;
                    ge->state_timer_sec = ACID_LOCKED_SEC;
                    ge->effect_timer_sec = ACID_EFFECT_PERIOD_SEC;
                }
                break;

            case ACID_STATE_LOCKED:
                if (ge->effect_timer_sec <= 0.0f) {
                    acid_emitter_spawn_effects_for_entity(i);
                    ge->effect_timer_sec = ACID_EFFECT_PERIOD_SEC;
                }
                ge->state_timer_sec -= dt;
                ge->effect_timer_sec -= dt;
                if (ge->state_timer_sec <= 0.0f) {
                    if (acid_emitter_player_in_trigger(i)) {
                        game_manager_game_over(REASON_ACID_ROOM);
                        ge->state_timer_sec = ACID_LOCKED_SEC;
                        ge->effect_timer_sec = ACID_EFFECT_PERIOD_SEC;
                    } else {
                        door_registry_set_room_doors_locked((room_id_t)ge->room_id, false);
                        ge->state = ACID_STATE_COOLDOWN;
                        ge->state_timer_sec = ACID_COOLDOWN_SEC;
                        ge->effect_timer_sec = 0.0f;
                    }
                }
                break;

            case ACID_STATE_COOLDOWN:
                ge->state_timer_sec -= dt;
                if (ge->state_timer_sec <= 0.0f) {
                    ge->state = ACID_STATE_IDLE;
                    ge->state_timer_sec = 0.0f;
                    ge->effect_timer_sec = 0.0f;
                }
                break;
        }
    }
}

SYSTEMS_ADAPT_DT(sys_acid_emitter_tick_adapt, sys_acid_emitter_tick_impl)
