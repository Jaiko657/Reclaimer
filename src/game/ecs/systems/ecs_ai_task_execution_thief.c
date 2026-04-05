#include "game/ecs/ecs_game.h"
#include "game/ecs/systems/ecs_ai_task_internal.h"
#include "game/services/navigation/location_point.h"
#include "game/ai/ai_debug.h"
#include "game/game_fx_ids.h"

#include "engine/ecs/core/ecs_core.h"
#include "engine/prefab/loading/pf_loading.h"
#include "engine/services/effects/effects.h"
#include "engine/services/effects/fx_anim_library.h"
#include "engine/services/room_graph/room_graph.h"
#include "engine/world/world_areas.h"

#include <math.h>

static void ai_thief_patrol_tick(int idx, ecs_entity_t e, role_global_t* global,
                                 const cmp_ai_patrol_t* patrol, float dt)
{
    /* Reuse the shared patrol executor */
    ai_task_patrol_tick(idx, e, global, patrol, dt);
}

static void ai_thief_go_to_noise_tick(int idx, ecs_entity_t e, ai_task_go_to_noise_t* task, float dt)
{
    (void)dt;

    if (!task->arrived) {
        cmp_nav_plan_set_goal_with_rule(e, task->source_loc, NAV_GOAL_REACHABLE_NEAR_POINT);

        float dx = task->source_loc.x - cmp_pos[idx].x;
        float dy = task->source_loc.y - cmp_pos[idx].y;
        float dist = sqrtf(dx * dx + dy * dy);

        if (dist < 20.0f) {
            task->arrived = true;
        }
    }
}

static void ai_thief_investigate_noise_tick(int idx, ecs_entity_t e, ai_task_investigate_noise_t* task, float dt)
{
    (void)idx;

    /* Stop moving during investigation */
    cmp_nav_plan_clear(e);
    cmp_nav_intent_clear(e);

    task->investigation_timer += dt;
    if (task->investigation_timer >= task->investigation_duration_sec) {
        task->investigation_done = true;
    }
}

static void ai_thief_spot_tardas_tick(int idx, ecs_entity_t e, ai_task_spot_tardas_t* task, float dt)
{
    (void)idx;

    /* Stop moving during spot */
    cmp_nav_plan_clear(e);
    cmp_nav_intent_clear(e);

    if (task->spot_timer <= 0.0f) {
        (void)fx_anim_library_spawn(GAME_FX_ALERT, (gfx_vec2){ cmp_pos[idx].x, cmp_pos[idx].y });
    }

    /* Flash red effect */
    task->flash_phase += dt * 5.0f;
    if (task->flash_phase >= 1.0f) {
        task->flash_phase = 0.0f;
    }
    task->flashing_on = task->flash_phase < 0.5f;

    task->spot_timer += dt;
    if (task->spot_timer >= task->spot_duration_sec) {
        task->spot_done = true;
    }
}

static void ai_thief_approach_tardas_tick(int idx, ecs_entity_t e, ai_task_approach_tardas_t* task, float dt)
{
    (void)dt;

    if (!task->can_steal) {
        int tardas_idx = ent_index_checked(task->tardas);
        if (tardas_idx >= 0 && ecs_alive_idx(tardas_idx)) {
            task->target_loc = location_point_from_world(cmp_pos[tardas_idx].x, cmp_pos[tardas_idx].y);
        }

        cmp_nav_plan_set_goal_with_rule(e, task->target_loc, NAV_GOAL_REACHABLE_NEAR_POINT);

        float dx = task->target_loc.x - cmp_pos[idx].x;
        float dy = task->target_loc.y - cmp_pos[idx].y;
        float dist = sqrtf(dx * dx + dy * dy);

        if (dist <= task->approach_distance) {
            task->can_steal = true;
            cmp_nav_plan_clear(e);
            cmp_nav_intent_clear(e);
        }
    }
}

static void ai_thief_steal_tick(int idx, ecs_entity_t e, ai_task_steal_t* task, float dt)
{
    /* Stop moving during steal */
    cmp_nav_plan_clear(e);
    cmp_nav_intent_clear(e);

    if (!task->steal_shake_started) {
        task->steal_shake_started = true;
        fx_entity_shake_start(task->tardas, task->steal_shake_duration_sec,
                              task->shake_amplitude_px, task->shake_frequency_hz);
    }

    task->steal_timer += dt;

    if (task->steal_timer >= task->steal_shake_duration_sec && !task->steal_complete) {
        /* Steal animation done, transfer resources */
        if ((ecs_mask[idx] & CMP_MASK(CMP_STORAGE)) != 0) {
            int tardas_idx = ent_index_checked(task->tardas);
            if (tardas_idx >= 0 && ecs_alive_idx(tardas_idx) &&
                (ecs_mask[tardas_idx] & CMP_MASK(CMP_STORAGE)) != 0) {
                /* Try to steal a resource from the TARDAS */
                cmp_storage_t* tardas_storage = &cmp_storage[tardas_idx];
                cmp_storage_t* thief_storage = &cmp_storage[idx];

                /* Find first available resource type in TARDAS */
                for (int rt = 0; rt < RESOURCE_TYPE_COUNT; rt++) {
                    if (tardas_storage->counts[rt] > 0) {
                        tardas_storage->counts[rt]--;
                        if (thief_storage->counts[rt] < thief_storage->capacity) {
                            thief_storage->counts[rt]++;
                        }
                        break;
                    }
                }

                AI_LOG(AI_LOG_ACTION, "[%d] thief stole a resource from TARDAS", idx);
            }
        }

        task->steal_complete = true;
        task->runaway_ready = true;
    }
}

