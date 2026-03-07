#include "engine/debug/debug_commands/debug_command_registry.h"
#include "game/ecs/ecs_game.h"
#include "game/ecs/systems/ecs_nav_plan.h"
#include "engine/ecs/ecs_core.h"
#include "engine/services/room_graph/room_graph.h"
#include "engine/world/world_areas.h"
#include "engine/world/world_map.h"
#include "engine/world/world_query.h"
#include "engine/services/navigation/nav_dynamic_occupancy.h"
#include "game/debug/overlays/game_debug_nav_plan_overlay.h"
#include "engine/core/input/input.h"
#include "engine/core/input/input_engine_actions.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/renderer/renderer.h"
#include "engine/services/toast/toast.h"
#include "game/navigation/location_point.h"

#include <stdio.h>
#include <string.h>

#if DEBUG_BUILD

static void handle_get_nav_plan(const char* args)
{
    const char* p = skip_ws(args);
    ecs_entity_t e = ecs_null();
    if (!get_handle(&p, &e)) {
        dbgcmd_replyf("usage: get nav_plan <entity_name|idx gen>\n");
        return;
    }
    int idx = ent_index_checked(e);
    if (idx < 0 || (ecs_mask[idx] & CMP_MASK(CMP_NAV_PLAN)) == 0) {
        dbgcmd_replyf("nav_plan: entity has no NAV_PLAN component\n");
        return;
    }
    const cmp_nav_plan_t* plan = &cmp_nav_plan[idx];
    const location_point_t* g = &plan->strategic_goal;
    dbgcmd_replyf("nav_plan: goal_room=%d goal_pos=%d goal=(%.1f,%.1f) valid=%d step=%d/%d seg=(%.1f,%.1f) seg_active=%d sem_gen=%u\n",
           (int)location_area_room_for_graph(&g->area),
           g->has_position ? 1 : 0,
           g->has_position ? g->x : 0.0f,
           g->has_position ? g->y : 0.0f,
           plan->route_valid ? 1 : 0,
           plan->strategic_step_index, plan->strategic_route.count,
           plan->segment_goal_x, plan->segment_goal_y,
           plan->segment_goal_active ? 1 : 0,
           plan->semantic_gen_snapshot);

    if (plan->route_valid && plan->strategic_route.count > 0) {
        dbgcmd_replyf("  route: ");
        for (int i = 0; i < plan->strategic_route.count; ++i) {
            const room_graph_step_t* s = &plan->strategic_route.steps[i];
            if (i > 0) dbgcmd_replyf(" -> ");
            dbgcmd_replyf("room%d", s->room_id);
            if (s->connector_id >= 0) dbgcmd_replyf("(door%d)", s->connector_id);
        }
        dbgcmd_replyf("\n");
    }
}

static void handle_run_nav_plan_replan(const char* args)
{
    const char* p = skip_ws(args);
    ecs_entity_t e = ecs_null();
    if (!get_handle(&p, &e)) {
        dbgcmd_replyf("usage: run nav_plan_replan <entity_name|idx gen>\n");
        return;
    }
    int idx = ent_index_checked(e);
    if (idx < 0 || (ecs_mask[idx] & CMP_MASK(CMP_NAV_PLAN)) == 0) {
        dbgcmd_replyf("nav_plan_replan: entity has no NAV_PLAN component\n");
        return;
    }
    cmp_nav_plan[idx].route_valid = false;
    dbgcmd_replyf("nav_plan_replan: forced replan for %u:%u\n", e.idx, e.gen);
}

static void handle_set_nav_plan_log(const char* args)
{
    int v = 0;
    if (sscanf(args, "%d", &v) != 1) {
        dbgcmd_replyf("usage: set nav_plan_log <0|1>\n");
        return;
    }
    nav_plan_debug_set_logging(v != 0);
    dbgcmd_replyf("nav_plan_log: %s\n", v != 0 ? "on" : "off");
}

static void handle_get_nav_plan_log(const char* args)
{
    (void)args;
    dbgcmd_replyf("nav_plan_log: %s\n", nav_plan_debug_get_logging() ? "true" : "false");
}

static void handle_get_nav_dynamic_occupancy(const char* args)
{
    (void)args;
    nav_dynamic_occupancy_stats_t stats = {0};
    nav_dynamic_occupancy_get_last_stats(&stats);
    if (!stats.valid) {
        dbgcmd_replyf("nav_dynamic_occupancy: no query built yet\n");
        return;
    }

    dbgcmd_replyf(
        "nav_dynamic_occupancy: self=%d room=%d exit=%d candidates=%d blockers=%d stamped=%d\n",
        stats.self_entity_idx,
        stats.nav_room_id,
        stats.nav_exit_room_id,
        stats.candidate_count,
        stats.blocker_count,
        stats.stamped_subtiles);
}

