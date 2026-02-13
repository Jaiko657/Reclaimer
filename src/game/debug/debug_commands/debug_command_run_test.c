#include "engine/debug/debug_commands/debug_command_registry.h"

#if DEBUG_BUILD

#include "engine/ecs/ecs_core.h"
#include "engine/services/navigation/navigation.h"
#include "engine/world/world_areas.h"
#include "engine/world/world_query.h"
#include "game/ecs/ecs_game.h"
#include "game/navigation/nav_location.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

/* Shared default for navtest + nav_walk_probe entity collision probe. */
#define NAVTEST_ENTITY_NAME "chaser_start"

typedef struct {
    int room_id;
    int exit_room_id;
} nav_probe_room_ctx_t;

static bool nav_probe_walkable_scoped(float cx, float cy, float hx, float hy, void* user)
{
    const nav_probe_room_ctx_t* ctx = (const nav_probe_room_ctx_t*)user;
    if (!world_is_walkable_rect_px(cx, cy, hx, hy))
        return false;
    if (ctx->room_id < 0)
        return true;
    int cell_room = world_areas_room_id_for_nav_walk(cx, cy);
    return world_areas_nav_scoped_room_allows(ctx->room_id, ctx->exit_room_id, cell_room);
}

static void nav_probe_print_subtile_bounds(float x, float y)
{
    int tiles_w = 0, tiles_h = 0;
    int ss = world_subtile_size();
    int tile_px = world_tile_size();
    if (ss <= 0 || tile_px <= 0 || tile_px % ss != 0) {
        printf("nav_walk_probe: subtile: invalid tile/subtile config (ss=%d tile_px=%d)\n", ss, tile_px);
        return;
    }
    if (!world_size_tiles(&tiles_w, &tiles_h)) {
        printf("nav_walk_probe: subtile: world_size_tiles failed\n");
        return;
    }
    int subtiles_per_tile = tile_px / ss;
    int grid_w = tiles_w * subtiles_per_tile;
    int grid_h = tiles_h * subtiles_per_tile;
    int sx = (int)floorf(x / (float)ss);
    int sy = (int)floorf(y / (float)ss);
    int in_bounds = (sx >= 0 && sy >= 0 && sx < grid_w && sy < grid_h) ? 1 : 0;
    printf("nav_walk_probe: subtile cell (%d,%d)  grid %dx%d  in_bounds=%d\n",
           sx, sy, grid_w, grid_h, in_bounds);
}

static void nav_probe_print_point(const char* label, float wx, float wy,
                                  float hx, float hy, int nav_room_id, int exit_room_id)
{
    room_id_t rid = ROOM_ID_INVALID;
    world_areas_point_kind_t k = world_areas_room_at_point(wx, wy, &rid);
    int cell_room = world_areas_room_id_for_nav_walk(wx, wy);
    bool walk = world_is_walkable_rect_px(wx, wy, hx, hy);
    bool allow = world_areas_nav_scoped_room_allows(nav_room_id, exit_room_id, cell_room);
    nav_probe_room_ctx_t ctx = { nav_room_id, exit_room_id };
    bool scoped = nav_probe_walkable_scoped(wx, wy, hx, hy, &ctx);

    printf("nav_walk_probe: --- %s (%.1f, %.1f) hx=%.2f hy=%.2f ---\n", label, wx, wy, hx, hy);
    printf("nav_walk_probe: kind=%s rect_room=%d nav_walk_id=%d\n",
           world_areas_point_kind_str(k),
           rid >= 0 ? (int)rid : -1,
           cell_room);
    printf("nav_walk_probe: world_is_walkable_rect_px=%d\n", walk ? 1 : 0);
    printf("nav_walk_probe: nav_scoped_allows(nav=%d exit=%d for cell_room)=%d\n",
           nav_room_id, exit_room_id, allow ? 1 : 0);
    printf("nav_walk_probe: A* start predicate (walk + scope)=%d\n", scoped ? 1 : 0);
    nav_probe_print_subtile_bounds(wx, wy);
}

