#include "game/ecs/ecs_game.h"
#include "game/ecs/systems/ecs_ai_task_internal.h"
#include "game/services/navigation/location_point.h"
#include "game/game_fx_ids.h"

#include "engine/ecs/core/ecs_core.h"
#include "engine/services/effects/fx_anim_library.h"
#include "engine/world/world_areas.h"

#include <math.h>

#define MECH_ARRIVAL_RADIUS_PX       30.0f
#define MECH_SEARCH_ROOM_INSET       24.0f
#define MECH_SEARCH_NAV_FAIL_GIVE_UP 10
#define MECH_ENGAGE_STOP_RANGE_PX    32.0f
#define MECH_ENGAGE_START_PAUSE_SEC   0.3f
#define MECH_ENGAGE_SPOTTED_FX_SEC   0.45f
#define MECH_ENGAGE_SPOTTED_PULSE_HZ 7.0f
#define MECH_SLEEP_PULSE_HZ          2.2f

static void mech_apply_engage_spotted_fx(int idx, ai_task_mech_engaging_t* task, float dt)
{
    if (!task) return;

    if (!task->spotted_fx_played) {
        task->spotted_fx_played = true;
        task->engage_start_pause_sec = MECH_ENGAGE_START_PAUSE_SEC;
        task->spotted_fx_timer_sec = 0.0f;

        if ((ecs_mask[idx] & CMP_MASK(CMP_POS)) != 0) {
            (void)fx_anim_library_spawn(GAME_FX_ALERT, (gfx_vec2){ cmp_pos[idx].x, cmp_pos[idx].y });
        }
    } else {
        task->spotted_fx_timer_sec += dt;
    }

    if ((ecs_mask[idx] & CMP_MASK(CMP_SPR)) == 0) return;

    const float t = task->spotted_fx_timer_sec / MECH_ENGAGE_SPOTTED_FX_SEC;
    if (t >= 1.0f) {
        cmp_spr[idx].fx.highlighted = false;
        cmp_spr[idx].fx.front = false;
        cmp_spr[idx].fx.highlight_thickness = 1;
        cmp_spr[idx].fx.highlight_color = cmp_spr[idx].fx.highlight_base_color;
        return;
    }

    const float wave = 0.5f + 0.5f * sinf(task->spotted_fx_timer_sec * 2.0f * 3.14159265358979323846f * MECH_ENGAGE_SPOTTED_PULSE_HZ);
    const float fade = 1.0f - t;
    const int alpha = (int)(70.0f + 150.0f * wave * fade);

    cmp_spr[idx].fx.highlighted = true;
    cmp_spr[idx].fx.front = true;
    cmp_spr[idx].fx.highlight_thickness = 2 + (int)(wave * 2.0f);
    cmp_spr[idx].fx.highlight_color = GFX_COLOR(255, 64, 64, alpha);
}

static void mech_clear_engage_fx(int idx)
{
    if ((ecs_mask[idx] & CMP_MASK(CMP_SPR)) == 0) return;

    cmp_spr[idx].fx.highlighted = false;
    cmp_spr[idx].fx.front = false;
    cmp_spr[idx].fx.highlight_thickness = 1;
    cmp_spr[idx].fx.highlight_color = cmp_spr[idx].fx.highlight_base_color;
}

static void mech_stop(ecs_entity_t e, int idx)
{
    cmp_nav_plan_clear(e);
    cmp_nav_intent_clear(e);
    if ((ecs_mask[idx] & CMP_MASK(CMP_VEL)) != 0) {
        cmp_vel[idx].x = 0.0f;
        cmp_vel[idx].y = 0.0f;
    }
}

/* Snap smoothed facing so nav_intent hysteresis does not leave a stale direction. */
static void mech_snap_facing_south(int idx)
{
    if ((ecs_mask[idx] & CMP_MASK(CMP_VEL)) == 0) return;
    cmp_vel[idx].facing.rawDir = DIR_SOUTH;
    cmp_vel[idx].facing.facingDir = DIR_SOUTH;
    cmp_vel[idx].facing.candidateDir = DIR_SOUTH;
    cmp_vel[idx].facing.candidateTime = 0.0f;
}