static void handle_set_show_nav_plan(const char* args)
{
    int v = 0;
    if (sscanf(args, "%d", &v) != 1) {
        dbgcmd_replyf("usage: set show_nav_plan <0|1>\n");
        return;
    }
    game_debug_nav_plan_overlay_set(v != 0);
    dbgcmd_replyf("show_nav_plan: %s\n", v != 0 ? "on" : "off");
}

static void handle_get_show_nav_plan(const char* args)
{
    (void)args;
    dbgcmd_replyf("show_nav_plan: %s\n", game_debug_nav_plan_overlay_get() ? "true" : "false");
}

/* ============================================================
   nav_target      — primary direct command for assigning a nav target
   nav_goal        — convenience command that targets the default nav entity
   nav_target_tool — optional click tool wrapper that forwards LMB clicks
                     into `set nav_target ...`
   ============================================================ */

static ecs_entity_t g_nav_target_tool_entity = { .idx = UINT32_MAX, .gen = 0 };
static bool         g_nav_target_tool_enabled = false;
typedef enum {
    NAV_TARGET_MODE_POINT = 0,
    NAV_TARGET_MODE_ROOM  = 1,
} nav_target_mode_t;
static nav_goal_rule_t   g_nav_target_tool_goal_rule = NAV_GOAL_EXACT_POINT;
static nav_target_mode_t g_nav_target_tool_mode = NAV_TARGET_MODE_POINT;

static const char* nav_goal_rule_str(nav_goal_rule_t rule)
{
    return (rule == NAV_GOAL_REACHABLE_NEAR_POINT) ? "REACHABLE_NEAR_POINT" : "EXACT_POINT";
}

static bool nav_goal_rule_parse_token(const char* token, nav_goal_rule_t* out_rule)
{
    if (!token || !out_rule) return false;
    if (strcmp(token, "exact") == 0 || strcmp(token, "EXACT_POINT") == 0) {
        *out_rule = NAV_GOAL_EXACT_POINT;
        return true;
    }
    if (strcmp(token, "near") == 0
        || strcmp(token, "reachable_near_point") == 0
        || strcmp(token, "REACHABLE_NEAR_POINT") == 0) {
        *out_rule = NAV_GOAL_REACHABLE_NEAR_POINT;
        return true;
    }
    return false;
}

static const char* nav_target_mode_str(nav_target_mode_t mode)
{
    return mode == NAV_TARGET_MODE_ROOM ? "ROOM" : "POINT";
}

static bool nav_target_mode_parse_token(const char* token, nav_target_mode_t* out_mode)
{
    if (!token || !out_mode) return false;
    if (strcmp(token, "point") == 0 || strcmp(token, "POINT") == 0) {
        *out_mode = NAV_TARGET_MODE_POINT;
        return true;
    }
    if (strcmp(token, "room") == 0 || strcmp(token, "ROOM") == 0) {
        *out_mode = NAV_TARGET_MODE_ROOM;
        return true;
    }
    return false;
}

/* Print all alive entities that have NAV_PLAN (+ optionally AI_STATE). */
static void nav_target_list_candidates(void)
{
    dbgcmd_replyf("nav_target_tool: entities with NAV_PLAN:\n");
    int found = 0;
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if (!(ecs_mask[i] & CMP_MASK(CMP_NAV_PLAN))) continue;
        const char* label = "(unnamed)";
        if ((ecs_mask[i] & CMP_MASK(CMP_NAME)) && cmp_name[i].name[0])
            label = cmp_name[i].name;
        const char* has_ai = (ecs_mask[i] & CMP_MASK(CMP_AI_STATE)) ? " [AI]" : "";
        dbgcmd_replyf("  %u:%u  %s%s\n", handle_from_index(i).idx, handle_from_index(i).gen, label, has_ai);
        found++;
    }
    if (!found) dbgcmd_replyf("  (none)\n");
}

static ecs_entity_t nav_target_resolve_default_entity(void)
{
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if (!(ecs_mask[i] & CMP_MASK(CMP_NAV_PLAN))) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_NAME)) && strcmp(cmp_name[i].name, "ai_nav") == 0) {
            return handle_from_index(i);
        }
    }

    ecs_entity_t only = ecs_null();
    int found = 0;
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if (!(ecs_mask[i] & CMP_MASK(CMP_NAV_PLAN))) continue;
        only = handle_from_index(i);
        found++;
        if (found > 1) break;
    }
    if (found == 1) return only;
    return ecs_null();
}