static void nav_probe_col_extents(int idx, float* hx, float* hy)
{
    *hx = 0.0f;
    *hy = 0.0f;
    if (idx >= 0 && (ecs_mask[idx] & CMP_MASK(CMP_COL)) != 0) {
        *hx = cmp_col[idx].hx;
        *hy = cmp_col[idx].hy;
    }
}

static void nav_probe_trim_end(char* s)
{
    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1]))
        s[--n] = '\0';
}

/* If the last token is "nocoll", remove it and return true (use hx=hy=0 for walk/A*). */
static bool nav_probe_strip_nocoll(char* s)
{
    nav_probe_trim_end(s);
    size_t n = strlen(s);
    const char suf[] = "nocoll";
    const size_t sl = sizeof(suf) - 1;
    if (n < sl)
        return false;
    if (strncmp(s + n - sl, suf, sl) != 0)
        return false;
    if (n > sl && !isspace((unsigned char)s[n - sl - 1]))
        return false;
    s[n - sl] = '\0';
    nav_probe_trim_end(s);
    return true;
}

/* Diagnose why scoped A* returns INVALID_QUERY / UNREACHABLE for the same inputs as nav_intent.
 *
 * Point mode (one world position):
 *   run nav_walk_probe <wx> <wy> <nav_room_id> <exit_room_id> [entity_name] [nocoll]
 *
 * Path mode (start → goal, same scoped query as gameplay):
 *   run nav_walk_probe <sx> <sy> <gx> <gy> <nav_room_id> <exit_room_id> [entity_name] [nocoll]
 *
 * Trailing nocoll: use hx=hy=0 (subtile center probe), ignoring entity AABB.
 * entity_name defaults to chaser_start when not using nocoll-only path form. */
