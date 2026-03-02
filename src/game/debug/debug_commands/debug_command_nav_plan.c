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
   nav_target — click-to-place navigation goal for a named entity
   Usage:
     set nav_target chaser     (activate; subsequent LMB click sets goal)
     set nav_target off        (deactivate)
     get nav_target            (print current target)
   ============================================================ */

static ecs_entity_t g_nav_target_entity = { .idx = UINT32_MAX, .gen = 0 };
static bool         g_nav_target_active = false;
typedef enum {
    NAV_TARGET_MODE_POINT = 0,
    NAV_TARGET_MODE_ROOM  = 1,
} nav_target_mode_t;
static nav_target_mode_t g_nav_target_mode = NAV_TARGET_MODE_POINT;
static nav_goal_rule_t   g_nav_target_goal_rule = NAV_GOAL_EXACT_POINT;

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

/* Print all alive entities that have NAV_PLAN (+ optionally AI_STATE). */
static void nav_target_list_candidates(void)
{
    dbgcmd_replyf("nav_target: entities with NAV_PLAN:\n");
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

static void handle_set_nav_target(const char* args)
{
    const char* p = skip_ws(args);

    /* Allow "off" / "0" / empty to deactivate. */
    if (p[0] == '\0' || p[0] == '0' ||
        (p[0] == 'o' && p[1] == 'f' && p[2] == 'f')) {
        g_nav_target_active = false;
        g_nav_target_entity = (ecs_entity_t){ .idx = UINT32_MAX, .gen = 0 };
        g_nav_target_goal_rule = NAV_GOAL_EXACT_POINT;
        dbgcmd_replyf("nav_target: off\n");
        ui_toast(2.0f, "nav_target: off");
        return;
    }

    ecs_entity_t e = ecs_null();
    if (!get_handle(&p, &e)) {
        dbgcmd_replyf("nav_target: name not found — usage: set nav_target <entity_name|idx gen|off> [exact|near]\n");
        nav_target_list_candidates();
        return;
    }

    nav_goal_rule_t parsed_rule = NAV_GOAL_EXACT_POINT;
    const char* opt = skip_ws(p);
    if (opt && opt[0] != '\0') {
        char rule_buf[48] = {0};
        if (sscanf(opt, "%47s", rule_buf) != 1
            || !nav_goal_rule_parse_token(rule_buf, &parsed_rule)) {
            dbgcmd_replyf("nav_target: invalid rule '%s' (valid: exact, near)\n", rule_buf);
            return;
        }
    }

    int idx = ent_index_checked(e);
    if (idx < 0) {
        dbgcmd_replyf("nav_target: entity not found\n");
        nav_target_list_candidates();
        return;
    }
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAV_PLAN)) == 0) {
        dbgcmd_replyf("nav_target: entity has no NAV_PLAN component\n");
        nav_target_list_candidates();
        return;
    }

    g_nav_target_entity = e;
    g_nav_target_active = true;
    g_nav_target_goal_rule = parsed_rule;

    const char* label = "(unnamed)";
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAME)) && cmp_name[idx].name[0])
        label = cmp_name[idx].name;

    dbgcmd_replyf("nav_target: tracking '%s' — LMB to set goal (%s)\n",
                  label, nav_goal_rule_str(g_nav_target_goal_rule));
    ui_toast(3.0f, "nav_target: '%s' (%s)", label, nav_goal_rule_str(g_nav_target_goal_rule));
}

static void handle_get_nav_target(const char* args)
{
    (void)args;
    if (!g_nav_target_active) {
        dbgcmd_replyf("nav_target: off\n");
        return;
    }
    int idx = ent_index_checked(g_nav_target_entity);
    if (idx < 0) {
        dbgcmd_replyf("nav_target: off (entity gone)\n");
        g_nav_target_active = false;
        return;
    }
    const char* label = "(unnamed)";
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAME)) && cmp_name[idx].name[0])
        label = cmp_name[idx].name;
    dbgcmd_replyf("nav_target: tracking '%s' (%u:%u) rule=%s\n",
           label, g_nav_target_entity.idx, g_nav_target_entity.gen,
           nav_goal_rule_str(g_nav_target_goal_rule));
}

static void handle_set_nav_target_mode(const char* args)
{
    char mode[16] = {0};
    if (sscanf(args, "%15s", mode) != 1) {
        dbgcmd_replyf("usage: set nav_target_mode <point|room>\n");
        return;
    }

    if (strcmp(mode, "point") == 0) {
        g_nav_target_mode = NAV_TARGET_MODE_POINT;
        dbgcmd_replyf("nav_target_mode: point\n");
        ui_toast(2.0f, "nav_target_mode: point");
        return;
    }
    if (strcmp(mode, "room") == 0) {
        g_nav_target_mode = NAV_TARGET_MODE_ROOM;
        dbgcmd_replyf("nav_target_mode: room\n");
        ui_toast(2.0f, "nav_target_mode: room");
        return;
    }

    dbgcmd_replyf("usage: set nav_target_mode <point|room>\n");
}

static void handle_get_nav_target_mode(const char* args)
{
    (void)args;
    dbgcmd_replyf("nav_target_mode: %s\n",
           g_nav_target_mode == NAV_TARGET_MODE_ROOM ? "room" : "point");
}

