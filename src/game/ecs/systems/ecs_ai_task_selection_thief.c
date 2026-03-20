#include "game/ecs/ecs_game.h"
#include "game/ecs/systems/ecs_ai_task_internal.h"
#include "game/services/navigation/location_point.h"
#include "game/ai/task_selection_debug.h"

#include "engine/ecs/core/ecs_core.h"
#include "engine/world/world_areas.h"
#include "engine/services/room_graph/room_graph.h"

static void ai_init_home_if_needed(int idx, ai_role_global_t* global)
{
    if (global->home_initialized) return;
    global->home = location_point_from_world(cmp_pos[idx].x, cmp_pos[idx].y);
    global->home_initialized = true;
}

static bool thief_visible_target_is_tardas(const cmp_ai_facts_t* facts, ecs_entity_t* out_tardas)
{
    if (!facts->sight.visible_now) return false;
    int ti = ent_index_checked(facts->sight.visible_target);
    if (ti < 0 || !ecs_alive_idx(ti)) return false;
    if ((ecs_mask[ti] & CMP_MASK(CMP_TARDAS)) == 0) return false;
    *out_tardas = facts->sight.visible_target;
    return true;
}

static bool thief_room_is_dead_end(int room_id)
{
    if (room_id < 0) return false;

    area_room_meta_t meta = {0};
    return world_areas_room_meta((room_id_t)room_id, &meta) &&
           meta.has_authored_meta &&
           meta.type == AREA_ROOM_TYPE_DEADEND;
}

typedef struct {
    int exclude_room_id;
} thief_dead_end_predicate_ctx_t;

static bool thief_dead_end_predicate_excluding_room(int room_id, void* user)
{
    thief_dead_end_predicate_ctx_t* ctx = (thief_dead_end_predicate_ctx_t*)user;
    if (ctx && room_id == ctx->exclude_room_id) return false;
    return thief_room_is_dead_end(room_id);
}

static void thief_clear_steal_mission(ai_role_thief_transient_t* tr)
{
    tr->steal_mission_active = false;
    tr->tardas_target = ecs_null();
    tr->tardas_location = location_point_invalid();
    tr->hideout_location = location_point_invalid();
    tr->resources_dropped = false;
}

static void thief_clear_noise_state(ai_role_thief_transient_t* tr)
{
    tr->noise_location = location_point_invalid();
}