static void ai_mech_sleep_tick(int idx, ecs_entity_t e, ai_task_mech_sleep_t* sleep, float dt)
{
    mech_stop(e, idx);
    mech_clear_engage_fx(idx);

    if ((ecs_mask[idx] & CMP_MASK(CMP_PHYS_BODY)) != 0) {
        cmp_phys_body[idx].type = PHYS_STATIC;
    }

    sleep->pulse_phase_sec += dt;

    if ((ecs_mask[idx] & CMP_MASK(CMP_SPR)) == 0) return;

    const float wave = 0.5f + 0.5f * sinf(
        sleep->pulse_phase_sec * 2.0f * 3.14159265358979323846f * MECH_SLEEP_PULSE_HZ);
    const int alpha = (int)(120.0f + 105.0f * wave);
    cmp_spr[idx].fx.highlighted = true;
    cmp_spr[idx].fx.front = true;
    cmp_spr[idx].fx.highlight_thickness = 2 + (int)(wave * 2.0f);
    cmp_spr[idx].fx.highlight_color = GFX_COLOR(255, 220, 40, alpha);
}

static void ai_mech_return_home_tick(int idx, ecs_entity_t e,
                                     ai_task_mech_return_home_t* task)
{
    mech_clear_engage_fx(idx);

    if (task->arrived_home) {
        mech_stop(e, idx);
        return;
    }

    if (!location_point_strategic_valid(&task->home)) {
        mech_stop(e, idx);
        return;
    }

    cmp_nav_plan_set_goal_with_rule(e, task->home, NAV_GOAL_EXACT_POINT);

    float rx = 0.0f, ry = 0.0f;
    if (!location_point_resolve_for_nav(&task->home, &rx, &ry)) return;

    float dx = rx - cmp_pos[idx].x;
    float dy = ry - cmp_pos[idx].y;
    /* Same epsilon as ai_mech_search_report_tick / nav goal reach: on the point, not a wide radius. */
    if (dx * dx + dy * dy <= 1.0f) {
        mech_snap_facing_south(idx);
        task->arrived_home = true;
        mech_stop(e, idx);
    }
}

static void ai_mech_go_to_report_tick(int idx, ecs_entity_t e,
                                       ai_task_mech_go_to_report_t* task)
{
    mech_clear_engage_fx(idx);

    if (task->arrived) {
        mech_stop(e, idx);
        return;
    }

    if (!location_point_strategic_valid(&task->report_loc)) {
        mech_stop(e, idx);
        return;
    }

    cmp_nav_plan_set_goal_with_rule(e, task->report_loc, NAV_GOAL_REACHABLE_NEAR_POINT);

    float rx = 0.0f, ry = 0.0f;
    if (!location_point_resolve_for_nav(&task->report_loc, &rx, &ry)) return;

    float dx = rx - cmp_pos[idx].x;
    float dy = ry - cmp_pos[idx].y;
    if (dx * dx + dy * dy < MECH_ARRIVAL_RADIUS_PX * MECH_ARRIVAL_RADIUS_PX) {
        task->arrived = true;
        mech_stop(e, idx);
    }
}

static void ai_mech_search_report_tick(int idx, ecs_entity_t e,
                                        ai_role_global_t* global,
                                        ai_task_mech_search_report_t* task,
                                        float dt)
{
    mech_clear_engage_fx(idx);

    task->search_timer += dt;
    if (task->search_timer >= task->search_duration_sec) {
        task->search_done = true;
        mech_stop(e, idx);
        return;
    }

    cmp_nav_intent_t* nav = &cmp_nav_intent[idx];
    room_id_t room = (room_id_t)task->search_room;

    if (task->search_active && nav->status == NAV_INTENT_FAILED) {
        if (nav->fail_count >= MECH_SEARCH_NAV_FAIL_GIVE_UP) {
            task->search_active = false;
            mech_stop(e, idx);
        } else {
            nav->status = NAV_INTENT_PENDING;
            nav_path_reset(&nav->path);
        }
        return;
    }

    if (task->search_active) {
        float dx = task->search_x - cmp_pos[idx].x;
        float dy = task->search_y - cmp_pos[idx].y;
        if (dx * dx + dy * dy <= 1.0f) {
            task->search_active = false;
            mech_stop(e, idx);
            return;
        }
        nav->stuck_timeout_sec   = 3.5f;
        nav->repath_cooldown_sec = 0.4f;
        cmp_nav_plan_set_goal_with_rule(
            e,
            location_point_room(room, task->search_x, task->search_y),
            NAV_GOAL_REACHABLE_NEAR_POINT);
        return;
    }

    float sx = 0.0f, sy = 0.0f;
    if (!world_areas_room_random_point(room, &global->rng_state, MECH_SEARCH_ROOM_INSET, &sx, &sy)) {
        mech_stop(e, idx);
        return;
    }

    task->search_x = sx;
    task->search_y = sy;
    task->search_active = true;
    nav->stuck_timeout_sec   = 3.5f;
    nav->repath_cooldown_sec = 0.4f;
    cmp_nav_plan_set_goal_with_rule(
        e,
        location_point_room(room, task->search_x, task->search_y),
        NAV_GOAL_REACHABLE_NEAR_POINT);
}

