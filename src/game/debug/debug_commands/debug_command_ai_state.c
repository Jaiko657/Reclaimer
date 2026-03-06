#include "engine/debug/debug_commands/debug_command_registry.h"
#include "game/ecs/ecs_game.h"
#include "game/perception/perception_debug.h"
#include "game/ai/ai_debug.h"
#include "engine/ecs/ecs_core.h"
#include "engine/world/world_areas.h"
#include "game/navigation/location_point.h"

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

static const char* ai_state_name_str(ai_state_t s)
{
    switch (s) {
        case AI_STATE_IDLE:          return "IDLE";
        case AI_STATE_PATROL:        return "PATROL";
        case AI_STATE_SUSPICIOUS:    return "SUSPICIOUS";
        case AI_STATE_INVESTIGATING: return "INVESTIGATING";
        case AI_STATE_SEARCHING:     return "SEARCHING";
        case AI_STATE_ENGAGED:       return "ENGAGED";
        case AI_STATE_RETURNING:     return "RETURNING";
        default:                     return "UNKNOWN";
    }
}

static bool parse_ai_state(const char* s, ai_state_t* out)
{
    if (!s || !out) return false;
    if (strcasecmp(s, "IDLE") == 0)          { *out = AI_STATE_IDLE; return true; }
    if (strcasecmp(s, "PATROL") == 0)        { *out = AI_STATE_PATROL; return true; }
    if (strcasecmp(s, "SUSPICIOUS") == 0)    { *out = AI_STATE_SUSPICIOUS; return true; }
    if (strcasecmp(s, "INVESTIGATING") == 0) { *out = AI_STATE_INVESTIGATING; return true; }
    if (strcasecmp(s, "SEARCHING") == 0)     { *out = AI_STATE_SEARCHING; return true; }
    if (strcasecmp(s, "ENGAGED") == 0)        { *out = AI_STATE_ENGAGED; return true; }
    if (strcasecmp(s, "RETURNING") == 0)      { *out = AI_STATE_RETURNING; return true; }
    return false;
}

static void handle_get_ai_state(const char* args)
{
    const char* p = skip_ws(args);
    ecs_entity_t e = ecs_null();
    if (!get_handle(&p, &e)) {
        dbgcmd_replyf("usage: get ai_state <entity_name|idx gen>\n");
        return;
    }
    int idx = ent_index_checked(e);
    if (idx < 0 || (ecs_mask[idx] & CMP_MASK(CMP_AI_STATE)) == 0) {
        dbgcmd_replyf("ai_state: entity has no AI_STATE component\n");
        return;
    }
    const cmp_ai_state_t* ai    = &cmp_ai_state[idx];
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
    dbgcmd_replyf("ai_state %s: state=%s prev=%s timer=%.1fs room=%d home_room=%d home=(%.0f,%.0f) see_target=%d last_seen_room=%d target_room=%d target_pos=%d target=(%.0f,%.0f)\n",
           ent_name,
           ai_state_name_str(ai->state),
           ai_state_name_str(ai->prev_state),
           ai->state_timer,
           room,
           ai->home_room,
           ai->home_x, ai->home_y,
           (facts && facts->sight.visible_now) ? 1 : 0,
           last_seen_room,
           target_room,
           (facts && facts->sight.visible_target_loc.has_position) ? 1 : 0,
           (facts && facts->sight.visible_target_loc.has_position) ? facts->sight.visible_target_loc.x : 0.0f,
           (facts && facts->sight.visible_target_loc.has_position) ? facts->sight.visible_target_loc.y : 0.0f);
}