static void handle_run_nav_walk_probe(const char* args)
{
    float a = 0.0f, b = 0.0f, c = 0.0f, d = 0.0f;
    int nav_r = 0, exit_r = 0;
    char namebuf[64] = "";
    char work[512];

    const char* p = skip_ws(args);
    if (strlen(p) >= sizeof work) {
        printf("nav_walk_probe: args too long\n");
        return;
    }
    snprintf(work, sizeof work, "%s", p);
    bool nocoll = nav_probe_strip_nocoll(work);
    const char* parse = work;

    /* Path mode requires six numeric fields; four floats + two ints alone would mis-read
       point mode "wx wy nav exit" as four floats. sscanf returns 4 in that case. */
    namebuf[0] = '\0';
    int n_path = sscanf(parse, "%f %f %f %f %d %d %63s", &a, &b, &c, &d, &nav_r, &exit_r, namebuf);

    float hx = 0.0f, hy = 0.0f;
    ecs_entity_t e = ecs_null();

    if (n_path >= 6) {
        if (nocoll) {
            printf("nav_walk_probe: nocoll — hx=0 hy=0 (point/subtile center, not entity collider)\n");
        } else {
            const char* ent_name = NAVTEST_ENTITY_NAME;
            if (n_path >= 7 && namebuf[0] != '\0')
                ent_name = namebuf;
            const char* namep = ent_name;
            if (get_handle(&namep, &e)) {
                int idx = ent_index_checked(e);
                nav_probe_col_extents(idx, &hx, &hy);
                printf("nav_walk_probe: collision half-extents from '%s': hx=%.2f hy=%.2f\n",
                       ent_name, hx, hy);
            } else {
                printf("nav_walk_probe: entity '%s' not found — using hx=hy=0 for walk probe\n", ent_name);
            }
        }

        printf("nav_walk_probe: PATH  start=(%.1f,%.1f) goal=(%.1f,%.1f) nav_room=%d exit_room=%d\n",
               a, b, c, d, nav_r, exit_r);
        nav_probe_print_point("START", a, b, hx, hy, nav_r, exit_r);
        nav_probe_print_point("GOAL", c, d, hx, hy, nav_r, exit_r);

        nav_probe_room_ctx_t ctx = { nav_r, exit_r };
        nav_path_t path;
        nav_path_reset(&path);
        nav_query_t query = {
            .start_x = a,
            .start_y = b,
            .goal_x = c,
            .goal_y = d,
            .hx = hx,
            .hy = hy,
            .max_nodes = 4096,
            .flags = NAV_FLAG_ALLOW_DIAGONAL,
            .walkable_fn = (nav_r >= 0) ? nav_probe_walkable_scoped : NULL,
            .walkable_user = (nav_r >= 0) ? &ctx : NULL,
        };
        nav_result_t res = nav_find_path(&query, &path);
        const char* rname = "?";
        switch (res) {
            case NAV_RESULT_OK:              rname = "OK"; break;
            case NAV_RESULT_ALREADY_THERE:   rname = "ALREADY_THERE"; break;
            case NAV_RESULT_UNREACHABLE:     rname = "UNREACHABLE"; break;
            case NAV_RESULT_BUDGET_EXCEEDED: rname = "BUDGET_EXCEEDED"; break;
            case NAV_RESULT_INVALID_QUERY:   rname = "INVALID_QUERY"; break;
            default: break;
        }
        printf("nav_walk_probe: nav_find_path => %s  explored=%d  points=%d\n",
               rname, path.explored_nodes, path.point_count);
        if (res == NAV_RESULT_INVALID_QUERY) {
            printf("nav_walk_probe: hint: INVALID_QUERY usually means start failed walkable check "
                   "or subtile out of bounds (see START lines), not \"no path\".\n");
        }
        return;
    }

    namebuf[0] = '\0';
    int n_pt = sscanf(parse, "%f %f %d %d %63s", &a, &b, &nav_r, &exit_r, namebuf);
    if (n_pt < 4) {
        printf("usage: run nav_walk_probe <wx> <wy> <nav_room_id> <exit_room_id> [entity] [nocoll]\n"
               "   or: run nav_walk_probe <sx> <sy> <gx> <gy> <nav_room_id> <exit_room_id> [entity] [nocoll]\n"
               "  entity defaults to %s; append nocoll for hx=hy=0 (center probe)\n",
               NAVTEST_ENTITY_NAME);
        return;
    }

    if (nocoll) {
        printf("nav_walk_probe: nocoll — hx=0 hy=0 (point/subtile center, not entity collider)\n");
    } else {
        const char* ent_name = NAVTEST_ENTITY_NAME;
        if (n_pt >= 5 && namebuf[0] != '\0')
            ent_name = namebuf;
        const char* namep = ent_name;
        if (get_handle(&namep, &e)) {
            int idx = ent_index_checked(e);
            nav_probe_col_extents(idx, &hx, &hy);
            printf("nav_walk_probe: collision half-extents from '%s': hx=%.2f hy=%.2f\n",
                   ent_name, hx, hy);
        } else {
            printf("nav_walk_probe: entity '%s' not found — using hx=hy=0\n", ent_name);
        }
    }

    printf("nav_walk_probe: POINT (%.1f,%.1f) nav_room=%d exit_room=%d\n", a, b, nav_r, exit_r);
    nav_probe_print_point("POINT", a, b, hx, hy, nav_r, exit_r);
}

/* `run test` — one-shot local test setup (visibility off, free cam, nav target, AI log,
 * nav-plan overlay on). Key 8 toggles show_nav_plan; this forces it on for a repeatable session. */

static void handle_run_test(const char* args)
{
    (void)args;
    debug_command("set visibility_culling 0");
    debug_command("set free_cam_zoom 1");
    debug_command("set free_cam 1");
    debug_command("set nav_target chaser_start");
    debug_command("set ai_log 1");
    debug_command("set show_nav_plan 1");
}

/* Default pose reproduces room-12 / door-9-12 nav failure case (east blob → goal in room 9). */
#define NAVTEST_DEF_SX 640.0f
#define NAVTEST_DEF_SY 702.0f
#define NAVTEST_DEF_GX 283.0f
#define NAVTEST_DEF_GY 773.0f

static room_id_t navtest_goal_room_at(float wx, float wy)
{
    room_id_t goal_room = ROOM_ID_INVALID;
    world_areas_point_kind_t gk = world_areas_room_at_point(wx, wy, &goal_room);
    if (gk == WORLD_AREAS_POINT_IN_DOOR) {
        const area_door_t* d = world_areas_door_at_point(wx, wy);
        goal_room = d ? d->room_a : ROOM_ID_INVALID;
    }
    return goal_room;
}