static void ai_mech_engaging_tick(int idx, ecs_entity_t e,
                                   ai_task_mech_engaging_t* task,
                                   float dt)
{
    const cmp_ai_facts_t* facts = &cmp_ai_facts[idx];

    mech_apply_engage_spotted_fx(idx, task, dt);

    if (task->engage_start_pause_sec > 0.0f) {
        task->engage_start_pause_sec -= dt;
        if (task->engage_start_pause_sec < 0.0f) task->engage_start_pause_sec = 0.0f;
        mech_stop(e, idx);
        return;
    }

    if (facts->sight.visible_now && facts->sight.visible_target_loc.has_position) {
        task->target_loc = facts->sight.visible_target_loc;
        task->lost_track = false;

        float rx = 0.0f, ry = 0.0f;
        if (location_point_resolve_for_nav(&task->target_loc, &rx, &ry)) {
            float dx = rx - cmp_pos[idx].x;
            float dy = ry - cmp_pos[idx].y;
            float stop_sq = MECH_ENGAGE_STOP_RANGE_PX * MECH_ENGAGE_STOP_RANGE_PX;
            if (dx * dx + dy * dy <= stop_sq) {
                mech_stop(e, idx);
            } else {
                cmp_nav_plan_set_goal_with_rule(e, task->target_loc, NAV_GOAL_REACHABLE_NEAR_POINT);
            }
        } else {
            cmp_nav_plan_set_goal_with_rule(e, task->target_loc, NAV_GOAL_REACHABLE_NEAR_POINT);
        }
        return;
    }

    /* Player not visible — go to last seen location. */
    if (facts->sight.has_last_seen &&
        location_point_strategic_valid(&facts->sight.last_seen_loc)) {

        float rx = 0.0f, ry = 0.0f;
        if (!location_point_resolve_for_nav(&facts->sight.last_seen_loc, &rx, &ry)) {
            task->lost_track = true;
            mech_stop(e, idx);
            return;
        }

        float dx = rx - cmp_pos[idx].x;
        float dy = ry - cmp_pos[idx].y;
        if (dx * dx + dy * dy < MECH_ARRIVAL_RADIUS_PX * MECH_ARRIVAL_RADIUS_PX) {
            task->lost_track = true;
            mech_stop(e, idx);
        } else {
            cmp_nav_plan_set_goal_with_rule(
                e, facts->sight.last_seen_loc, NAV_GOAL_REACHABLE_NEAR_POINT);
        }
        return;
    }

    /* No last seen info — give up immediately. */
    task->lost_track = true;
    mech_stop(e, idx);
}

void ai_task_execution_mech_tick(int idx, float dt)
{
    ecs_entity_t e = handle_from_index(idx);
    cmp_ai_task_t* task = &cmp_ai_task[idx];
    ai_role_global_t* global = &cmp_ai_role[idx].global;

    switch (task->type) {
        case AI_TASK_MECH_SLEEP:
            ai_mech_sleep_tick(idx, e, &task->mech_sleep, dt);
            break;
        case AI_TASK_MECH_GO_TO_REPORT:
            ai_mech_go_to_report_tick(idx, e, &task->mech_go_to_report);
            break;
        case AI_TASK_MECH_SEARCH_REPORT:
            ai_mech_search_report_tick(idx, e, global, &task->mech_search_report, dt);
            break;
        case AI_TASK_MECH_ENGAGING:
            ai_mech_engaging_tick(idx, e, &task->mech_engaging, dt);
            break;
        case AI_TASK_MECH_RETURN_HOME:
            ai_mech_return_home_tick(idx, e, &task->mech_return_home);
            break;
        default:
            mech_stop(e, idx);
            mech_clear_engage_fx(idx);
            break;
    }
}
