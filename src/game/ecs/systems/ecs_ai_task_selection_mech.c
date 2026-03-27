#include "game/ecs/ecs_game.h"
#include "game/ecs/systems/ecs_ai_task_internal.h"
#include "game/services/navigation/location_point.h"
#include "game/ai/task_selection_debug.h"
#include "game/awareness_indicator/awareness_indicator.h"

#include "engine/ecs/core/ecs_core.h"
#include "engine/world/world_areas.h"

#define MECH_SEARCH_DURATION_SEC   8.0f

static void ai_init_home_if_needed(int idx, ai_role_global_t* global)
{
    if (global->home_initialized) return;
    global->home = location_point_from_world(cmp_pos[idx].x, cmp_pos[idx].y);
    global->home_initialized = true;
}

static bool mech_start_engage_if_visible(int idx, cmp_ai_task_t* task,
                                         ai_role_global_t* global,
                                         const cmp_ai_facts_t* facts)
{
    if (!facts->sight.visible_now || !facts->sight.visible_target_loc.has_position) {
        return false;
    }

    ai_task_mech_engaging_t engage = {
        .type = AI_TASK_MECH_ENGAGING,
        .target_loc = facts->sight.visible_target_loc,
        .lost_track = false,
        .spotted_fx_played = false,
        .spotted_fx_timer_sec = 0.0f,
        .engage_start_pause_sec = 0.0f,
    };
    TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                       "[%d] mech spotted player, engaging (room=%d)",
                       idx,
                       (int)location_area_room_for_graph(&facts->sight.visible_target_loc.area));
    ai_task_transition(idx, task, global, AI_TASK_MECH_ENGAGING, &engage);
    return true;
}

static void mech_clear_report(ai_role_mech_transient_t* tr)
{
    tr->has_report = false;
    tr->report_loc = location_point_invalid();
}

static ai_task_mech_search_report_t mech_make_search(int search_room)
{
    return (ai_task_mech_search_report_t){
        .type = AI_TASK_MECH_SEARCH_REPORT,
        .search_room = search_room,
        .search_x = 0.0f,
        .search_y = 0.0f,
        .search_active = false,
        .search_timer = 0.0f,
        .search_duration_sec = MECH_SEARCH_DURATION_SEC,
        .search_done = false,
    };
}

static ai_task_mech_return_home_t mech_make_return_home(const ai_role_global_t* global)
{
    return (ai_task_mech_return_home_t){
        .type = AI_TASK_MECH_RETURN_HOME,
        .home = global->home,
        .arrived_home = false,
    };
}