static bool nav_target_try_apply(ecs_entity_t e,
                                 float world_x,
                                 float world_y,
                                 nav_goal_rule_t goal_rule,
                                 nav_target_mode_t target_mode)
{
    int idx = ent_index_checked(e);
    if (idx < 0) {
        dbgcmd_replyf("nav_target: entity not found\n");
        return false;
    }
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAV_PLAN)) == 0) {
        dbgcmd_replyf("nav_target: entity has no NAV_PLAN component\n");
        return false;
    }

    room_id_t goal_room = ROOM_ID_INVALID;
    world_areas_point_kind_t gk =
        world_areas_room_at_point(world_x, world_y, &goal_room);
    if (gk == WORLD_AREAS_POINT_IN_DOOR) {
        const area_door_t* d = world_areas_door_at_point(world_x, world_y);
        goal_room = d ? d->room_a : ROOM_ID_INVALID;
    }

    if (goal_room < 0) {
        dbgcmd_replyf("nav_target: position (%.0f,%.0f) is outside all rooms\n",
               world_x, world_y);
        ui_toast(1.5f, "nav_target: outside rooms");
        return false;
    }

    const char* label = "(unnamed)";
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAME)) && cmp_name[idx].name[0])
        label = cmp_name[idx].name;

    location_point_t loc = (target_mode == NAV_TARGET_MODE_ROOM)
        ? location_point_room_only(goal_room)
        : location_point_room(goal_room, world_x, world_y);

    float rx = 0.0f, ry = 0.0f;
    (void)location_point_resolve_for_nav(&loc, &rx, &ry);

    if ((ecs_mask[idx] & (CMP_MASK(CMP_AI_STATE) | CMP_MASK(CMP_AI_FACTS) |
                          CMP_MASK(CMP_AI_TASK) | CMP_MASK(CMP_AI_TASK_META))) ==
                         (CMP_MASK(CMP_AI_STATE) | CMP_MASK(CMP_AI_FACTS) |
                          CMP_MASK(CMP_AI_TASK) | CMP_MASK(CMP_AI_TASK_META))) {
        cmp_ai_task_meta_t* meta = &cmp_ai_task_meta[idx];

        cmp_ai_task[idx].basic.type = AI_TASK_INVESTIGATE;
        cmp_ai_task[idx].basic.goal = loc;
        cmp_ai_task[idx].basic.goal_valid = true;
        meta->status = AI_TASK_STATUS_IDLE;
        meta->next_task = AI_TASK_NONE;
        meta->next_task_valid = false;

        cmp_nav_plan_set_goal_with_rule(e, loc, goal_rule);

        dbgcmd_replyf("nav_target: set AI task of '%s' to INVESTIGATE room %d (%s resolved %.0f,%.0f) rule=%s\n",
               label, goal_room,
               target_mode == NAV_TARGET_MODE_ROOM ? "room" : "point",
               rx, ry, nav_goal_rule_str(goal_rule));
        ui_toast(2.0f, "nav_target '%s' -> room %d (%s)",
                 label, goal_room,
                 target_mode == NAV_TARGET_MODE_ROOM ? "room" : "point");
        return true;
    }

    cmp_nav_plan_set_goal_with_rule(e, loc, goal_rule);
    dbgcmd_replyf("nav_target: set goal for '%s' to room %d (%s resolved %.0f, %.0f) rule=%s\n",
           label, goal_room,
           target_mode == NAV_TARGET_MODE_ROOM ? "room" : "point",
           rx, ry, nav_goal_rule_str(goal_rule));
    ui_toast(1.5f, "nav_target '%s' -> room %d (%s)",
             label, goal_room,
             target_mode == NAV_TARGET_MODE_ROOM ? "room" : "point");
    return true;
}

