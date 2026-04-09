#include "engine/debug/debug_commands/debug_command_registry.h"
#include "game/ecs/ecs_game.h"
#include "game/ecs/helpers/ecs_resource_helpers.h"
#include "game/ecs/helpers/ecs_item_helpers.h"
#include "game/perception/perception_debug.h"
#include "game/ai/task_selection_debug.h"
#include "game/ecs/systems/ecs_ai_task_internal.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/world/world_areas.h"
#include "game/services/navigation/location_point.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#if DEBUG_BUILD

static int debug_room_at_entity_pos(float x, float y)
{
    room_id_t rid = ROOM_ID_INVALID;
    world_areas_point_kind_t k = world_areas_room_at_point(x, y, &rid);
    if (k == WORLD_AREAS_POINT_IN_ROOM)
        return (int)rid;
    if (k == WORLD_AREAS_POINT_IN_DOOR) {
        const area_door_t* d = world_areas_door_at_point(x, y);
        return d ? (int)d->room_a : -1;
    }
    return -1;
}

static const char* ai_mode_name_str(ai_task_type_t t)
{
    switch (t) {
        case AI_TASK_PATROL: return "PATROL";
        case AI_TASK_DRONE_SPOT: return "DRONE_SPOT";
        case AI_TASK_DRONE_RADIO: return "DRONE_RADIO";
        case AI_TASK_DRONE_WAIT: return "DRONE_WAIT";
        case AI_TASK_DRONE_RETURN: return "DRONE_RETURN";
        default: return task_selection_task_name(t);
    }
}

static bool parse_ai_task(const char* s, ai_task_type_t* out)
{
    if (!s || !out) return false;
    if (strcasecmp(s, "PATROL") == 0)        { *out = AI_TASK_PATROL; return true; }
    if (strcasecmp(s, "DRONE_SPOT") == 0)    { *out = AI_TASK_DRONE_SPOT; return true; }
    if (strcasecmp(s, "DRONE_RADIO") == 0)   { *out = AI_TASK_DRONE_RADIO; return true; }
    if (strcasecmp(s, "DRONE_WAIT") == 0)    { *out = AI_TASK_DRONE_WAIT; return true; }
    if (strcasecmp(s, "DRONE_RETURN") == 0)  { *out = AI_TASK_DRONE_RETURN; return true; }
    return false;
}

static float ai_task_debug_timer(const cmp_ai_task_t* task)
{
    if (!task) return 0.0f;
    switch (task->type) {
        case AI_TASK_DRONE_SPOT:
            return task->spot_pause.current_time_sec;
        case AI_TASK_DRONE_WAIT:
            return task->wait_at_base.current_time_sec;
        default:
            return 0.0f;
    }
}

