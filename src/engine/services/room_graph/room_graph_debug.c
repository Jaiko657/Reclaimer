#if DEBUG_BUILD

#include "room_graph.h"
#include "engine/world/world_areas.h"
#include "engine/debug/debug_commands/debug_command_registry.h"

#include <stdio.h>
#include <stdlib.h>

// ---- run room_graph_log -----------------------------------------------------

static void handle_run_room_graph_log(const char* args)
{
    (void)args;
    if (!room_graph_ready()) {
        dbgcmd_replyf("room_graph: not built\n");
        return;
    }

    int count = room_graph_node_count();
    dbgcmd_replyf("room_graph: %d rooms\n", count);

    for (int i = 0; i < count; ++i) {
        int room_id = -1;
        float cx = 0, cy = 0;
        room_graph_node_info(i, &room_id, &cx, &cy);

        dbgcmd_replyf("  room %d (center %.0f,%.0f) -> ", room_id, cx, cy);

        int ec = room_graph_node_edge_count(i);
        if (ec == 0) {
            dbgcmd_replyf("(no neighbors)\n");
            continue;
        }

        for (int e = 0; e < ec; ++e) {
            int neighbor_id = -1, conn_id = -1;
            room_graph_node_edge(i, e, &neighbor_id, &conn_id, NULL, NULL);
            if (e > 0) dbgcmd_replyf(", ");
            dbgcmd_replyf("room %d [door %d]", neighbor_id, conn_id);
        }
        dbgcmd_replyf("\n");
    }
}

// ---- run room_graph_route <room_a> <room_b> ---------------------------------

static void handle_run_room_graph_route(const char* args)
{
    int ra = -1, rb = -1;
    if (!args || sscanf(args, "%d %d", &ra, &rb) != 2) {
        dbgcmd_replyf("usage: run room_graph_route <room_a> <room_b>\n");
        return;
    }

    room_graph_route_t route;
    if (!room_graph_find_route(ra, rb, &route) || !route.reachable) {
        dbgcmd_replyf("room_graph: no route from room %d to room %d\n", ra, rb);
        return;
    }

    dbgcmd_replyf("room_graph: route %d -> %d (%d steps)\n", ra, rb, route.count);
    for (int i = 0; i < route.count; ++i) {
        if (route.steps[i].connector_id >= 0) {
            dbgcmd_replyf("  [%d] room %d (via door %d)\n", i, route.steps[i].room_id, route.steps[i].connector_id);
        } else {
            dbgcmd_replyf("  [%d] room %d (start)\n", i, route.steps[i].room_id);
        }
    }
}

// ---- run room_graph_ring <room_id> <k> --------------------------------------

static void handle_run_room_graph_ring(const char* args)
{
    int room_id = -1, k = -1;
    if (!args || sscanf(args, "%d %d", &room_id, &k) != 2) {
        dbgcmd_replyf("usage: run room_graph_ring <room_id> <k>\n");
        return;
    }

    room_graph_room_list_t list;
    if (!room_graph_get_rooms_within_distance(room_id, k, &list)) {
        dbgcmd_replyf("room_graph: query failed for room %d, k=%d\n", room_id, k);
        return;
    }

    dbgcmd_replyf("room_graph: rooms within %d hops of room %d (%d results):\n", k, room_id, list.count);
    for (int i = 0; i < list.count; ++i) {
        int dist = room_graph_distance(room_id, list.room_ids[i]);
        dbgcmd_replyf("  room %d (dist %d)\n", list.room_ids[i], dist);
    }
}

// ---- registration -----------------------------------------------------------

void debug_command_register_room_graph(void)
{
    dbgcmd_register_run("room_graph_log",   handle_run_room_graph_log);
    dbgcmd_register_run("room_graph_route", handle_run_room_graph_route);
    dbgcmd_register_run("room_graph_ring",  handle_run_room_graph_ring);
}

#endif