/* Teleport chaser_start and drive FSM to INVESTIGATING toward (goal_x, goal_y) — same path as
 * nav_target LMB. Optional: run navtest <sx> <sy> <gx> <gy> */
static void handle_run_navtest(const char* args)
{
    float sx = NAVTEST_DEF_SX, sy = NAVTEST_DEF_SY;
    float gx = NAVTEST_DEF_GX, gy = NAVTEST_DEF_GY;
    const char* p = skip_ws(args);
    if (p[0] != '\0') {
        if (sscanf(p, "%f %f %f %f", &sx, &sy, &gx, &gy) != 4) {
            printf("usage: run navtest\n"
                   "   or: run navtest <start_x> <start_y> <goal_x> <goal_y>\n");
            return;
        }
    }

    char name_buf[64];
    snprintf(name_buf, sizeof name_buf, "%s", NAVTEST_ENTITY_NAME);
    const char* namep = name_buf;
    ecs_entity_t e = ecs_null();
    if (!get_handle(&namep, &e)) {
        printf("navtest: entity '%s' not found\n", NAVTEST_ENTITY_NAME);
        return;
    }

    int idx = ent_index_checked(e);
    if (idx < 0) {
        printf("navtest: bad handle\n");
        return;
    }

    const ComponentMask need = CMP_MASK(CMP_POS) | CMP_MASK(CMP_NAV_PLAN)
                             | CMP_MASK(CMP_NAV_INTENT) | CMP_MASK(CMP_AI_STATE);
    if ((ecs_mask[idx] & need) != need) {
        printf("navtest: '%s' needs POS, NAV_PLAN, NAV_INTENT, AI_STATE\n", NAVTEST_ENTITY_NAME);
        return;
    }

    room_id_t goal_room = navtest_goal_room_at(gx, gy);
    if (goal_room < 0) {
        printf("navtest: goal (%.0f,%.0f) is outside all rooms\n", gx, gy);
        return;
    }

    cmp_pos[idx].x = sx;
    cmp_pos[idx].y = sy;
    if (ecs_mask[idx] & CMP_MASK(CMP_VEL)) {
        cmp_vel[idx].x = 0.0f;
        cmp_vel[idx].y = 0.0f;
    }

    cmp_nav_plan_t* plan = &cmp_nav_plan[idx];
    plan->route_valid = false;
    plan->segment_goal_active = false;
    cmp_nav_intent_clear(e);

    nav_location_t loc = nav_location_point(goal_room, gx, gy);
    cmp_ai_state_t* ai = &cmp_ai_state[idx];
    ai->target = loc;
    ai->target_valid = true;
    ai->prev_state = ai->state;
    ai->state = AI_STATE_INVESTIGATING;
    ai->state_timer = 0.0f;
    ai->search_goal_active = false;
    ai->patrol_goal_active = false;
    ai->seen_timer = 0.0f;
    ai->investigate_timeout = 120.0f;

    float rx = 0.0f, ry = 0.0f;
    (void)nav_location_resolve_for_nav(&loc, &rx, &ry);

    printf("navtest: teleported '%s' to (%.0f,%.0f) → INVESTIGATING room %d point (%.0f,%.0f) "
           "resolved (%.0f,%.0f)\n",
           NAVTEST_ENTITY_NAME, sx, sy, (int)goal_room, gx, gy, rx, ry);
}

static void handle_run_dirtest(const char* args)
{
    (void)args;
    debug_command("set visibility_culling 0");
    debug_command("set free_cam_zoom 1");
    debug_command("set free_cam 1");
    debug_command("set nav_target chaser_start");
    debug_command("set ai_log 0");
    debug_command("set show_nav_plan 1");
    direction_test_set_logging(true);
    printf("dirtest: enabled (direction & velocity logging only)\n");
}