static void handle_get_ai_task(const char* args)
{
    const char* p = skip_ws(args);
    ecs_entity_t e = ecs_null();
    if (!get_handle(&p, &e)) {
        dbgcmd_replyf("usage: get ai_task <entity_name|idx gen>\n");
        return;
    }
    int idx = ent_index_checked(e);
    if (idx < 0 || (ecs_mask[idx] & CMP_MASK(CMP_ROLE)) == 0) {
        dbgcmd_replyf("ai_task: entity has no ROLE component\n");
        return;
    }
    const role_global_t* rt = &cmp_role[idx].global;
    const cmp_ai_facts_t* facts = (ecs_mask[idx] & CMP_MASK(CMP_AI_FACTS))
                                  ? &cmp_ai_facts[idx] : NULL;
    const char* ent_name = "(unnamed)";
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAME)) && cmp_name[idx].name[0])
        ent_name = cmp_name[idx].name;
    int room = debug_room_at_entity_pos(cmp_pos[idx].x, cmp_pos[idx].y);
    int last_seen_room = facts
        ? (int)location_area_room_for_graph(&facts->sight.last_seen_loc.area) : -1;
    int target_room = facts
        ? (int)location_area_room_for_graph(&facts->sight.visible_target_loc.area) : -1;
    const ai_task_type_t task_type = (ecs_mask[idx] & CMP_MASK(CMP_AI_TASK))
        ? cmp_ai_task[idx].type : AI_TASK_NONE;
    dbgcmd_replyf("ai_task %s: task=%s timer=%.1fs room=%d home_room=%d home=(%.0f,%.0f) see_target=%d last_seen_room=%d target_room=%d target_pos=%d target=(%.0f,%.0f)\n",
           ent_name,
           ai_mode_name_str(task_type),
           ai_task_debug_timer((ecs_mask[idx] & CMP_MASK(CMP_AI_TASK)) ? &cmp_ai_task[idx] : NULL),
           room,
           (int)location_area_room_for_graph(&rt->home.area),
           rt->home.x, rt->home.y,
           (facts && facts->sight.visible_now) ? 1 : 0,
           last_seen_room,
           target_room,
           (facts && facts->sight.visible_target_loc.has_position) ? 1 : 0,
           (facts && facts->sight.visible_target_loc.has_position) ? facts->sight.visible_target_loc.x : 0.0f,
           (facts && facts->sight.visible_target_loc.has_position) ? facts->sight.visible_target_loc.y : 0.0f);
}

static void handle_set_ai_task(const char* args)
{
    const char* p = skip_ws(args);
    ecs_entity_t e = ecs_null();
    if (!get_handle(&p, &e)) {
        dbgcmd_replyf("usage: set ai_task <entity_name|idx gen> <TASK_NAME>\n");
        return;
    }
    int idx = ent_index_checked(e);
    if (idx < 0 || (ecs_mask[idx] & CMP_MASK(CMP_AI_TASK)) == 0
        || (ecs_mask[idx] & CMP_MASK(CMP_ROLE)) == 0) {
        dbgcmd_replyf("ai_task: entity missing AI_TASK/ROLE\n");
        return;
    }
    p = skip_ws(p);
    ai_task_type_t new_task;
    if (!parse_ai_task(p, &new_task)) {
        dbgcmd_replyf("ai_task: unknown task '%s'. Valid: PATROL DRONE_SPOT DRONE_RADIO DRONE_WAIT DRONE_RETURN\n", p);
        return;
    }
    if (new_task == AI_TASK_PATROL) {
        ai_task_patrol_t patrol = ai_task_patrol_data();
        ai_task_transition(idx, &cmp_ai_task[idx], &cmp_role[idx].global, new_task, &patrol);
    } else {
        ai_task_transition(idx, &cmp_ai_task[idx], &cmp_role[idx].global, new_task, NULL);
    }
    dbgcmd_replyf("ai_task: forced %u:%u to task=%s\n", e.idx, e.gen, ai_mode_name_str(new_task));
}

static void handle_run_ai_list(const char* args)
{
    (void)args;
    int count = 0;
    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        if ((ecs_mask[idx] & CMP_MASK(CMP_ROLE)) == 0) continue;
        const char* ent_name = "(unnamed)";
        if ((ecs_mask[idx] & CMP_MASK(CMP_NAME)) && cmp_name[idx].name[0])
            ent_name = cmp_name[idx].name;
        int room = -1;
        if (ecs_mask[idx] & CMP_MASK(CMP_POS)) {
            room = debug_room_at_entity_pos(cmp_pos[idx].x, cmp_pos[idx].y);
        }
        int goal_room = -1;
        if (ecs_mask[idx] & CMP_MASK(CMP_NAV_PLAN)) {
            goal_room = (int)location_area_room_for_graph(
                &cmp_nav_plan[idx].strategic_goal.area);
        }
        const ai_task_type_t task_type = (ecs_mask[idx] & CMP_MASK(CMP_AI_TASK))
            ? cmp_ai_task[idx].type : AI_TASK_NONE;
        dbgcmd_replyf("  [%u:%u] %-20s task=%-14s room=%d goal_room=%d\n",
               handle_from_index(idx).idx, handle_from_index(idx).gen,
               ent_name, ai_mode_name_str(task_type), room, goal_room);
        count++;
    }
    dbgcmd_replyf("ai_list: %d AI entities\n", count);
}