static void handle_set_ai_state(const char* args)
{
    const char* p = skip_ws(args);
    ecs_entity_t e = ecs_null();
    if (!get_handle(&p, &e)) {
        dbgcmd_replyf("usage: set ai_state <entity_name|idx gen> <STATE_NAME>\n");
        return;
    }
    int idx = ent_index_checked(e);
    if (idx < 0 || (ecs_mask[idx] & CMP_MASK(CMP_AI_STATE)) == 0) {
        dbgcmd_replyf("ai_state: entity has no AI_STATE component\n");
        return;
    }
    p = skip_ws(p);
    ai_state_t new_state;
    if (!parse_ai_state(p, &new_state)) {
        dbgcmd_replyf("ai_state: unknown state '%s'. Valid: IDLE PATROL SUSPICIOUS INVESTIGATING SEARCHING ENGAGED RETURNING\n", p);
        return;
    }
    cmp_ai_state_t* ai = &cmp_ai_state[idx];
    ai->prev_state = ai->state;
    ai->state = new_state;
    ai->state_timer = 0.0f;
    dbgcmd_replyf("ai_state: forced %u:%u to %s\n", e.idx, e.gen, ai_state_name_str(new_state));
}

static void handle_run_ai_list(const char* args)
{
    (void)args;
    int count = 0;
    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        if ((ecs_mask[idx] & CMP_MASK(CMP_AI_STATE)) == 0) continue;
        const cmp_ai_state_t* ai = &cmp_ai_state[idx];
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
        dbgcmd_replyf("  [%u:%u] %-20s state=%-14s room=%d goal_room=%d\n",
               handle_from_index(idx).idx, handle_from_index(idx).gen,
               ent_name, ai_state_name_str(ai->state), room, goal_room);
        count++;
    }
    dbgcmd_replyf("ai_list: %d AI entities\n", count);
}


typedef enum {
    PERCEPTION_LOG_KEY_INVALID = 0,
    PERCEPTION_LOG_KEY_ALL,
    PERCEPTION_LOG_KEY_NONE,
    PERCEPTION_LOG_KEY_HEARING,
    PERCEPTION_LOG_KEY_SIGHT,
    PERCEPTION_LOG_KEY_INBOX,
    PERCEPTION_LOG_KEY_PROCESS,
} perception_log_key_t;

static perception_log_key_t perception_log_key_from_token(const char* token)
{
    if (!token) return PERCEPTION_LOG_KEY_INVALID;
    if (strcasecmp(token, "all") == 0) return PERCEPTION_LOG_KEY_ALL;
    if (strcasecmp(token, "none") == 0 || strcasecmp(token, "off") == 0) return PERCEPTION_LOG_KEY_NONE;
    if (strcasecmp(token, "hearing") == 0 || strcasecmp(token, "queue") == 0) return PERCEPTION_LOG_KEY_HEARING;
    if (strcasecmp(token, "sight") == 0) return PERCEPTION_LOG_KEY_SIGHT;
    if (strcasecmp(token, "inbox") == 0) return PERCEPTION_LOG_KEY_INBOX;
    if (strcasecmp(token, "process") == 0 || strcasecmp(token, "processor") == 0) return PERCEPTION_LOG_KEY_PROCESS;
    return PERCEPTION_LOG_KEY_INVALID;
}

static bool perception_log_category_from_key(perception_log_key_t key, perception_log_flags_t* out_category)
{
    if (!out_category) return false;
    switch (key) {
        case PERCEPTION_LOG_KEY_HEARING:
            *out_category = PERCEPTION_LOG_HEARING_QUEUE;
            return true;
        case PERCEPTION_LOG_KEY_SIGHT:
            *out_category = PERCEPTION_LOG_SIGHT_EMIT;
            return true;
        case PERCEPTION_LOG_KEY_INBOX:
            *out_category = PERCEPTION_LOG_INBOX;
            return true;
        case PERCEPTION_LOG_KEY_PROCESS:
            *out_category = PERCEPTION_LOG_PROCESS;
            return true;
        default:
            return false;
    }
}