/* Called each input frame; applies a click as a nav goal for the tracked entity.
   Navigation is always hierarchical: sense → FSM → nav_plan → nav_intent.
   If the entity has an AI state component (CMP_AI_STATE), the click drives the
   FSM by writing the target into cmp_ai_state and forcing AI_STATE_INVESTIGATING.
   The FSM then calls ai_plan_goal_room_aware every frame, which in turn drives
   the nav_plan layer properly.  Without CMP_AI_STATE the goal is pushed directly
   into nav_plan (e.g. pure nav test entities with no AI brain). */
static void sys_nav_target_input(const input_t* in)
{
    if (!g_nav_target_active) return;

    int idx = ent_index_checked(g_nav_target_entity);
    if (idx < 0) {
        g_nav_target_active = false;
        return;
    }
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAV_PLAN)) == 0) {
        g_nav_target_active = false;
        return;
    }

    if (!input_pressed(in, ACT_MOUSE_L)) return;

    float world_x = 0.0f, world_y = 0.0f;
    renderer_screen_to_world(in->mouse.x, in->mouse.y, &world_x, &world_y);

    room_id_t goal_room = ROOM_ID_INVALID;
    world_areas_point_kind_t gk =
        world_areas_room_at_point(world_x, world_y, &goal_room);
    if (gk == WORLD_AREAS_POINT_IN_DOOR) {
        const area_door_t* d = world_areas_door_at_point(world_x, world_y);
        goal_room = d ? d->room_a : ROOM_ID_INVALID;
    }

    if (goal_room < 0) {
        dbgcmd_replyf("nav_target: click position (%.0f,%.0f) is outside all rooms\n",
               world_x, world_y);
        ui_toast(1.5f, "nav_target: outside rooms");
        return;
    }

    const char* label = "(unnamed)";
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAME)) && cmp_name[idx].name[0])
        label = cmp_name[idx].name;

    location_point_t loc = (g_nav_target_mode == NAV_TARGET_MODE_ROOM)
        ? location_point_room_only(goal_room)
        : location_point_room(goal_room, world_x, world_y);

    float rx = 0.0f, ry = 0.0f;
    (void)location_point_resolve_for_nav(&loc, &rx, &ry);

    /* If the entity has an AI brain, drive it through the FSM rather than
       writing directly to nav_plan.  The FSM owns the nav_plan goal every
       frame (idle/suspicious clears it, etc.), so we must tell the FSM what
       to do — otherwise our goal is erased within the same physics tick. */
    if ((ecs_mask[idx] & (CMP_MASK(CMP_AI_STATE) | CMP_MASK(CMP_AI_FACTS))) ==
                         (CMP_MASK(CMP_AI_STATE) | CMP_MASK(CMP_AI_FACTS))) {
        cmp_ai_state_t* ai    = &cmp_ai_state[idx];
        cmp_ai_facts_t* facts = &cmp_ai_facts[idx];

        /* Write the target the FSM will chase. */
        facts->target       = loc;
        facts->target_valid = true;
        facts->seen_timer   = 0.0f;

        /* Request an INVESTIGATING interrupt via the arbitration slot so the
           FSM (the sole state writer) handles the transition next tick. */
        ai->arb.interrupt_pending    = true;
        ai->arb.interrupt_target     = AI_STATE_INVESTIGATING;
        ai->arb.interrupt_nav_target = loc;
        ai->arb.interrupt_nav_valid  = true;
        ai->arb.interrupt_timeout    = 120.0f;

        cmp_nav_plan_set_goal_with_rule(g_nav_target_entity, loc, g_nav_target_goal_rule);

        dbgcmd_replyf("nav_target: drove FSM of '%s' to INVESTIGATING room %d (%s resolved %.0f,%.0f)\n",
               label, goal_room,
               g_nav_target_mode == NAV_TARGET_MODE_ROOM ? "room" : "point",
               rx, ry);
        ui_toast(2.0f, "nav_target '%s' -> room %d (%s)",
                 label, goal_room,
                 g_nav_target_mode == NAV_TARGET_MODE_ROOM ? "room" : "point");
        return;
    }

    /* Fallback for entities with nav_plan but no AI state (pure nav test). */
    cmp_nav_plan_set_goal_with_rule(g_nav_target_entity, loc, g_nav_target_goal_rule);
    dbgcmd_replyf("nav_target: set goal for '%s' to room %d (%s resolved %.0f, %.0f) rule=%s\n",
           label, goal_room,
           g_nav_target_mode == NAV_TARGET_MODE_ROOM ? "room" : "point",
           rx, ry, nav_goal_rule_str(g_nav_target_goal_rule));
    ui_toast(1.5f, "nav_target '%s' -> room %d (%s)",
             label, goal_room,
             g_nav_target_mode == NAV_TARGET_MODE_ROOM ? "room" : "point");
}

SYSTEMS_ADAPT_INPUT(sys_nav_target_input_adapt, sys_nav_target_input)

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
    dbgcmd_register_set("nav_target", handle_set_nav_target);
    dbgcmd_register_get("nav_target", handle_get_nav_target);
    dbgcmd_register_set("nav_target_mode", handle_set_nav_target_mode);
    dbgcmd_register_get("nav_target_mode", handle_get_nav_target_mode);
}

#endif
