#include "engine/debug/debug_commands/debug_command_registry.h"
#include "game/ecs/ecs_game.h"
#include "game/perception/perception_debug.h"
#include "engine/ecs/ecs_core.h"
#include "engine/world/world_areas.h"
#include "game/navigation/location_point.h"

#include <stdio.h>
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
    const cmp_ai_state_t* ai = &cmp_ai_state[idx];
    const char* ent_name = "(unnamed)";
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAME)) && cmp_name[idx].name[0])
        ent_name = cmp_name[idx].name;
    int room = debug_room_at_entity_pos(cmp_pos[idx].x, cmp_pos[idx].y);
    dbgcmd_replyf("ai_state %s: state=%s prev=%s timer=%.1fs room=%d home_room=%d home=(%.0f,%.0f) see_player=%d last_seen_room=%d target_room=%d target_pos=%d target=(%.0f,%.0f)\n",
           ent_name,
           ai_state_name_str(ai->state),
           ai_state_name_str(ai->prev_state),
           ai->state_timer,
           room,
           ai->home_room,
           ai->home_x, ai->home_y,
           ai->can_see_player ? 1 : 0,
           ai->last_seen_room,
           (int)location_area_room_for_graph(&ai->target.area),
           ai->target.has_position ? 1 : 0,
           ai->target.has_position ? ai->target.x : 0.0f,
           ai->target.has_position ? ai->target.y : 0.0f);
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

static void handle_set_ai_log(const char* args)
{
    int v = 0;
    if (sscanf(args, "%d", &v) != 1) {
        dbgcmd_replyf("usage: set ai_log <0|1>\n");
        return;
    }
    ai_debug_set_logging(v != 0);
    dbgcmd_replyf("ai_log: %s (covers chaser + FSM + nav_plan segment)\n",
           v != 0 ? "on" : "off");
}

static void handle_get_ai_log(const char* args)
{
    (void)args;
    dbgcmd_replyf("ai_log: %s\n", ai_debug_get_logging() ? "true" : "false");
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

void debug_command_register_ai_state(void)
{
    dbgcmd_register_get("ai_state", handle_get_ai_state);
    dbgcmd_register_set("ai_state", handle_set_ai_state);
    dbgcmd_register_run("ai_list", handle_run_ai_list);
    dbgcmd_register_set("ai_log", handle_set_ai_log);
    dbgcmd_register_get("ai_log", handle_get_ai_log);
    dbgcmd_register_set("perception_log", handle_set_perception_log);
    dbgcmd_register_get("perception_log", handle_get_perception_log);
    dbgcmd_register_set("direction_test", handle_set_direction_test);
    dbgcmd_register_get("direction_test", handle_get_direction_test);
}

#endif