static bool perception_process_event_mask_from_token(const char* token, uint32_t* out_mask)
{
    if (!token || !out_mask) return false;
    if (strcasecmp(token, "sound_noise") == 0 || strcasecmp(token, "noise") == 0) {
        *out_mask = PERCEPTION_PROCESS_EVENT_SOUND_NOISE;
        return true;
    }
    if (strcasecmp(token, "sound_door") == 0 || strcasecmp(token, "door") == 0) {
        *out_mask = PERCEPTION_PROCESS_EVENT_SOUND_DOOR;
        return true;
    }
    if (strcasecmp(token, "sight_seen") == 0 || strcasecmp(token, "seen") == 0) {
        *out_mask = PERCEPTION_PROCESS_EVENT_SIGHT_SEEN;
        return true;
    }
    if (strcasecmp(token, "sight_lost") == 0 || strcasecmp(token, "lost") == 0) {
        *out_mask = PERCEPTION_PROCESS_EVENT_SIGHT_LOST;
        return true;
    }
    if (strcasecmp(token, "ally_report") == 0 || strcasecmp(token, "report") == 0) {
        *out_mask = PERCEPTION_PROCESS_EVENT_ALLY_REPORT;
        return true;
    }
    return false;
}

static bool parse_perception_process_events_csv(const char* csv, uint32_t* out_mask)
{
    if (!csv || !out_mask) return false;
    if (strcasecmp(csv, "all") == 0) {
        *out_mask = PERCEPTION_PROCESS_EVENT_ALL;
        return true;
    }
    if (strcasecmp(csv, "none") == 0 || strcasecmp(csv, "off") == 0) {
        *out_mask = 0u;
        return true;
    }

    char buf[128] = {0};
    strncpy(buf, csv, sizeof(buf) - 1);

    uint32_t mask = 0u;
    char* tok = strtok(buf, ",");
    while (tok) {
        uint32_t bit = 0u;
        if (!perception_process_event_mask_from_token(tok, &bit)) {
            return false;
        }
        mask |= bit;
        tok = strtok(NULL, ",");
    }

    *out_mask = mask;
    return true;
}

static void print_perception_process_events_log_mask(uint32_t mask)
{
    dbgcmd_replyf(
        "perception_process_events_log: mask=%u [sound_noise=%d sound_door=%d sight_seen=%d sight_lost=%d ally_report=%d]\n",
        mask,
        (mask & PERCEPTION_PROCESS_EVENT_SOUND_NOISE) ? 1 : 0,
        (mask & PERCEPTION_PROCESS_EVENT_SOUND_DOOR) ? 1 : 0,
        (mask & PERCEPTION_PROCESS_EVENT_SIGHT_SEEN) ? 1 : 0,
        (mask & PERCEPTION_PROCESS_EVENT_SIGHT_LOST) ? 1 : 0,
        (mask & PERCEPTION_PROCESS_EVENT_ALLY_REPORT) ? 1 : 0);
}

static void handle_set_perception_process_events_log(const char* args)
{
    char csv[128] = {0};
    int value = -1;
    if (sscanf(args, "%127s %d", csv, &value) != 2 || (value != 0 && value != 1)) {
        dbgcmd_replyf(
            "usage: set perception_process_events_log <all|none|sound_noise,sound_door,sight_seen,sight_lost,ally_report> <0|1>\n");
        return;
    }

    uint32_t target_mask = 0u;
    if (!parse_perception_process_events_csv(csv, &target_mask)) {
        dbgcmd_replyf("perception_process_events_log: invalid event CSV '%s'\n", csv);
        return;
    }

    uint32_t current_mask = perception_process_events_log_get_mask();
    if (strcasecmp(csv, "none") == 0 || strcasecmp(csv, "off") == 0) {
        current_mask = 0u;
    } else if (strcasecmp(csv, "all") == 0) {
        current_mask = (value != 0) ? PERCEPTION_PROCESS_EVENT_ALL : 0u;
    } else if (value != 0) {
        current_mask |= target_mask;
    } else {
        current_mask &= ~target_mask;
    }
    perception_process_events_log_set_mask(current_mask);
    print_perception_process_events_log_mask(perception_process_events_log_get_mask());
}