static void ai_task_selection_thief_phase1(int idx, cmp_ai_task_t* task,
                                           ai_role_global_t* global,
                                           ai_role_thief_transient_t* tr,
                                           const cmp_ai_facts_t* facts)
{
    ai_init_home_if_needed(idx, global);

    /* Check for TARDAS sighting first (locks into phase 2) */
    ecs_entity_t visible_tardas = ecs_null();
    if (thief_visible_target_is_tardas(facts, &visible_tardas)) {
        tr->steal_mission_active = true;
        tr->tardas_target = visible_tardas;
        tr->tardas_location = facts->sight.visible_target_loc;

        ai_task_spot_tardas_t spot = {
            .type = AI_TASK_SPOT_TARDAS,
            .tardas = tr->tardas_target,
            .tardas_loc = tr->tardas_location,
            .spot_timer = 0.0f,
            .spot_duration_sec = 1.5f,
            .flashing_on = false,
            .flash_phase = 0.0f,
            .spot_done = false,
        };
        TASK_SELECTION_LOG(TASK_SELECTION_LOG_DECISION,
                           "[%d] thief sees TARDAS, locking into steal mission", idx);
        ai_task_transition(idx, task, global, AI_TASK_SPOT_TARDAS, &spot);
        return;
    }

    /* Check for sound (interrupt current phase 1 task) */
    if (facts->hearing.heard_now) {
        tr->noise_location = facts->hearing.heard_loc;

        if (task->type == AI_TASK_THIEF_PATROL || task->type == AI_TASK_INVESTIGATE_NOISE) {
            ai_task_go_to_noise_t go_noise = {
                .type = AI_TASK_GO_TO_NOISE,
                .source_entity = ecs_null(),
                .source_loc = facts->hearing.heard_loc,
                .arrived = false,
            };
            TASK_SELECTION_LOG(TASK_SELECTION_LOG_DECISION,
                               "[%d] thief hears noise, going to investigate", idx);
            ai_task_transition(idx, task, global, AI_TASK_GO_TO_NOISE, &go_noise);
        } else if (task->type == AI_TASK_GO_TO_NOISE) {
            ai_task_go_to_noise_t go_noise = {
                .type = AI_TASK_GO_TO_NOISE,
                .source_entity = ecs_null(),
                .source_loc = facts->hearing.heard_loc,
                .arrived = false,
            };
            TASK_SELECTION_LOG(TASK_SELECTION_LOG_DECISION,
                               "[%d] thief hears new noise while en route, redirecting", idx);
            ai_task_transition(idx, task, global, AI_TASK_GO_TO_NOISE, &go_noise);
        }
        return;
    }

    /* No new sound/tardas: handle phase 1 task transitions */
    switch (task->type) {
        case AI_TASK_THIEF_PATROL:
            break;

        case AI_TASK_GO_TO_NOISE:
            if (task->go_to_noise.arrived) {
                ai_task_investigate_noise_t investigate = {
                    .type = AI_TASK_INVESTIGATE_NOISE,
                    .noise_loc = task->go_to_noise.source_loc,
                    .investigation_timer = 0.0f,
                    .investigation_duration_sec = 2.0f,
                    .investigation_done = false,
                };
                TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                                   "[%d] thief arrived at noise, investigating", idx);
                ai_task_transition(idx, task, global, AI_TASK_INVESTIGATE_NOISE, &investigate);
            }
            break;

        case AI_TASK_INVESTIGATE_NOISE:
            if (task->investigate_noise.investigation_done) {
                ai_task_thief_patrol_t patrol = {
                    .type = AI_TASK_THIEF_PATROL,
                    .goal_room = ROOM_ID_INVALID,
                    .prev_room = ROOM_ID_INVALID,
                };
                thief_clear_noise_state(tr);
                TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                                   "[%d] thief investigation done, returning to patrol", idx);
                ai_task_transition(idx, task, global, AI_TASK_THIEF_PATROL, &patrol);
            }
            break;

        default:
            break;
    }
}

