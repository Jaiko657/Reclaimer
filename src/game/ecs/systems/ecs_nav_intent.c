#include "game/ecs/ecs_game.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/services/navigation/navigation.h"
#include "engine/world/world_map.h"
#include "engine/world/world_query.h"

#include <math.h>

static facing_t dir_from_axis(float move_x, float move_y, facing_t fallback)
{
    if (move_x == 0.0f && move_y == 0.0f) {
        return fallback;
    }

    if (move_y < 0.0f) {
        if (move_x < 0.0f) return DIR_NORTHWEST;
        if (move_x > 0.0f) return DIR_NORTHEAST;
        return DIR_NORTH;
    }
    if (move_y > 0.0f) {
        if (move_x < 0.0f) return DIR_SOUTHWEST;
        if (move_x > 0.0f) return DIR_SOUTHEAST;
        return DIR_SOUTH;
    }
    if (move_x < 0.0f) return DIR_WEST;
    if (move_x > 0.0f) return DIR_EAST;
    return fallback;
}

static void nav_stop(int idx)
{
    if ((ecs_mask[idx] & CMP_MASK(CMP_VEL)) == 0) return;
    cmp_vel[idx].x = 0.0f;
    cmp_vel[idx].y = 0.0f;
}

static bool nav_reached_goal(int idx, const cmp_nav_intent_t* nav)
{
    const float dx = nav->goal_x - cmp_pos[idx].x;
    const float dy = nav->goal_y - cmp_pos[idx].y;
    return dx * dx + dy * dy <= nav->arrival_radius * nav->arrival_radius;
}

static void nav_rebuild_path(int idx, cmp_nav_intent_t* nav)
{
    float hx = 0.0f;
    float hy = 0.0f;
    if (ecs_mask[idx] & CMP_MASK(CMP_COL)) {
        hx = cmp_col[idx].hx;
        hy = cmp_col[idx].hy;
    }

    nav_query_t query = {
        .start_x = cmp_pos[idx].x,
        .start_y = cmp_pos[idx].y,
        .goal_x = nav->goal_x,
        .goal_y = nav->goal_y,
        .hx = hx,
        .hy = hy,
        .max_nodes = 4096,
        .flags = NAV_FLAG_ALLOW_DIAGONAL,
    };

    nav_result_t result = nav_find_path(&query, &nav->path);
    nav->world_gen = world_map_generation();
    nav->collision_gen = world_collision_generation();
    nav->repath_timer_sec = nav->repath_cooldown_sec;
    nav->stuck_timer_sec = 0.0f;
    nav->last_progress_x = cmp_pos[idx].x;
    nav->last_progress_y = cmp_pos[idx].y;
    nav->waypoint_index = 0;

    if (result == NAV_RESULT_OK) {
        nav->status = NAV_INTENT_ACTIVE;
        return;
    }
    if (result == NAV_RESULT_ALREADY_THERE) {
        nav->status = NAV_INTENT_REACHED;
        return;
    }

    nav->status = NAV_INTENT_FAILED;
    nav->fail_count += 1;
}

void sys_nav_intent_update(float dt)
{
    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        const ComponentMask req = CMP_MASK(CMP_NAV_INTENT) | CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL);
        if ((ecs_mask[idx] & req) != req) continue;

        cmp_nav_intent_t* nav = &cmp_nav_intent[idx];
        if (nav->repath_timer_sec > 0.0f) {
            nav->repath_timer_sec -= dt;
            if (nav->repath_timer_sec < 0.0f) nav->repath_timer_sec = 0.0f;
        }

        if (nav->status == NAV_INTENT_NONE || nav->status == NAV_INTENT_REACHED || nav->status == NAV_INTENT_FAILED) {
            continue;
        }

        if (nav_reached_goal(idx, nav)) {
            nav->status = NAV_INTENT_REACHED;
            nav_stop(idx);
            continue;
        }

        if (nav->status == NAV_INTENT_ACTIVE) {
            const float dx = cmp_pos[idx].x - nav->last_progress_x;
            const float dy = cmp_pos[idx].y - nav->last_progress_y;
            if (dx * dx + dy * dy >= nav->progress_epsilon * nav->progress_epsilon) {
                nav->last_progress_x = cmp_pos[idx].x;
                nav->last_progress_y = cmp_pos[idx].y;
                nav->stuck_timer_sec = 0.0f;
            } else {
                nav->stuck_timer_sec += dt;
            }

            if (nav->world_gen != world_map_generation() || nav->collision_gen != world_collision_generation()) {
                nav->status = NAV_INTENT_PENDING;
            } else if (nav->stuck_timer_sec >= nav->stuck_timeout_sec && nav->repath_timer_sec <= 0.0f) {
                nav->status = NAV_INTENT_PENDING;
            }
        }

        if (nav->status == NAV_INTENT_PENDING) {
            nav_rebuild_path(idx, nav);
        }
    }
}

void sys_nav_follow_path(float dt)
{
    (void)dt;
    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        const ComponentMask req = CMP_MASK(CMP_NAV_INTENT) | CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL);
        if ((ecs_mask[idx] & req) != req) continue;

        cmp_nav_intent_t* nav = &cmp_nav_intent[idx];
        cmp_velocity_t* vel = &cmp_vel[idx];
        if (nav->status != NAV_INTENT_ACTIVE) {
            nav_stop(idx);
            continue;
        }

        while (nav->waypoint_index < nav->path.point_count) {
            nav_point_t waypoint = nav->path.points[nav->waypoint_index];
            const float dx = waypoint.x - cmp_pos[idx].x;
            const float dy = waypoint.y - cmp_pos[idx].y;
            if (dx * dx + dy * dy > nav->arrival_radius * nav->arrival_radius) break;
            nav->waypoint_index++;
        }

        if (nav->waypoint_index >= nav->path.point_count) {
            nav->status = nav_reached_goal(idx, nav) ? NAV_INTENT_REACHED : NAV_INTENT_FAILED;
            nav_stop(idx);
            continue;
        }

        nav_point_t waypoint = nav->path.points[nav->waypoint_index];
        const float dx = waypoint.x - cmp_pos[idx].x;
        const float dy = waypoint.y - cmp_pos[idx].y;
        const float dist2 = dx * dx + dy * dy;
        if (dist2 <= 0.0001f || nav->move_speed <= 0.0f) {
            nav_stop(idx);
            continue;
        }

        const float dist = sqrtf(dist2);
        vel->x = (dx / dist) * nav->move_speed;
        vel->y = (dy / dist) * nav->move_speed;
        vel->facing.rawDir = dir_from_axis(vel->x, vel->y, vel->facing.facingDir);
        vel->facing.facingDir = vel->facing.rawDir;
        vel->facing.candidateDir = vel->facing.rawDir;
        vel->facing.candidateTime = 0.0f;
    }
}

SYSTEMS_ADAPT_DT(sys_nav_intent_update_adapt, sys_nav_intent_update)
SYSTEMS_ADAPT_DT(sys_nav_follow_path_adapt, sys_nav_follow_path)