static void handle_get_perception_process_events_log(const char* args)
{
    (void)args;
    print_perception_process_events_log_mask(perception_process_events_log_get_mask());
}

static void handle_set_perception_process_facts_log(const char* args)
{
    int value = 0;
    if (sscanf(args, "%d", &value) != 1 || (value != 0 && value != 1)) {
        dbgcmd_replyf("usage: set perception_process_facts_log <0|1>\n");
        return;
    }
    perception_process_facts_log_set_enabled(value != 0);
    dbgcmd_replyf("perception_process_facts_log: %s\n",
                  perception_process_facts_log_get_enabled() ? "on" : "off");
}

static void handle_get_perception_process_facts_log(const char* args)
{
    (void)args;
    dbgcmd_replyf("perception_process_facts_log: %s\n",
                  perception_process_facts_log_get_enabled() ? "true" : "false");
}

static void handle_set_ai_log(const char* args)
{
    int value = 0;
    if (sscanf(args, "%d", &value) != 1 || (value != 0 && value != 1)) {
        dbgcmd_replyf("usage: set ai_log <0|1>\n");
        return;
    }
    ai_debug_set_logging(value != 0);
    dbgcmd_replyf("ai_log: %s\n", value != 0 ? "on" : "off");
}

static void handle_get_ai_log(const char* args)
{
    (void)args;
    dbgcmd_replyf("ai_log: %s\n", ai_debug_get_logging() ? "on" : "off");
}

static void handle_set_direction_test(const char* args)
{
    int v = 0;
    if (sscanf(args, "%d", &v) != 1) {
        dbgcmd_replyf("usage: set direction_test <0|1>\n");
        return;
    }
    direction_test_set_logging(v != 0);
    dbgcmd_replyf("direction_test: %s\n", v != 0 ? "on" : "off");
}

static void handle_get_direction_test(const char* args)
{
    (void)args;
    dbgcmd_replyf("direction_test: %s\n", direction_test_get_logging() ? "true" : "false");
}

static bool task_selection_log_mask_from_token(const char* token, uint32_t* out_mask)
{
    if (!token || !out_mask) return false;
    if (strcasecmp(token, "transition") == 0) {
        *out_mask = TASK_SELECTION_LOG_TRANSITION;
        return true;
    }
    if (strcasecmp(token, "decision") == 0 || strcasecmp(token, "policy") == 0) {
        *out_mask = TASK_SELECTION_LOG_DECISION;
        return true;
    }
    if (strcasecmp(token, "execution") == 0 || strcasecmp(token, "task") == 0) {
        *out_mask = TASK_SELECTION_LOG_EXECUTION;
        return true;
    }
    return false;
}

static bool parse_task_selection_log_csv(const char* csv, uint32_t* out_mask)
{
    if (!csv || !out_mask) return false;
    if (strcasecmp(csv, "all") == 0) {
        *out_mask = TASK_SELECTION_LOG_ALL;
        return true;
    }
    if (strcasecmp(csv, "none") == 0 || strcasecmp(csv, "off") == 0) {
        *out_mask = 0u;
        return true;
    }

    char buf[64] = {0};
    strncpy(buf, csv, sizeof(buf) - 1);

    uint32_t mask = 0u;
    char* tok = strtok(buf, ",");
    while (tok) {
        uint32_t bit = 0u;
        if (!task_selection_log_mask_from_token(tok, &bit)) {
            return false;
        }
        mask |= bit;
        tok = strtok(NULL, ",");
    }
    *out_mask = mask;
    return true;
}

