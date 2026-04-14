#include "game/ecs/ecs_game.h"
#include "game/ecs/helpers/ecs_player_helpers.h"
#include "game/game_actions.h"
#include "engine/core/input/input.h"
#include "engine/services/effects/effects.h"
#include "engine/services/effects/fx_anim_library.h"

#include <math.h>
#include <stdio.h>

#define REPAIR_DURATION_S 5.0f
#define SPARK_INTERVAL_S  5.0f
#define GREEN_FLASH_S     0.5f
#define REPAIR_RANGE      32.0f

static float g_pulse_time = 0.0f;

void sys_repairable_objective_adapt(float dt, const input_t* in)
{
    g_pulse_time += dt;

    ecs_entity_t player = ecs_find_player();
    int player_idx = ent_index_checked(player);
    bool have_player = (player_idx >= 0);
    float px = have_player ? cmp_pos[player_idx].x : 0.0f;
    float py = have_player ? cmp_pos[player_idx].y : 0.0f;

    bool holding_e = in && input_down(in, ACT_INTERACT);

    int target_idx = -1;
    float best_dist_sq = (REPAIR_RANGE * REPAIR_RANGE) + 1.0f;

    if (have_player && holding_e) {
        for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
            if ((ecs_mask[i] & CMP_MASK(CMP_REPAIRABLE_OBJECTIVE)) == 0) continue;
            if (cmp_repairable_objective[i].fixed) continue;
            float dx = cmp_pos[i].x - px;
            float dy = cmp_pos[i].y - py;
            float d2 = dx * dx + dy * dy;
            if (d2 > REPAIR_RANGE * REPAIR_RANGE) continue;
            if (d2 < best_dist_sq) {
                best_dist_sq = d2;
                target_idx = i;
            }
        }
    }

    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if ((ecs_mask[i] & CMP_MASK(CMP_REPAIRABLE_OBJECTIVE)) == 0) continue;
        cmp_repairable_objective_t* obj = &cmp_repairable_objective[i];

        if (!obj->fixed) {
            obj->targeted_this_frame = (i == target_idx);

            if (obj->targeted_this_frame) {
                obj->repair_progress += dt;
            } else {
                obj->repair_progress = 0.0f;
            }

            if (obj->repair_progress >= REPAIR_DURATION_S) {
                obj->fixed = true;
                obj->repair_progress = 0.0f;
                obj->green_flash_timer = GREEN_FLASH_S;
                if ((ecs_mask[i] & CMP_MASK(CMP_SPR)) != 0) {
                    cmp_spr[i].src.y = 32.0f;
                }
                if ((ecs_mask[i] & CMP_MASK(CMP_BILLBOARD)) != 0) {
                    cmp_billboard[i].state = BILLBOARD_INACTIVE;
                }
                continue;
            }

            obj->spark_timer -= dt;
            if (obj->spark_timer <= 0.0f) {
                if ((ecs_mask[i] & CMP_MASK(CMP_POS)) != 0) {
                    fx_anim_library_spawn("emp_static", (gfx_vec2){ cmp_pos[i].x, cmp_pos[i].y });
                }
                obj->spark_timer = SPARK_INTERVAL_S;
            }

            if ((ecs_mask[i] & CMP_MASK(CMP_SPR)) != 0) {
                float pulse = 0.5f + 0.5f * sinf(g_pulse_time * 4.0f);
                cmp_spr[i].fx.highlighted = true;
                cmp_spr[i].fx.highlight_color = (gfx_color){ 1.0f, 0.15f + 0.25f * pulse, 0.15f, 1.0f };
            }

            if ((ecs_mask[i] & CMP_MASK(CMP_BILLBOARD)) != 0) {
                if (obj->targeted_this_frame) {
                    snprintf(cmp_billboard[i].text, sizeof(cmp_billboard[i].text),
                             "Repairing %s... %.1fs", obj->objective_name,
                             REPAIR_DURATION_S - obj->repair_progress);
                    cmp_billboard[i].state = BILLBOARD_ACTIVE;
                } else {
                    snprintf(cmp_billboard[i].text, sizeof(cmp_billboard[i].text),
                             "Hold E to repair %s", obj->objective_name);
                }
            }
        } else {
            if (obj->green_flash_timer > 0.0f) {
                obj->green_flash_timer -= dt;
                if (obj->green_flash_timer < 0.0f) obj->green_flash_timer = 0.0f;
                if ((ecs_mask[i] & CMP_MASK(CMP_SPR)) != 0) {
                    float a = obj->green_flash_timer / GREEN_FLASH_S;
                    cmp_spr[i].fx.highlighted = true;
                    cmp_spr[i].fx.highlight_color = (gfx_color){ 0.2f, 1.0f, 0.2f, a };
                }
            } else if ((ecs_mask[i] & CMP_MASK(CMP_SPR)) != 0) {
                cmp_spr[i].fx.highlighted = false;
            }
            if ((ecs_mask[i] & CMP_MASK(CMP_BILLBOARD)) != 0) {
                cmp_billboard[i].state = BILLBOARD_INACTIVE;
            }
        }
    }
}