static void print_perception_log_mask(uint32_t mask)
{
    dbgcmd_replyf("perception_log: mask=%u [hearing=%d sight=%d inbox=%d process=%d]\n",
           mask,
           (mask & PERCEPTION_LOG_HEARING_QUEUE) ? 1 : 0,
           (mask & PERCEPTION_LOG_SIGHT_EMIT) ? 1 : 0,
           (mask & PERCEPTION_LOG_INBOX) ? 1 : 0,
           (mask & PERCEPTION_LOG_PROCESS) ? 1 : 0);
}

static void handle_set_perception_log(const char* args)
{
    char key_buf[32] = {0};
    int value = -1;
    int parsed = sscanf(args, "%31s %d", key_buf, &value);
    if (parsed < 1) {
        dbgcmd_replyf("usage: set perception_log <all|none|hearing|sight|inbox|process> [0|1]\n");
        return;
    }

    perception_log_key_t key = perception_log_key_from_token(key_buf);
    switch (key) {
        case PERCEPTION_LOG_KEY_ALL:
            perception_debug_set_logging_mask(PERCEPTION_LOG_ALL);
            break;
        case PERCEPTION_LOG_KEY_NONE:
            perception_debug_set_logging_mask(0u);
            break;
        case PERCEPTION_LOG_KEY_HEARING:
        case PERCEPTION_LOG_KEY_SIGHT:
        case PERCEPTION_LOG_KEY_INBOX:
        case PERCEPTION_LOG_KEY_PROCESS: {
            if (parsed < 2 || (value != 0 && value != 1)) {
                dbgcmd_replyf("usage: set perception_log %s <0|1>\n", key_buf);
                return;
            }
            perception_log_flags_t category = PERCEPTION_LOG_HEARING_QUEUE;
            if (!perception_log_category_from_key(key, &category)) {
                dbgcmd_replyf("perception_log: unknown category '%s'\n", key_buf);
                return;
            }
            perception_debug_set_category(category, value != 0);
            break;
        }
        default:
            dbgcmd_replyf("usage: set perception_log <all|none|hearing|sight|inbox|process> [0|1]\n");
            return;
    }

    print_perception_log_mask(perception_debug_get_logging_mask());
}