static void print_task_selection_log_mask(uint32_t mask)
{
    dbgcmd_replyf(
        "task_selection_log: mask=%u [transition=%d decision=%d execution=%d]\n",
        mask,
        (mask & TASK_SELECTION_LOG_TRANSITION) ? 1 : 0,
        (mask & TASK_SELECTION_LOG_DECISION) ? 1 : 0,
        (mask & TASK_SELECTION_LOG_EXECUTION) ? 1 : 0);
}

static void handle_set_task_selection_log(const char* args)
{
    char csv[64] = {0};
    int value = -1;
    if (sscanf(args, "%63s %d", csv, &value) != 2 || (value != 0 && value != 1)) {
        dbgcmd_replyf(
            "usage: set task_selection_log <all|none|transition,decision,execution> <0|1>\n");
        return;
    }

    uint32_t target_mask = 0u;
    if (!parse_task_selection_log_csv(csv, &target_mask)) {
        dbgcmd_replyf("task_selection_log: invalid category csv '%s'\n", csv);
        return;
    }

    uint32_t current_mask = task_selection_log_get_mask();
    if (strcasecmp(csv, "none") == 0 || strcasecmp(csv, "off") == 0) {
        current_mask = 0u;
    } else if (strcasecmp(csv, "all") == 0) {
        current_mask = (value != 0) ? TASK_SELECTION_LOG_ALL : 0u;
    } else if (value != 0) {
        current_mask |= target_mask;
    } else {
        current_mask &= ~target_mask;
    }

    task_selection_log_set_mask(current_mask);
    print_task_selection_log_mask(task_selection_log_get_mask());
}

static void handle_get_task_selection_log(const char* args)
{
    (void)args;
    print_task_selection_log_mask(task_selection_log_get_mask());
}

static bool parse_next_token(const char** args, char* out, size_t out_cap)
{
    if (!args || !*args || !out || out_cap == 0) return false;
    const char* p = skip_ws(*args);
    if (!p || p[0] == '\0') return false;

    int n = 0;
    if (sscanf(p, "%63s%n", out, &n) != 1 || n <= 0) return false;
    out[out_cap - 1] = '\0';
    *args = skip_ws(p + n);
    return true;
}

static bool parse_int_arg(const char** args, int* out)
{
    if (!args || !*args || !out) return false;
    const char* p = skip_ws(*args);
    if (!p || p[0] == '\0') return false;

    char* end = NULL;
    long v = strtol(p, &end, 10);
    if (end == p) return false;
    *out = (int)v;
    *args = skip_ws(end);
    return true;
}

static bool parse_float_arg(const char** args, float* out)
{
    if (!args || !*args || !out) return false;
    const char* p = skip_ws(*args);
    if (!p || p[0] == '\0') return false;

    char* end = NULL;
    float v = strtof(p, &end);
    if (end == p) return false;
    *out = v;
    *args = skip_ws(end);
    return true;
}

static bool parse_handle_or_none(const char** args, ecs_entity_t* out)
{
    if (!args || !*args || !out) return false;
    const char* p = skip_ws(*args);
    if (!p || p[0] == '\0') return false;

    char tok[32] = {0};
    int n = 0;
    if (sscanf(p, "%31s%n", tok, &n) != 1 || n <= 0) return false;
    if (strcasecmp(tok, "none") == 0 || strcasecmp(tok, "null") == 0) {
        *out = ecs_null();
        *args = skip_ws(p + n);
        return true;
    }

    return get_handle(args, out);
}