static void handle_set_nav_target(const char* args)
{
    const char* p = skip_ws(args);
    ecs_entity_t e = ecs_null();
    if (!get_handle(&p, &e)) {
        dbgcmd_replyf("usage: set nav_target <entity_name|idx gen> <exact|near> <room|point> <x> <y>\n");
        nav_target_list_candidates();
        return;
    }

    char rule_buf[48] = {0};
    char mode_buf[48] = {0};
    float world_x = 0.0f;
    float world_y = 0.0f;
    int consumed = 0;
    p = skip_ws(p);
    if (!p || sscanf(p, "%47s %47s %f %f%n", rule_buf, mode_buf, &world_x, &world_y, &consumed) != 4) {
        dbgcmd_replyf("usage: set nav_target <entity_name|idx gen> <exact|near> <room|point> <x> <y>\n");
        return;
    }

    nav_goal_rule_t goal_rule = NAV_GOAL_EXACT_POINT;
    if (!nav_goal_rule_parse_token(rule_buf, &goal_rule)) {
        dbgcmd_replyf("nav_target: invalid rule '%s' (valid: exact, near)\n", rule_buf);
        return;
    }

    nav_target_mode_t target_mode = NAV_TARGET_MODE_POINT;
    if (!nav_target_mode_parse_token(mode_buf, &target_mode)) {
        dbgcmd_replyf("nav_target: invalid mode '%s' (valid: room, point)\n", mode_buf);
        return;
    }

    (void)consumed;
    (void)nav_target_try_apply(e, world_x, world_y, goal_rule, target_mode);
}

static void handle_set_nav_goal(const char* args)
{
    const char* p = skip_ws(args);
    char rule_buf[48] = {0};
    char mode_buf[48] = {0};
    float world_x = 0.0f;
    float world_y = 0.0f;
    int consumed = 0;

    if (!p || sscanf(p, "%47s %47s %f %f%n", rule_buf, mode_buf, &world_x, &world_y, &consumed) != 4) {
        dbgcmd_replyf("usage: set nav_goal <exact|near> <room|point> <x> <y>\n");
        return;
    }

    nav_goal_rule_t goal_rule = NAV_GOAL_EXACT_POINT;
    if (!nav_goal_rule_parse_token(rule_buf, &goal_rule)) {
        dbgcmd_replyf("nav_goal: invalid rule '%s' (valid: exact, near)\n", rule_buf);
        return;
    }

    nav_target_mode_t target_mode = NAV_TARGET_MODE_POINT;
    if (!nav_target_mode_parse_token(mode_buf, &target_mode)) {
        dbgcmd_replyf("nav_goal: invalid mode '%s' (valid: room, point)\n", mode_buf);
        return;
    }

    ecs_entity_t e = nav_target_resolve_default_entity();
    if (ent_index_checked(e) < 0) {
        dbgcmd_replyf("nav_goal: no default NAV_PLAN entity selected\n");
        dbgcmd_replyf("  try: set nav_target <entity_name|idx gen> <exact|near> <room|point> <x> <y>\n");
        nav_target_list_candidates();
        return;
    }

    (void)consumed;
    (void)nav_target_try_apply(e, world_x, world_y, goal_rule, target_mode);
}

static void handle_set_nav_target_tool(const char* args)
{
    const char* p = skip_ws(args);

    if (p[0] == '\0' || p[0] == '0' ||
        (p[0] == 'o' && p[1] == 'f' && p[2] == 'f')) {
        g_nav_target_tool_enabled = false;
        g_nav_target_tool_entity = (ecs_entity_t){ .idx = UINT32_MAX, .gen = 0 };
        g_nav_target_tool_goal_rule = NAV_GOAL_EXACT_POINT;
        g_nav_target_tool_mode = NAV_TARGET_MODE_POINT;
        dbgcmd_replyf("nav_target_tool: off\n");
        ui_toast(2.0f, "nav_target_tool: off");
        return;
    }

    ecs_entity_t e = ecs_null();
    if (!get_handle(&p, &e)) {
        dbgcmd_replyf("nav_target_tool: name not found — usage: set nav_target_tool <entity_name|idx gen|off> [exact|near] [room|point]\n");
        nav_target_list_candidates();
        return;
    }

    nav_goal_rule_t parsed_rule = NAV_GOAL_EXACT_POINT;
    nav_target_mode_t parsed_mode = NAV_TARGET_MODE_POINT;
    const char* opt = skip_ws(p);
    if (opt && opt[0] != '\0') {
        char rule_buf[48] = {0};
        if (sscanf(opt, "%47s", rule_buf) != 1
            || !nav_goal_rule_parse_token(rule_buf, &parsed_rule)) {
            dbgcmd_replyf("nav_target_tool: invalid rule '%s' (valid: exact, near)\n", rule_buf);
            return;
        }
        opt = skip_ws(opt + strlen(rule_buf));
    }
    if (opt && opt[0] != '\0') {
        char mode_buf[48] = {0};
        if (sscanf(opt, "%47s", mode_buf) != 1
            || !nav_target_mode_parse_token(mode_buf, &parsed_mode)) {
            dbgcmd_replyf("nav_target_tool: invalid mode '%s' (valid: room, point)\n", mode_buf);
            return;
        }
    }

    int idx = ent_index_checked(e);
    if (idx < 0) {
        dbgcmd_replyf("nav_target_tool: entity not found\n");
        nav_target_list_candidates();
        return;
    }
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAV_PLAN)) == 0) {
        dbgcmd_replyf("nav_target_tool: entity has no NAV_PLAN component\n");
        nav_target_list_candidates();
        return;
    }

    g_nav_target_tool_entity = e;
    g_nav_target_tool_enabled = true;
    g_nav_target_tool_goal_rule = parsed_rule;
    g_nav_target_tool_mode = parsed_mode;

    const char* label = "(unnamed)";
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAME)) && cmp_name[idx].name[0])
        label = cmp_name[idx].name;

    dbgcmd_replyf("nav_target_tool: tracking '%s' — LMB forwards to set nav_target (%s %s)\n",
                  label,
                  nav_goal_rule_str(g_nav_target_tool_goal_rule),
                  nav_target_mode_str(g_nav_target_tool_mode));
    ui_toast(3.0f, "nav_target_tool: '%s' (%s %s)",
             label,
             nav_goal_rule_str(g_nav_target_tool_goal_rule),
             nav_target_mode_str(g_nav_target_tool_mode));
}