void ai_task_selection_mech_tick(int idx)
{
    cmp_ai_task_t* task = &cmp_ai_task[idx];
    ai_role_global_t* global = &cmp_ai_role[idx].global;
    ai_role_mech_transient_t* tr = &cmp_ai_role[idx].transient.mech;
    const cmp_ai_facts_t* facts = &cmp_ai_facts[idx];

    ai_init_home_if_needed(idx, global);

    if (task->type == AI_TASK_NONE) {
        ai_task_mech_sleep_t sleep = { .type = AI_TASK_MECH_SLEEP };
        mech_clear_report(tr);
        ai_task_transition(idx, task, global, AI_TASK_MECH_SLEEP, &sleep);
    }

    switch (task->type) {
        case AI_TASK_MECH_SLEEP:
            /* Only enemy report can wake the mech — sight ignored here. */
            if (facts->report.reported_now && location_point_strategic_valid(&facts->report.report_loc)) {
                tr->has_report = true;
                tr->report_loc = facts->report.report_loc;

                ai_task_mech_go_to_report_t go = {
                    .type = AI_TASK_MECH_GO_TO_REPORT,
                    .report_loc = tr->report_loc,
                    .arrived = false,
                };
                TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                                   "[%d] mech SLEEP -> GO_TO_REPORT (room=%d)",
                                   idx,
                                   (int)location_area_room_for_graph(&tr->report_loc.area));
                ai_task_transition(idx, task, global, AI_TASK_MECH_GO_TO_REPORT, &go);
                awareness_indicator_push_mech_report(handle_from_index(idx));
            }
            break;

        case AI_TASK_MECH_GO_TO_REPORT:
            if (mech_start_engage_if_visible(idx, task, global, facts)) {
                break;
            }
            if (task->mech_go_to_report.arrived) {
                int search_room = (int)location_area_room_for_graph(&tr->report_loc.area);
                ai_task_mech_search_report_t search = mech_make_search(search_room);
                TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                                   "[%d] mech GO_TO_REPORT -> SEARCH_REPORT (room=%d)",
                                   idx, search_room);
                ai_task_transition(idx, task, global, AI_TASK_MECH_SEARCH_REPORT, &search);
            }
            break;

        case AI_TASK_MECH_SEARCH_REPORT:
            /* Player spotted → engage. */
            if (mech_start_engage_if_visible(idx, task, global, facts)) {
                break;
            }
            /* Search timer expired → walk home, then sleep. */
            if (task->mech_search_report.search_done) {
                mech_clear_report(tr);
                if (global->home_initialized
                    && location_point_strategic_valid(&global->home)) {
                    ai_task_mech_return_home_t ret = mech_make_return_home(global);
                    TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                                       "[%d] mech SEARCH_REPORT -> RETURN_HOME (search complete)", idx);
                    ai_task_transition(idx, task, global, AI_TASK_MECH_RETURN_HOME, &ret);
                } else {
                    ai_task_mech_sleep_t sleep = { .type = AI_TASK_MECH_SLEEP };
                    TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                                       "[%d] mech SEARCH_REPORT -> SLEEP (search complete, no home)", idx);
                    ai_task_transition(idx, task, global, AI_TASK_MECH_SLEEP, &sleep);
                }
            }
            break;

        case AI_TASK_MECH_RETURN_HOME:
            if (mech_start_engage_if_visible(idx, task, global, facts)) {
                break;
            }
            if (facts->report.reported_now && location_point_strategic_valid(&facts->report.report_loc)) {
                tr->has_report = true;
                tr->report_loc = facts->report.report_loc;
                ai_task_mech_go_to_report_t go = {
                    .type = AI_TASK_MECH_GO_TO_REPORT,
                    .report_loc = tr->report_loc,
                    .arrived = false,
                };
                TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                                   "[%d] mech RETURN_HOME -> GO_TO_REPORT (new report, room=%d)",
                                   idx,
                                   (int)location_area_room_for_graph(&tr->report_loc.area));
                ai_task_transition(idx, task, global, AI_TASK_MECH_GO_TO_REPORT, &go);
                awareness_indicator_push_mech_report(handle_from_index(idx));
                break;
            }
            if (task->mech_return_home.arrived_home) {
                ai_task_mech_sleep_t sleep = { .type = AI_TASK_MECH_SLEEP };
                mech_clear_report(tr);
                TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                                   "[%d] mech RETURN_HOME -> SLEEP (arrived)", idx);
                ai_task_transition(idx, task, global, AI_TASK_MECH_SLEEP, &sleep);
            }
            break;

        case AI_TASK_MECH_ENGAGING:
            /* Player visible — execution keeps chasing/holding. */
            if (facts->sight.visible_now) break;

            /* Execution arrived at last seen with no sight → search from there. */
            if (!task->mech_engaging.lost_track) break;

            {
                int search_room = ROOM_ID_INVALID;
                if (facts->sight.has_last_seen &&
                    location_point_strategic_valid(&facts->sight.last_seen_loc)) {
                    search_room = (int)location_area_room_for_graph(&facts->sight.last_seen_loc.area);
                }
                if (search_room < 0) {
                    search_room = (int)location_area_room_for_graph(&tr->report_loc.area);
                }
                ai_task_mech_search_report_t search = mech_make_search(search_room);
                TASK_SELECTION_LOG(TASK_SELECTION_LOG_TRANSITION,
                                   "[%d] mech ENGAGING -> SEARCH_REPORT (lost track, room=%d)",
                                   idx, search_room);
                ai_task_transition(idx, task, global, AI_TASK_MECH_SEARCH_REPORT, &search);
            }
            break;

        default:
            {
                ai_task_mech_sleep_t sleep = { .type = AI_TASK_MECH_SLEEP };
                mech_clear_report(tr);
                ai_task_transition(idx, task, global, AI_TASK_MECH_SLEEP, &sleep);
            }
            break;
    }
}