static bool parse_resource_type_token(const char* token, resource_type_t* out_type)
{
    if (!token || !out_type) return false;
    if (strcasecmp(token, "metal") == 0 || strcasecmp(token, "ferus") == 0) {
        *out_type = RESOURCE_TYPE_FERUS;
        return true;
    }
    if (strcasecmp(token, "nonferus") == 0) {
        *out_type = RESOURCE_TYPE_NON_FERUS;
        return true;
    }
    if (strcasecmp(token, "plastic") == 0) {
        *out_type = RESOURCE_TYPE_PLASTIC;
        return true;
    }
    if (strcasecmp(token, "glass") == 0) {
        *out_type = RESOURCE_TYPE_GLASS;
        return true;
    }
    if (strcasecmp(token, "bio") == 0) {
        *out_type = RESOURCE_TYPE_BIO;
        return true;
    }
    return false;
}

static const char* k_storage_usage_set =
    "usage: run set_storage_count <entity_handle_or_name> <resource|item_type> <count>\n";
static const char* k_storage_usage_get =
    "usage: run get_storage_count <entity_handle_or_name> <resource|item_type>\n";

static void handle_run_set_storage_count(const char* args)
{
    const char* p = skip_ws(args);
    ecs_entity_t target = ecs_null();
    if (!get_handle(&p, &target)) {
        dbgcmd_replyf("%s", k_storage_usage_set);
        return;
    }

    int idx = ent_index_checked(target);
    if (idx < 0 || !ecs_alive_idx(idx)) {
        dbgcmd_replyf("set_storage_count: target handle is not alive\n");
        return;
    }
    if ((ecs_mask[idx] & CMP_MASK(CMP_STORAGE)) == 0) {
        dbgcmd_replyf("set_storage_count: target has no STORAGE component\n");
        return;
    }

    char type_tok[32] = {0};
    if (!parse_next_token(&p, type_tok, sizeof(type_tok))) {
        dbgcmd_replyf("%s", k_storage_usage_set);
        return;
    }

    int count = 0;
    if (!parse_int_arg(&p, &count) || count < 0) {
        dbgcmd_replyf("set_storage_count: count must be >= 0\n");
        return;
    }

    item_type_t it;
    if (item_type_from_string(type_tok, &it)) {
        cmp_storage[idx].item_counts[it] = count;
        dbgcmd_replyf("set_storage_count: %u:%u %s=%d\n",
                      target.idx, target.gen, item_type_to_string(it), count);
        return;
    }

    resource_type_t rt;
    if (parse_resource_type_token(type_tok, &rt)) {
        cmp_storage[idx].counts[rt] = count;
        dbgcmd_replyf("set_storage_count: %u:%u %s=%d\n",
                      target.idx, target.gen, resource_type_to_string(rt), count);
        return;
    }

    dbgcmd_replyf("set_storage_count: unknown resource/item '%s'\n", type_tok);
}

static void handle_run_get_storage_count(const char* args)
{
    const char* p = skip_ws(args);
    ecs_entity_t target = ecs_null();
    if (!get_handle(&p, &target)) {
        dbgcmd_replyf("%s", k_storage_usage_get);
        return;
    }

    int idx = ent_index_checked(target);
    if (idx < 0 || !ecs_alive_idx(idx)) {
        dbgcmd_replyf("get_storage_count: target handle is not alive\n");
        return;
    }
    if ((ecs_mask[idx] & CMP_MASK(CMP_STORAGE)) == 0) {
        dbgcmd_replyf("get_storage_count: target has no STORAGE component\n");
        return;
    }

    char type_tok[32] = {0};
    if (!parse_next_token(&p, type_tok, sizeof(type_tok))) {
        dbgcmd_replyf("%s", k_storage_usage_get);
        return;
    }

    item_type_t it;
    if (item_type_from_string(type_tok, &it)) {
        dbgcmd_replyf("get_storage_count: %u:%u %s=%d\n",
                      target.idx, target.gen,
                      item_type_to_string(it),
                      cmp_storage[idx].item_counts[it]);
        return;
    }

    resource_type_t rt;
    if (parse_resource_type_token(type_tok, &rt)) {
        dbgcmd_replyf("get_storage_count: %u:%u %s=%d\n",
                      target.idx, target.gen,
                      resource_type_to_string(rt),
                      cmp_storage[idx].counts[rt]);
        return;
    }

    dbgcmd_replyf("get_storage_count: unknown resource/item '%s'\n", type_tok);
}