static void handle_get_nav_target_tool(const char* args)
{
    (void)args;
    if (!g_nav_target_tool_enabled) {
        dbgcmd_replyf("nav_target_tool: off\n");
        return;
    }
    int idx = ent_index_checked(g_nav_target_tool_entity);
    if (idx < 0) {
        dbgcmd_replyf("nav_target_tool: off (entity gone)\n");
        g_nav_target_tool_enabled = false;
        return;
    }
    const char* label = "(unnamed)";
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAME)) && cmp_name[idx].name[0])
        label = cmp_name[idx].name;
    dbgcmd_replyf("nav_target_tool: tracking '%s' (%u:%u) rule=%s\n",
           label, g_nav_target_tool_entity.idx, g_nav_target_tool_entity.gen,
           nav_goal_rule_str(g_nav_target_tool_goal_rule));
    dbgcmd_replyf("nav_target_tool: click mode=%s\n", nav_target_mode_str(g_nav_target_tool_mode));
}

/* Called each input frame; captures LMB and forwards the world-space click
   into the standalone `set nav_target ...` command. */
static void sys_nav_target_tool_input(const input_t* in)
{
    if (!g_nav_target_tool_enabled) return;

    int idx = ent_index_checked(g_nav_target_tool_entity);
    if (idx < 0) {
        g_nav_target_tool_enabled = false;
        return;
    }
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAV_PLAN)) == 0) {
        g_nav_target_tool_enabled = false;
        return;
    }

    if (!input_pressed(in, ACT_MOUSE_L)) return;

    float world_x = 0.0f, world_y = 0.0f;
    renderer_screen_to_world(in->mouse.x, in->mouse.y, &world_x, &world_y);

    char cmd[128];
    snprintf(cmd, sizeof(cmd),
             "set nav_target %u %u %s %s %.2f %.2f",
             g_nav_target_tool_entity.idx,
             g_nav_target_tool_entity.gen,
             g_nav_target_tool_goal_rule == NAV_GOAL_REACHABLE_NEAR_POINT ? "near" : "exact",
             g_nav_target_tool_mode == NAV_TARGET_MODE_ROOM ? "room" : "point",
             world_x, world_y);
    debug_command(cmd);
}

SYSTEMS_ADAPT_INPUT(sys_nav_target_tool_input_adapt, sys_nav_target_tool_input)

/* door_phase2 is now per-entity in cmp_nav_plan_t.two_phase_door */

void debug_command_register_nav_plan(void)
{
    dbgcmd_register_get("nav_plan", handle_get_nav_plan);
    dbgcmd_register_run("nav_plan_replan", handle_run_nav_plan_replan);
    dbgcmd_register_set("nav_plan_log", handle_set_nav_plan_log);
    dbgcmd_register_get("nav_plan_log", handle_get_nav_plan_log);
    dbgcmd_register_get("nav_dynamic_occupancy", handle_get_nav_dynamic_occupancy);
    dbgcmd_register_set("show_nav_plan", handle_set_show_nav_plan);
    dbgcmd_register_get("show_nav_plan", handle_get_show_nav_plan);
    dbgcmd_register_set("nav_goal", handle_set_nav_goal);
    dbgcmd_register_set("nav_target", handle_set_nav_target);
    dbgcmd_register_set("nav_target_tool", handle_set_nav_target_tool);
    dbgcmd_register_get("nav_target_tool", handle_get_nav_target_tool);
}

#endif