static void handle_get_perception_log(const char* args)
{
    (void)args;
    print_perception_log_mask(perception_debug_get_logging_mask());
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

typedef enum {
    AI_LOG_KEY_INVALID = 0,
    AI_LOG_KEY_ALL,
    AI_LOG_KEY_NONE,
    AI_LOG_KEY_FACTS,
    AI_LOG_KEY_TRANSITION,
    AI_LOG_KEY_INTERRUPT,
    AI_LOG_KEY_TASK,
    AI_LOG_KEY_POLICY,
    AI_LOG_KEY_ACTION,
} ai_log_key_t;

static ai_log_key_t ai_log_key_from_token(const char* token)
{
    if (!token) return AI_LOG_KEY_INVALID;
    if (strcasecmp(token, "all") == 0) return AI_LOG_KEY_ALL;
    if (strcasecmp(token, "none") == 0 || strcasecmp(token, "off") == 0) return AI_LOG_KEY_NONE;
    if (strcasecmp(token, "facts") == 0 || strcasecmp(token, "fact") == 0) return AI_LOG_KEY_FACTS;
    if (strcasecmp(token, "transition") == 0 || strcasecmp(token, "fsm") == 0) return AI_LOG_KEY_TRANSITION;
    if (strcasecmp(token, "interrupt") == 0 || strcasecmp(token, "arb") == 0) return AI_LOG_KEY_INTERRUPT;
    if (strcasecmp(token, "task") == 0) return AI_LOG_KEY_TASK;
    if (strcasecmp(token, "policy") == 0) return AI_LOG_KEY_POLICY;
    if (strcasecmp(token, "action") == 0) return AI_LOG_KEY_ACTION;
    return AI_LOG_KEY_INVALID;
}

static bool ai_log_category_from_key(ai_log_key_t key, ai_log_flags_t* out_category)
{
    if (!out_category) return false;
    switch (key) {
        case AI_LOG_KEY_FACTS:
            *out_category = AI_LOG_FACT_CHANGES;
            return true;
        case AI_LOG_KEY_TRANSITION:
            *out_category = AI_LOG_TRANSITION;
            return true;
        case AI_LOG_KEY_INTERRUPT:
            *out_category = AI_LOG_INTERRUPT;
            return true;
        case AI_LOG_KEY_TASK:
            *out_category = AI_LOG_TASK;
            return true;
        case AI_LOG_KEY_POLICY:
            *out_category = AI_LOG_POLICY;
            return true;
        case AI_LOG_KEY_ACTION:
            *out_category = AI_LOG_ACTION;
            return true;
        default:
            return false;
    }
}

static void print_ai_log_mask(uint32_t mask)
{
    dbgcmd_replyf("ai_log: mask=%u [facts=%d transition=%d interrupt=%d task=%d policy=%d]\n",
           mask,
           (mask & AI_LOG_FACT_CHANGES) ? 1 : 0,
           (mask & AI_LOG_TRANSITION) ? 1 : 0,
           (mask & AI_LOG_INTERRUPT) ? 1 : 0,
           (mask & AI_LOG_TASK) ? 1 : 0,
           (mask & AI_LOG_POLICY) ? 1 : 0);
}

static void handle_set_ai_log_v2(const char* args)
{
    char key_buf[32] = {0};
    int value = -1;
    int parsed = sscanf(args, "%31s %d", key_buf, &value);
    if (parsed < 1) {
        dbgcmd_replyf("usage: set ai_log <all|none|facts|transition|interrupt|task|policy|action> [0|1]\n");
        return;
    }

    ai_log_key_t key = ai_log_key_from_token(key_buf);
    switch (key) {
        case AI_LOG_KEY_ALL:
            ai_debug_set_logging_mask(AI_LOG_ALL);
            break;
        case AI_LOG_KEY_NONE:
            ai_debug_set_logging_mask(0u);
            break;
        case AI_LOG_KEY_FACTS:
        case AI_LOG_KEY_TRANSITION:
        case AI_LOG_KEY_INTERRUPT:
        case AI_LOG_KEY_TASK:
        case AI_LOG_KEY_POLICY:
        case AI_LOG_KEY_ACTION: {
            if (parsed < 2 || (value != 0 && value != 1)) {
                dbgcmd_replyf("usage: set ai_log %s <0|1>\n", key_buf);
                return;
            }
            ai_log_flags_t category = AI_LOG_FACT_CHANGES;
            if (!ai_log_category_from_key(key, &category)) {
                dbgcmd_replyf("ai_log: unknown category '%s'\n", key_buf);
                return;
            }
            ai_debug_set_category(category, value != 0);
            break;
        }
        default:
            dbgcmd_replyf("usage: set ai_log <all|none|facts|transition|interrupt|task|policy|action> [0|1]\n");
            return;
    }

    print_ai_log_mask(ai_debug_get_logging_mask());
}

static void handle_get_ai_log_v2(const char* args)
{
    (void)args;
    print_ai_log_mask(ai_debug_get_logging_mask());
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

void debug_command_register_ai_state(void)
{
    dbgcmd_register_get("ai_state", handle_get_ai_state);
    dbgcmd_register_set("ai_state", handle_set_ai_state);
    dbgcmd_register_run("ai_list", handle_run_ai_list);
    dbgcmd_register_set("ai_log", handle_set_ai_log_v2);
    dbgcmd_register_get("ai_log", handle_get_ai_log_v2);
    dbgcmd_register_set("perception_log", handle_set_perception_log);
    dbgcmd_register_get("perception_log", handle_get_perception_log);
    dbgcmd_register_set("direction_test", handle_set_direction_test);
    dbgcmd_register_get("direction_test", handle_get_direction_test);
    dbgcmd_register_run("add_perception_event", handle_run_add_perception_event);
}

#endif