static void print_add_perception_event_usage(void)
{
    dbgcmd_replyf("usage: run add_perception_event <listener_handle_or_name> <event> <event_args...>\n");
    dbgcmd_replyf("events:\n");
    dbgcmd_replyf("  sound_noise <x> <y> [room_hops] [source_handle_or_none]\n");
    dbgcmd_replyf("  sound_door <connector_id> <x> <y>\n");
    dbgcmd_replyf("  sight_seen <subject_handle_or_none> <x> <y>\n");
    dbgcmd_replyf("  sight_lost <subject_handle_or_none> <x> <y>\n");
    dbgcmd_replyf("  ally_report <reporter_handle_or_none> <subject_handle_or_none> <x> <y>\n");
    dbgcmd_replyf("examples:\n");
    dbgcmd_replyf("  run add_perception_event drone sight_seen player 755 831\n");
    dbgcmd_replyf("  run add_perception_event base_station ally_report drone player 755 831\n");
}

static void handle_run_add_perception_event(const char* args)
{
    const char* p = skip_ws(args);
    ecs_entity_t listener = ecs_null();
    if (!get_handle(&p, &listener)) {
        print_add_perception_event_usage();
        return;
    }

    int listener_idx = ent_index_checked(listener);
    if (listener_idx < 0 || !ecs_alive_idx(listener_idx)) {
        dbgcmd_replyf("add_perception_event: listener handle is not alive\n");
        return;
    }
    if ((ecs_mask[listener_idx] & CMP_MASK(CMP_PERCEPTION_INBOX)) == 0) {
        dbgcmd_replyf("add_perception_event: listener has no PERCEPTION_INBOX\n");
        return;
    }

    char event_name[64] = {0};
    if (!parse_next_token(&p, event_name, sizeof(event_name))) {
        print_add_perception_event_usage();
        return;
    }

    perception_event_t ev = {0};

    if (strcasecmp(event_name, "sound_noise") == 0) {
        float x = 0.0f, y = 0.0f;
        if (!parse_float_arg(&p, &x) || !parse_float_arg(&p, &y)) {
            dbgcmd_replyf("usage: run add_perception_event <listener> sound_noise <x> <y> [room_hops] [source_handle_or_none]\n");
            return;
        }
        int room_hops = 0;
        ecs_entity_t source = ecs_null();

        const char* before = p;
        if (!parse_int_arg(&p, &room_hops)) {
            p = before;
        }
        p = skip_ws(p);
        if (p && p[0] != '\0') {
            if (!parse_handle_or_none(&p, &source)) {
                dbgcmd_replyf("sound_noise: invalid source handle (or use 'none')\n");
                return;
            }
        }

        ev.sound_noise.type = PERCEPT_EVENT_SOUND_NOISE;
        ev.sound_noise.location = location_point_from_world(x, y);
        ev.sound_noise.room_hops = room_hops;
        ev.sound_noise.source_entity = source;
    } else if (strcasecmp(event_name, "sound_door") == 0) {
        int connector_id = -1;
        float x = 0.0f, y = 0.0f;
        if (!parse_int_arg(&p, &connector_id) || !parse_float_arg(&p, &x) || !parse_float_arg(&p, &y)) {
            dbgcmd_replyf("usage: run add_perception_event <listener> sound_door <connector_id> <x> <y>\n");
            return;
        }
        ev.sound_door.type = PERCEPT_EVENT_SOUND_DOOR;
        ev.sound_door.connector_id = connector_id;
        ev.sound_door.source_entity = ecs_null();
        ev.sound_door.location = location_point_from_world(x, y);
    } else if (strcasecmp(event_name, "sight_seen") == 0) {
        ecs_entity_t subject = ecs_null();
        float x = 0.0f, y = 0.0f;
        if (!parse_handle_or_none(&p, &subject) || !parse_float_arg(&p, &x) || !parse_float_arg(&p, &y)) {
            dbgcmd_replyf("usage: run add_perception_event <listener> sight_seen <subject_handle_or_none> <x> <y>\n");
            return;
        }
        ev.sight_seen.type = PERCEPT_EVENT_SIGHT_TARGET_SEEN;
        ev.sight_seen.subject = subject;
        ev.sight_seen.location = location_point_from_world(x, y);
    } else if (strcasecmp(event_name, "sight_lost") == 0) {
        ecs_entity_t subject = ecs_null();
        float x = 0.0f, y = 0.0f;
        if (!parse_handle_or_none(&p, &subject) || !parse_float_arg(&p, &x) || !parse_float_arg(&p, &y)) {
            dbgcmd_replyf("usage: run add_perception_event <listener> sight_lost <subject_handle_or_none> <x> <y>\n");
            return;
        }
        ev.sight_lost.type = PERCEPT_EVENT_SIGHT_TARGET_LOST;
        ev.sight_lost.subject = subject;
        ev.sight_lost.last_location = location_point_from_world(x, y);
    } else if (strcasecmp(event_name, "ally_report") == 0) {
        ecs_entity_t reporter = ecs_null();
        ecs_entity_t subject = ecs_null();
        float x = 0.0f, y = 0.0f;
        if (!parse_handle_or_none(&p, &reporter) || !parse_handle_or_none(&p, &subject)
            || !parse_float_arg(&p, &x) || !parse_float_arg(&p, &y)) {
            dbgcmd_replyf("usage: run add_perception_event <listener> ally_report <reporter_handle_or_none> <subject_handle_or_none> <x> <y>\n");
            return;
        }
        ev.ally_report.type = PERCEPT_EVENT_ALLY_REPORT;
        ev.ally_report.reporter = reporter;
        ev.ally_report.subject = subject;
        ev.ally_report.location = location_point_from_world(x, y);
    } else {
        dbgcmd_replyf("add_perception_event: unknown event '%s'\n", event_name);
        print_add_perception_event_usage();
        return;
    }

    if (!cmp_perception_inbox_push(listener_idx, &ev)) {
        dbgcmd_replyf("add_perception_event: failed to push event into listener inbox\n");
        return;
    }

    dbgcmd_replyf("add_perception_event: pushed %s -> listener %u:%u\n",
                  event_name, listener.idx, listener.gen);
}