static void handle_run_dirtestfixed(const char* args)
{
    const char* p = skip_ws(args);
    char direction_char = 's';  /* Default to south */

    if (p[0] != '\0') {
        direction_char = p[0];
        if (direction_char != 'n' && direction_char != 's' &&
            direction_char != 'e' && direction_char != 'w') {
            printf("usage: run dirtestfixed [n|s|e|w]\n"
                   "  n = north, s = south (default), e = east, w = west\n");
            return;
        }
    }

    char name_buf[64];
    snprintf(name_buf, sizeof name_buf, "%s", NAVTEST_ENTITY_NAME);
    const char* namep = name_buf;
    ecs_entity_t e = ecs_null();
    if (!get_handle(&namep, &e)) {
        printf("dirtestfixed: entity '%s' not found\n", NAVTEST_ENTITY_NAME);
        return;
    }

    int idx = ent_index_checked(e);
    if (idx < 0) {
        printf("dirtestfixed: bad handle\n");
        return;
    }

    const ComponentMask need = CMP_MASK(CMP_POS) | CMP_MASK(CMP_NAV_PLAN)
                             | CMP_MASK(CMP_NAV_INTENT) | CMP_MASK(CMP_AI_STATE);
    if ((ecs_mask[idx] & need) != need) {
        printf("dirtestfixed: '%s' needs POS, NAV_PLAN, NAV_INTENT, AI_STATE\n", NAVTEST_ENTITY_NAME);
        return;
    }

    /* Get current position and calculate goal based on direction */
    float current_x = cmp_pos[idx].x;
    float current_y = cmp_pos[idx].y;
    float goal_x = current_x;
    float goal_y = current_y;
    const char* dir_name = "";

    const float DISTANCE = 50.0f;
    switch (direction_char) {
        case 'n':
            goal_y -= DISTANCE;  /* North = up = negative Y */
            dir_name = "NORTH";
            break;
        case 's':
            goal_y += DISTANCE;  /* South = down = positive Y */
            dir_name = "SOUTH";
            break;
        case 'e':
            goal_x += DISTANCE;  /* East = right = positive X */
            dir_name = "EAST";
            break;
        case 'w':
            goal_x -= DISTANCE;  /* West = left = negative X */
            dir_name = "WEST";
            break;
    }

    room_id_t goal_room = navtest_goal_room_at(goal_x, goal_y);
    if (goal_room < 0) {
        printf("dirtestfixed: goal (%.0f,%.0f) is outside all rooms\n", goal_x, goal_y);
        return;
    }

    /* Set up navigation state */
    if (ecs_mask[idx] & CMP_MASK(CMP_VEL)) {
        cmp_vel[idx].x = 0.0f;
        cmp_vel[idx].y = 0.0f;
    }

    cmp_nav_plan_t* plan = &cmp_nav_plan[idx];
    plan->route_valid = false;
    plan->segment_goal_active = false;
    cmp_nav_intent_clear(e);

    /* Override movement speed to much slower for testing */
    cmp_nav_intent_t* nav = &cmp_nav_intent[idx];
    nav->move_speed = 30.0f;  /* Slow movement for direction observation */

    nav_location_t loc = nav_location_point(goal_room, goal_x, goal_y);
    cmp_ai_state_t* ai = &cmp_ai_state[idx];
    ai->target = loc;
    ai->target_valid = true;
    ai->prev_state = ai->state;
    ai->state = AI_STATE_INVESTIGATING;
    ai->state_timer = 0.0f;
    ai->search_goal_active = false;
    ai->patrol_goal_active = false;
    ai->seen_timer = 0.0f;
    ai->investigate_timeout = 120.0f;

    debug_command("set visibility_culling 0");
    debug_command("set free_cam_zoom 1");
    debug_command("set free_cam 1");
    debug_command("set show_nav_plan 1");
    direction_test_set_logging(true);

    printf("dirtestfixed: '%s' at (%.0f,%.0f) → %s 50 units to (%.0f,%.0f) in room %d (speed=30.0, direction_test enabled)\n",
           NAVTEST_ENTITY_NAME, current_x, current_y, dir_name, goal_x, goal_y, (int)goal_room);
}

void debug_command_register_run_test(void)
{
    dbgcmd_register_run("test", handle_run_test);
    dbgcmd_register_run("navtest", handle_run_navtest);
    dbgcmd_register_run("nav_walk_probe", handle_run_nav_walk_probe);
    dbgcmd_register_run("dirtest", handle_run_dirtest);
    dbgcmd_register_run("dirtestfixed", handle_run_dirtestfixed);
}

#endif