void ai_task_selection_thief_tick(int idx)
{
    cmp_ai_task_t* task = &cmp_ai_task[idx];
    cmp_ai_facts_t* facts = &cmp_ai_facts[idx];
    ai_role_global_t* global = &cmp_ai_role[idx].global;
    ai_role_thief_transient_t* tr = &cmp_ai_role[idx].transient.thief;

    if (task->type == AI_TASK_NONE) {
        ai_task_thief_patrol_t patrol = {
            .type = AI_TASK_THIEF_PATROL,
            .goal_room = ROOM_ID_INVALID,
            .prev_room = ROOM_ID_INVALID,
        };
        thief_clear_steal_mission(tr);
        thief_clear_noise_state(tr);
        ai_init_home_if_needed(idx, global);
        ai_task_transition(idx, task, global, AI_TASK_THIEF_PATROL, &patrol);
    }

    /* If in steal mission, don't interrupt */
    if (tr->steal_mission_active) {
        switch (task->type) {
            case AI_TASK_SPOT_TARDAS:
                if (task->spot_tardas.spot_done) {
                    ai_task_approach_tardas_t approach = {
                        .type = AI_TASK_APPROACH_TARDAS,
                        .tardas = tr->tardas_target,
                        .target_loc = tr->tardas_location,
                        .approach_distance = 16.0f,
                        .can_steal = false,
                    };
                    TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                                       "[%d] thief spotted TARDAS, approaching", idx);
                    ai_task_transition(idx, task, global, AI_TASK_APPROACH_TARDAS, &approach);
                }
                break;

            case AI_TASK_APPROACH_TARDAS:
                if (task->approach_tardas.can_steal) {
                    ai_task_steal_t steal = {
                        .type = AI_TASK_STEAL,
                        .tardas = tr->tardas_target,
                        .steal_timer = 0.0f,
                        .steal_shake_duration_sec = 0.5f,
                        .steal_shake_started = false,
                        .shake_amplitude_px = 1.35f,
                        .shake_frequency_hz = 22.0f,
                        .steal_complete = false,
                        .runaway_ready = false,
                    };
                    TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                                       "[%d] thief close to TARDAS, starting steal", idx);
                    ai_task_transition(idx, task, global, AI_TASK_STEAL, &steal);
                }
                break;

            case AI_TASK_STEAL:
                if (task->steal.runaway_ready) {
                    /* Find nearest dead-end room to flee to */
                    int curr_room = ROOM_ID_INVALID;
                    location_point_t curr_pos = location_point_from_world(cmp_pos[idx].x, cmp_pos[idx].y);

                    if (curr_pos.has_position) {
                        curr_room = (int)location_area_room_for_graph(&curr_pos.area);
                    }

                    int hideout_room = ROOM_ID_INVALID;
                    int hideout_dist = -1;
                    if (curr_room >= 0) {
                        room_graph_find_nearest_dead_end_room(curr_room, &hideout_room, &hideout_dist);

                        /* Prefer a different dead-end room so runaway actually traverses doors. */
                        if (hideout_room == curr_room) {
                            thief_dead_end_predicate_ctx_t ctx = { .exclude_room_id = curr_room };
                            int alt_room = ROOM_ID_INVALID;
                            int alt_dist = -1;
                            if (room_graph_find_nearest_room_matching(
                                    curr_room,
                                    thief_dead_end_predicate_excluding_room,
                                    &ctx,
                                    &alt_room,
                                    &alt_dist)) {
                                hideout_room = alt_room;
                                hideout_dist = alt_dist;
                            }
                        }
                    }

                    location_point_t hideout_loc = location_point_invalid();
                    if (hideout_room >= 0) {
                        float hx = 0.0f;
                        float hy = 0.0f;
                        if (world_areas_room_center((room_id_t)hideout_room, &hx, &hy)) {
                            hideout_loc = location_point_room((room_id_t)hideout_room, hx, hy);
                        } else {
                            hideout_loc = location_point_room_only((room_id_t)hideout_room);
                        }
                    }

                    if (!location_point_strategic_valid(&hideout_loc)) {
                        hideout_loc = global->home_initialized
                            ? global->home
                            : location_point_from_world(cmp_pos[idx].x, cmp_pos[idx].y);
                    }

                    ai_task_runaway_t runaway = {
                        .type = AI_TASK_RUNAWAY,
                        .hideout = hideout_loc,
                        .dead_end_room_id = hideout_room,
                        .runaway_distance_threshold = 50.0f,
                        .distance_threshold_met = false,
                        .resources_dropped = false,
                        .runaway_complete = false,
                    };
                    tr->hideout_location = hideout_loc;

                    TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                                       "[%d] thief steal complete, running away (from room=%d to hideout room=%d dist=%d)",
                                       idx, curr_room, hideout_room, hideout_dist);
                    ai_task_transition(idx, task, global, AI_TASK_RUNAWAY, &runaway);
                }
                break;

            case AI_TASK_RUNAWAY:
                if (task->runaway.runaway_complete) {
                    ai_task_thief_hideout_wait_t wait_task = {
                        .type = AI_TASK_THIEF_HIDEOUT_WAIT,
                        .wait_timer = 0.0f,
                        .wait_duration_sec = 1.25f,
                        .wait_done = false,
                    };
                    TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                                       "[%d] thief reached hideout, waiting before patrol", idx);
                    ai_task_transition(idx, task, global, AI_TASK_THIEF_HIDEOUT_WAIT, &wait_task);
                }
                break;

            case AI_TASK_THIEF_HIDEOUT_WAIT:
                if (task->thief_hideout_wait.wait_done) {
                    ai_task_thief_patrol_t patrol = {
                        .type = AI_TASK_THIEF_PATROL,
                        .goal_room = ROOM_ID_INVALID,
                        .prev_room = ROOM_ID_INVALID,
                    };
                    thief_clear_steal_mission(tr);
                    TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                                       "[%d] thief arrived at hideout, returning to patrol", idx);
                    ai_task_transition(idx, task, global, AI_TASK_THIEF_PATROL, &patrol);
                }
                break;

            default:
                break;
        }
        return;
    }

    /* Phase 1: patrol mode (interruptible) */
    ai_task_selection_thief_phase1(idx, task, global, tr, facts);
}