void debug_command_register_ai_task(void)
{
    dbgcmd_register_get("ai_task", handle_get_ai_task);
    dbgcmd_register_set("ai_task", handle_set_ai_task);
    dbgcmd_register_run("ai_list", handle_run_ai_list);
    dbgcmd_register_set("task_selection_log", handle_set_task_selection_log);
    dbgcmd_register_get("task_selection_log", handle_get_task_selection_log);
    dbgcmd_register_set("perception_process_events_log", handle_set_perception_process_events_log);
    dbgcmd_register_get("perception_process_events_log", handle_get_perception_process_events_log);
    dbgcmd_register_set("perception_process_facts_log", handle_set_perception_process_facts_log);
    dbgcmd_register_get("perception_process_facts_log", handle_get_perception_process_facts_log);
    dbgcmd_register_set("ai_log", handle_set_ai_log);
    dbgcmd_register_get("ai_log", handle_get_ai_log);
    dbgcmd_register_set("direction_test", handle_set_direction_test);
    dbgcmd_register_get("direction_test", handle_get_direction_test);
    dbgcmd_register_run("add_perception_event", handle_run_add_perception_event);
    dbgcmd_register_run("set_storage_count", handle_run_set_storage_count);
    dbgcmd_register_run("get_storage_count", handle_run_get_storage_count);
}

#endif