static void thief_drop_and_decrease_resources(int idx)
{
    if ((ecs_mask[idx] & CMP_MASK(CMP_STORAGE)) == 0) return;

    cmp_storage_t* thief_storage = &cmp_storage[idx];
    float spawn_x = cmp_pos[idx].x;
    float spawn_y = cmp_pos[idx].y;
    int dropped_total = 0;

    static const char* k_resource_prefab_paths[RESOURCE_TYPE_COUNT] = {
        [RESOURCE_TYPE_FERUS]     = "assets/prefabs/material_ferus.ent",
        [RESOURCE_TYPE_NON_FERUS] = "assets/prefabs/material_nonferus.ent",
        [RESOURCE_TYPE_PLASTIC]   = "assets/prefabs/material_plastic.ent",
        [RESOURCE_TYPE_GLASS]     = "assets/prefabs/material_glass.ent",
        [RESOURCE_TYPE_BIO]       = "assets/prefabs/material_bio.ent",
    };
    for (int rt = 0; rt < RESOURCE_TYPE_COUNT; ++rt) {
        const char* prefab_path = k_resource_prefab_paths[rt];

        while (thief_storage->counts[rt] > 0) {
            /* Spawn and decrease in the same loop so inventory always tracks drops. */
            if (prefab_path) {
                ecs_entity_t spawned = pf_spawn_entity_from_path(prefab_path, NULL);
                int spawned_idx = ent_index_checked(spawned);
                if (spawned_idx >= 0) {
                    int ring = dropped_total % 8;
                    float ox = (float)((ring % 4) - 1) * 8.0f;
                    float oy = (float)((ring / 4) - 0) * 8.0f;
                    cmp_add_position(spawned, spawn_x + ox, spawn_y + oy);
                }
            }

            thief_storage->counts[rt]--;
            dropped_total++;
        }
    }

    AI_LOG(AI_LOG_ACTION, "[%d] thief dropped %d stolen resources at hideout", idx, dropped_total);
}

static void ai_thief_runaway_tick(int idx, ecs_entity_t e, ai_task_runaway_t* task, float dt)
{
    (void)dt;

    float dx = task->hideout.x - cmp_pos[idx].x;
    float dy = task->hideout.y - cmp_pos[idx].y;
    float dist = sqrtf(dx * dx + dy * dy);
    location_point_t curr_loc = location_point_from_world(cmp_pos[idx].x, cmp_pos[idx].y);
    int curr_room = curr_loc.has_position ? (int)location_area_room_for_graph(&curr_loc.area) : ROOM_ID_INVALID;
    bool in_hideout_room = (task->dead_end_room_id < 0) || (curr_room == task->dead_end_room_id);

    if (!in_hideout_room || dist > task->runaway_distance_threshold) {
        cmp_nav_plan_set_goal_with_rule(e, task->hideout, NAV_GOAL_REACHABLE_NEAR_POINT);
        return;
    }

    task->distance_threshold_met = true;

    if (!task->resources_dropped) {
        thief_drop_and_decrease_resources(idx);
        task->resources_dropped = true;
    }

    task->runaway_complete = true;
    cmp_nav_plan_clear(e);
    cmp_nav_intent_clear(e);
}

static void ai_thief_hideout_wait_tick(int idx, ecs_entity_t e, ai_task_thief_hideout_wait_t* task, float dt)
{
    (void)idx;

    cmp_nav_plan_clear(e);
    cmp_nav_intent_clear(e);

    task->wait_timer += dt;
    if (task->wait_timer >= task->wait_duration_sec) {
        task->wait_done = true;
    }
}

void ai_task_execution_thief_tick(int idx, float dt)
{
    ecs_entity_t e = handle_from_index(idx);
    cmp_ai_task_t* task = &cmp_ai_task[idx];
    cmp_role_t* role = &cmp_role[idx];

    if ((ecs_mask[idx] & CMP_MASK(CMP_AI_PATROL)) == 0) {
        return;
    }

    const cmp_ai_patrol_t* patrol = &cmp_ai_patrol[idx];

    switch (task->type) {
        case AI_TASK_THIEF_PATROL:
            ai_thief_patrol_tick(idx, e, &role->global, patrol, dt);
            break;

        case AI_TASK_GO_TO_NOISE:
            ai_thief_go_to_noise_tick(idx, e, &task->go_to_noise, dt);
            break;

        case AI_TASK_INVESTIGATE_NOISE:
            ai_thief_investigate_noise_tick(idx, e, &task->investigate_noise, dt);
            break;

        case AI_TASK_SPOT_TARDAS:
            ai_thief_spot_tardas_tick(idx, e, &task->spot_tardas, dt);
            break;

        case AI_TASK_APPROACH_TARDAS:
            ai_thief_approach_tardas_tick(idx, e, &task->approach_tardas, dt);
            break;

        case AI_TASK_STEAL:
            ai_thief_steal_tick(idx, e, &task->steal, dt);
            break;

        case AI_TASK_RUNAWAY:
            ai_thief_runaway_tick(idx, e, &task->runaway, dt);
            break;
        case AI_TASK_THIEF_HIDEOUT_WAIT:
            ai_thief_hideout_wait_tick(idx, e, &task->thief_hideout_wait, dt);
            break;

        default:
            break;
    }
}
