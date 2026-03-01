#include "game/ecs/ecs_game.h"

#include <math.h>

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/core/gfx/gfx.h"
#include "engine/services/effects/fx_anim_library.h"
#include "game/ecs/helpers/ecs_player_helpers.h"
#include "game/game_actions.h"
#include "game/game_fx_ids.h"
#include "game/player_tools.h"

static const float EMP_DISABLE_DURATION_SEC = 5.0f;
static const float EMP_FLASH_DURATION_SEC = 0.35f;
static const float EMP_STATIONARY_EPSILON = 2.0f;

static bool emp_player_stationary(int player_idx)
{
    if (player_idx < 0) return false;
    if ((ecs_mask[player_idx] & CMP_MASK(CMP_VEL)) == 0) return true;

    const float vx = cmp_vel[player_idx].x;
    const float vy = cmp_vel[player_idx].y;
    return (vx * vx + vy * vy) <= (EMP_STATIONARY_EPSILON * EMP_STATIONARY_EPSILON);
}

static void emp_apply_pulse_at(float x, float y, float radius)
{
    const float radius2 = radius * radius;
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & (CMP_MASK(CMP_EMPABLE) | CMP_MASK(CMP_POS)))
            != (CMP_MASK(CMP_EMPABLE) | CMP_MASK(CMP_POS))) {
            continue;
        }

        const float dx = cmp_pos[i].x - x;
        const float dy = cmp_pos[i].y - y;
        if ((dx * dx + dy * dy) > radius2) continue;

        if (cmp_empable[i].disabled_timer < EMP_DISABLE_DURATION_SEC) {
            cmp_empable[i].disabled_timer = EMP_DISABLE_DURATION_SEC;
        }
        if (cmp_empable[i].flash_timer < EMP_FLASH_DURATION_SEC) {
            cmp_empable[i].flash_timer = EMP_FLASH_DURATION_SEC;
        }
        (void)fx_anim_library_spawn(GAME_FX_EMP_PULSE,
                                    (gfx_vec2){ cmp_pos[i].x, cmp_pos[i].y });
    }
}

static void sys_emp_tool_impl(float dt, const input_t* in)
{
    player_tools_emp_tick(dt);

    ecs_entity_t player = ecs_find_player();
    int player_idx = ent_index_checked(player);
    if (player_idx < 0 || (ecs_mask[player_idx] & CMP_MASK(CMP_POS)) == 0) {
        player_tools_emp_cancel_hold();
        return;
    }

    if (!player_tools_is_selected(PLAYER_TOOL_EMP)) {
        player_tools_emp_cancel_hold();
        return;
    }

    const bool holding_use = in && input_down(in, ACT_TOOL_USE);
    const bool stationary = emp_player_stationary(player_idx);

    if (!holding_use) {
        if (player_tools_emp_is_holding()) {
            float radius = 0.0f;
            if (stationary && player_tools_emp_release(&radius)) {
                emp_apply_pulse_at(cmp_pos[player_idx].x, cmp_pos[player_idx].y, radius);
            } else {
                player_tools_emp_cancel_hold();
            }
        }
        return;
    }

    if (!stationary) {
        player_tools_emp_cancel_hold();
        return;
    }

    if (!player_tools_emp_is_holding()) {
        if (!player_tools_emp_can_begin_hold()) return;
        player_tools_emp_begin_hold();
    }

    player_tools_emp_update_hold(dt);
}

static void sys_empable_tick_impl(float dt)
{
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_EMPABLE)) == 0) continue;

        cmp_empable_t* emp = &cmp_empable[i];
        if (emp->disabled_timer > 0.0f) {
            emp->disabled_timer -= dt;
            if (emp->disabled_timer < 0.0f) emp->disabled_timer = 0.0f;

            if ((ecs_mask[i] & CMP_MASK(CMP_VEL)) != 0) {
                cmp_vel[i].x = 0.0f;
                cmp_vel[i].y = 0.0f;
            }
            if ((ecs_mask[i] & CMP_MASK(CMP_NAV_INTENT)) != 0) {
                cmp_nav_intent_clear(handle_from_index(i));
            }
        }

        if (emp->flash_timer > 0.0f) {
            emp->flash_timer -= dt;
            if (emp->flash_timer < 0.0f) emp->flash_timer = 0.0f;
        }

        if ((ecs_mask[i] & CMP_MASK(CMP_SPR)) != 0) {
            if (emp->disabled_timer > 0.0f || emp->flash_timer > 0.0f) {
                float t = emp->flash_timer / EMP_FLASH_DURATION_SEC;
                if (t < 0.0f) t = 0.0f;
                if (t > 1.0f) t = 1.0f;
                cmp_spr[i].fx.highlighted = true;
                cmp_spr[i].fx.front = true;
                cmp_spr[i].fx.highlight_thickness = 2;
                cmp_spr[i].fx.highlight_color = GFX_COLOR(90, 200, 255,
                                                          (int)(70.0f + (120.0f * t)));
            } else {
                cmp_spr[i].fx.highlighted = false;
                cmp_spr[i].fx.front = false;
                cmp_spr[i].fx.highlight_thickness = 1;
                cmp_spr[i].fx.highlight_color = cmp_spr[i].fx.highlight_base_color;
            }
        }
    }
}

SYSTEMS_ADAPT_BOTH(sys_emp_tool_adapt, sys_emp_tool_impl)
SYSTEMS_ADAPT_DT(sys_empable_tick_adapt, sys_empable_tick_impl)
