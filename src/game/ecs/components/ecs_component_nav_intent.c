#include "game/ecs/ecs_game.h"

#include "engine/world/world_query.h"

#include <math.h>

ecs_component_t CMP_NAV_INTENT;
cmp_nav_intent_t cmp_nav_intent[ECS_MAX_ENTITIES];

static void ecs_nav_intent_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_nav_intent[idx] = (cmp_nav_intent_t){0};
}

void ecs_component_nav_intent_register(void)
{
    CMP_NAV_INTENT = ecs_component_register("NAV_INTENT");
    ecs_register_component_destroy_hook(CMP_NAV_INTENT, ecs_nav_intent_on_destroy);
}

void cmp_add_nav_intent(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    cmp_nav_intent[idx] = (cmp_nav_intent_t){
        .arrival_radius = 6.0f,
        .repath_cooldown_sec = 0.2f,
        .stuck_timeout_sec = 1.75f,
        .progress_epsilon = 3.0f,
        .status = NAV_INTENT_NONE,
        .world_gen = 0,
        .collision_gen = 0,
        .nav_room_id = -1,
        .nav_exit_room_id = -1,
    };
    nav_path_reset(&cmp_nav_intent[idx].path);
    ecs_mask[idx] |= CMP_MASK(CMP_NAV_INTENT);
}

void cmp_nav_intent_clear(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAV_INTENT)) == 0) return;

    cmp_nav_intent_t* nav = &cmp_nav_intent[idx];
    nav->goal_x = cmp_pos[idx].x;
    nav->goal_y = cmp_pos[idx].y;
    nav->waypoint_index = 0;
    nav->fail_count = 0;
    nav->repath_timer_sec = 0.0f;
    nav->stuck_timer_sec = 0.0f;
    nav->last_progress_x = cmp_pos[idx].x;
    nav->last_progress_y = cmp_pos[idx].y;
    nav->status = NAV_INTENT_NONE;
    nav->nav_room_id = -1;
    nav->nav_exit_room_id = -1;
    nav_path_reset(&nav->path);
}

bool cmp_nav_intent_set_goal_world(ecs_entity_t e, float goal_x, float goal_y, float move_speed, float arrival_radius)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return false;
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAV_INTENT)) == 0) {
        cmp_add_nav_intent(e);
    }

    cmp_nav_intent_t* nav = &cmp_nav_intent[idx];
    float threshold = (float)world_subtile_size();
    if (threshold <= 0.0f) threshold = 8.0f;
    if (arrival_radius > threshold) threshold = arrival_radius;

    const float dx = goal_x - nav->goal_x;
    const float dy = goal_y - nav->goal_y;
    const bool changed = (nav->status == NAV_INTENT_NONE)
        || (nav->status == NAV_INTENT_FAILED)
        || (nav->status == NAV_INTENT_REACHED)
        || (dx * dx + dy * dy > threshold * threshold)
        || fabsf(nav->move_speed - move_speed) > 0.01f
        || fabsf(nav->arrival_radius - arrival_radius) > 0.01f;

    nav->move_speed = move_speed;
    nav->arrival_radius = arrival_radius > 0.0f ? arrival_radius : nav->arrival_radius;
    if (!changed) return false;

    nav->goal_x = goal_x;
    nav->goal_y = goal_y;
    nav->waypoint_index = 0;
    nav->fail_count = 0;
    nav->repath_timer_sec = 0.0f;
    nav->stuck_timer_sec = 0.0f;
    nav->last_progress_x = cmp_pos[idx].x;
    nav->last_progress_y = cmp_pos[idx].y;
    nav->nav_room_id = -1;
    nav->nav_exit_room_id = -1;
    nav->status = NAV_INTENT_PENDING;
    nav_path_reset(&nav->path);
    return true;
}
