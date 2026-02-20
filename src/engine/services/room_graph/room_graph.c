#include "room_graph.h"
#include "engine/world/world_areas.h"
#include "engine/core/logger/logger.h"

#include <string.h>
#include <math.h>

// ---- internal graph representation ------------------------------------------

#define MAX_EDGES_PER_ROOM 8

typedef struct {
    int neighbor_idx;  // index into g_rooms[]
    int connector_id;  // index into world_areas doors[]
} room_edge_t;

typedef struct {
    int         room_id;
    room_edge_t edges[MAX_EDGES_PER_ROOM];
    int         edge_count;
    // cached room center for debug overlay
    float       center_x, center_y;
} room_node_t;

static room_node_t g_rooms[ROOM_GRAPH_MAX_ROOMS];
static int         g_room_count = 0;
static bool        g_ready      = false;

// ---- helpers ----------------------------------------------------------------

static int idx_for_room_id(int room_id)
{
    for (int i = 0; i < g_room_count; ++i) {
        if (g_rooms[i].room_id == room_id) return i;
    }
    return -1;
}

static bool bfs_find_first_match(int source_room_id,
                                 room_graph_room_predicate_fn predicate,
                                 void* user,
                                 int* out_room_id,
                                 int* out_distance)
{
    if (!predicate) return false;
    int start = idx_for_room_id(source_room_id);
    if (start < 0) return false;

    int dist[ROOM_GRAPH_MAX_ROOMS];
    memset(dist, -1, sizeof(dist));

    int queue[ROOM_GRAPH_MAX_ROOMS];
    int head = 0, tail = 0;

    dist[start] = 0;
    queue[tail++] = start;

    while (head < tail) {
        int ci = queue[head++];
        int room_id = g_rooms[ci].room_id;

        if (predicate(room_id, user)) {
            if (out_room_id) *out_room_id = room_id;
            if (out_distance) *out_distance = dist[ci];
            return true;
        }

        const room_node_t* n = &g_rooms[ci];
        for (int e = 0; e < n->edge_count; ++e) {
            int ni = n->edges[e].neighbor_idx;
            if (dist[ni] >= 0) continue;
            dist[ni] = dist[ci] + 1;
            queue[tail++] = ni;
        }
    }

    return false;
}

static bool room_is_dead_end_from_metadata_or_degree(int room_id, void* user)
{
    (void)user;

    const area_room_t* room = world_areas_room_by_id((room_id_t)room_id);
    if (room && room->meta.type == AREA_ROOM_TYPE_DEADEND) return true;

    int idx = idx_for_room_id(room_id);
    if (idx < 0) return false;
    return g_rooms[idx].edge_count <= 1;
}

static void add_edge(int from_idx, int to_idx, int connector_id)
{
    room_node_t* n = &g_rooms[from_idx];
    // deduplicate
    for (int i = 0; i < n->edge_count; ++i) {
        if (n->edges[i].neighbor_idx == to_idx && n->edges[i].connector_id == connector_id)
            return;
    }
    if (n->edge_count >= MAX_EDGES_PER_ROOM) return;
    n->edges[n->edge_count++] = (room_edge_t){ .neighbor_idx = to_idx, .connector_id = connector_id };
}

// ---- public API -------------------------------------------------------------

bool room_graph_rebuild_from_world_areas(void)
{
    g_room_count = 0;
    g_ready = false;

    const world_areas_t* areas = world_areas_get();
    if (!areas) {
        LOGC(LOGCAT_WORLD, LOG_LVL_WARN, "room_graph: world_areas not loaded");
        return false;
    }

    // Copy rooms
    g_room_count = areas->room_count;
    if (g_room_count > ROOM_GRAPH_MAX_ROOMS) g_room_count = ROOM_GRAPH_MAX_ROOMS;

    for (int i = 0; i < g_room_count; ++i) {
        const area_room_t* r = &areas->rooms[i];
        g_rooms[i].room_id    = r->id;
        g_rooms[i].edge_count = 0;
        g_rooms[i].center_x   = r->bounds_x + r->bounds_w * 0.5f;
        g_rooms[i].center_y   = r->bounds_y + r->bounds_h * 0.5f;
    }

    // Build edges from doors
    for (int di = 0; di < areas->door_count; ++di) {
        const area_door_t* d = &areas->doors[di];
        int a = idx_for_room_id(d->room_a);
        int b = idx_for_room_id(d->room_b);
        if (a < 0 || b < 0) continue;
        add_edge(a, b, di);
        add_edge(b, a, di);
    }

    g_ready = true;
    LOGC(LOGCAT_WORLD, LOG_LVL_INFO, "room_graph: built graph with %d rooms, %d doors",
         g_room_count, areas->door_count);
    return true;
}

void room_graph_shutdown(void)
{
    g_room_count = 0;
    g_ready = false;
    memset(g_rooms, 0, sizeof(g_rooms));
}

bool room_graph_ready(void)
{
    return g_ready;
}

// ---- BFS distance -----------------------------------------------------------

int room_graph_distance(int room_a, int room_b)
{
    if (!g_ready) return -1;
    if (room_a == room_b) return 0;

    int start = idx_for_room_id(room_a);
    if (start < 0) return -1;

    int dist[ROOM_GRAPH_MAX_ROOMS];
    memset(dist, -1, sizeof(dist));

    int queue[ROOM_GRAPH_MAX_ROOMS];
    int head = 0, tail = 0;

    dist[start] = 0;
    queue[tail++] = start;

    while (head < tail) {
        int ci = queue[head++];
        const room_node_t* n = &g_rooms[ci];
        for (int e = 0; e < n->edge_count; ++e) {
            int ni = n->edges[e].neighbor_idx;
            if (dist[ni] >= 0) continue;
            dist[ni] = dist[ci] + 1;
            if (g_rooms[ni].room_id == room_b) return dist[ni];
            queue[tail++] = ni;
        }
    }
    return -1;
}

int room_graph_room_degree(int room_id)
{
    if (!g_ready) return -1;
    int idx = idx_for_room_id(room_id);
    if (idx < 0) return -1;
    return g_rooms[idx].edge_count;
}

// ---- ring queries -----------------------------------------------------------

bool room_graph_get_rooms_at_distance(int source_room_id, int k, room_graph_room_list_t* out)
{
    if (!out) return false;
    out->count = 0;
    if (!g_ready || k < 0) return false;

    int start = idx_for_room_id(source_room_id);
    if (start < 0) return false;

    int dist[ROOM_GRAPH_MAX_ROOMS];
    memset(dist, -1, sizeof(dist));

    int queue[ROOM_GRAPH_MAX_ROOMS];
    int head = 0, tail = 0;

    dist[start] = 0;
    queue[tail++] = start;

    while (head < tail) {
        int ci = queue[head++];
        if (dist[ci] > k) break; // BFS is monotonic, no need to continue
        if (dist[ci] == k && out->count < ROOM_GRAPH_MAX_ROOMS) {
            out->room_ids[out->count++] = g_rooms[ci].room_id;
        }
        if (dist[ci] < k) {
            const room_node_t* n = &g_rooms[ci];
            for (int e = 0; e < n->edge_count; ++e) {
                int ni = n->edges[e].neighbor_idx;
                if (dist[ni] >= 0) continue;
                dist[ni] = dist[ci] + 1;
                queue[tail++] = ni;
            }
        }
    }
    return true;
}

bool room_graph_get_rooms_within_distance(int source_room_id, int k, room_graph_room_list_t* out)
{
    if (!out) return false;
    out->count = 0;
    if (!g_ready || k < 0) return false;

    int start = idx_for_room_id(source_room_id);
    if (start < 0) return false;

    int dist[ROOM_GRAPH_MAX_ROOMS];
    memset(dist, -1, sizeof(dist));

    int queue[ROOM_GRAPH_MAX_ROOMS];
    int head = 0, tail = 0;

    dist[start] = 0;
    queue[tail++] = start;

    while (head < tail) {
        int ci = queue[head++];
        if (dist[ci] > k) break;
        if (out->count < ROOM_GRAPH_MAX_ROOMS) {
            out->room_ids[out->count++] = g_rooms[ci].room_id;
        }
        const room_node_t* n = &g_rooms[ci];
        for (int e = 0; e < n->edge_count; ++e) {
            int ni = n->edges[e].neighbor_idx;
            if (dist[ni] >= 0) continue;
            dist[ni] = dist[ci] + 1;
            if (dist[ni] <= k) queue[tail++] = ni;
        }
    }
    return true;
}

// ---- unweighted route (BFS) -------------------------------------------------

bool room_graph_find_route(int room_a, int room_b, room_graph_route_t* out)
{
    if (!out) return false;
    out->count = 0;
    out->reachable = false;
    if (!g_ready) return false;

    if (room_a == room_b) {
        out->steps[0] = (room_graph_step_t){ .room_id = room_a, .connector_id = -1 };
        out->count = 1;
        out->reachable = true;
        return true;
    }

    int start = idx_for_room_id(room_a);
    int goal  = idx_for_room_id(room_b);
    if (start < 0 || goal < 0) return false;

    int parent[ROOM_GRAPH_MAX_ROOMS];
    int parent_connector[ROOM_GRAPH_MAX_ROOMS];
    memset(parent, -1, sizeof(parent));

    int queue[ROOM_GRAPH_MAX_ROOMS];
    int head = 0, tail = 0;

    parent[start] = start;
    parent_connector[start] = -1;
    queue[tail++] = start;

    bool found = false;
    while (head < tail) {
        int ci = queue[head++];
        if (ci == goal) { found = true; break; }
        const room_node_t* n = &g_rooms[ci];
        for (int e = 0; e < n->edge_count; ++e) {
            int ni = n->edges[e].neighbor_idx;
            if (parent[ni] >= 0) continue;
            parent[ni] = ci;
            parent_connector[ni] = n->edges[e].connector_id;
            queue[tail++] = ni;
        }
    }

    if (!found) return false;

    // Reconstruct path (reverse)
    int path_idx[ROOM_GRAPH_MAX_STEPS];
    int path_conn[ROOM_GRAPH_MAX_STEPS];
    int path_len = 0;

    for (int ci = goal; ci != start; ci = parent[ci]) {
        if (path_len >= ROOM_GRAPH_MAX_STEPS) return false;
        path_idx[path_len]  = ci;
        path_conn[path_len] = parent_connector[ci];
        path_len++;
    }
    // Add start
    if (path_len >= ROOM_GRAPH_MAX_STEPS) return false;
    path_idx[path_len]  = start;
    path_conn[path_len] = -1;
    path_len++;

    // Reverse into output
    out->count = path_len;
    out->reachable = true;
    for (int i = 0; i < path_len; ++i) {
        int ri = path_len - 1 - i;
        out->steps[i].room_id      = g_rooms[path_idx[ri]].room_id;
        out->steps[i].connector_id = path_conn[ri];
    }

    return true;
}

// ---- weighted route (Dijkstra) ----------------------------------------------

bool room_graph_find_route_weighted(int room_a, int room_b,
                                    room_graph_cost_fn cost_fn, void* user,
                                    room_graph_route_t* out)
{
    if (!out) return false;
    out->count = 0;
    out->reachable = false;
    if (!g_ready || !cost_fn) return false;

    if (room_a == room_b) {
        out->steps[0] = (room_graph_step_t){ .room_id = room_a, .connector_id = -1 };
        out->count = 1;
        out->reachable = true;
        return true;
    }

    int start = idx_for_room_id(room_a);
    int goal  = idx_for_room_id(room_b);
    if (start < 0 || goal < 0) return false;

    float dist[ROOM_GRAPH_MAX_ROOMS];
    int   parent[ROOM_GRAPH_MAX_ROOMS];
    int   parent_connector[ROOM_GRAPH_MAX_ROOMS];
    bool  visited[ROOM_GRAPH_MAX_ROOMS];

    for (int i = 0; i < g_room_count; ++i) {
        dist[i] = INFINITY;
        parent[i] = -1;
        visited[i] = false;
    }
    dist[start] = 0.0f;
    parent[start] = start;
    parent_connector[start] = -1;

    for (int iter = 0; iter < g_room_count; ++iter) {
        // Find unvisited node with smallest distance
        int ci = -1;
        float best = INFINITY;
        for (int i = 0; i < g_room_count; ++i) {
            if (!visited[i] && dist[i] < best) {
                best = dist[i];
                ci = i;
            }
        }
        if (ci < 0) break;
        if (ci == goal) break;
        visited[ci] = true;

        const room_node_t* n = &g_rooms[ci];
        for (int e = 0; e < n->edge_count; ++e) {
            int ni = n->edges[e].neighbor_idx;
            if (visited[ni]) continue;

            float edge_cost = cost_fn(n->edges[e].connector_id, user);
            if (!isfinite(edge_cost) || edge_cost < 0.0f) continue;

            float new_dist = dist[ci] + 1.0f + edge_cost; // base cost 1 + door cost
            if (new_dist < dist[ni]) {
                dist[ni] = new_dist;
                parent[ni] = ci;
                parent_connector[ni] = n->edges[e].connector_id;
            }
        }
    }

    if (parent[goal] < 0) return false;

    // Reconstruct
    int path_idx[ROOM_GRAPH_MAX_STEPS];
    int path_conn[ROOM_GRAPH_MAX_STEPS];
    int path_len = 0;

    for (int ci = goal; ci != start; ci = parent[ci]) {
        if (path_len >= ROOM_GRAPH_MAX_STEPS) return false;
        path_idx[path_len]  = ci;
        path_conn[path_len] = parent_connector[ci];
        path_len++;
    }
    if (path_len >= ROOM_GRAPH_MAX_STEPS) return false;
    path_idx[path_len]  = start;
    path_conn[path_len] = -1;
    path_len++;

    out->count = path_len;
    out->reachable = true;
    for (int i = 0; i < path_len; ++i) {
        int ri = path_len - 1 - i;
        out->steps[i].room_id      = g_rooms[path_idx[ri]].room_id;
        out->steps[i].connector_id = path_conn[ri];
    }

    return true;
}

bool room_graph_find_nearest_room_matching(int source_room_id,
                                           room_graph_room_predicate_fn predicate,
                                           void* user,
                                           int* out_room_id,
                                           int* out_distance)
{
    if (out_room_id) *out_room_id = -1;
    if (out_distance) *out_distance = -1;
    if (!g_ready) return false;
    return bfs_find_first_match(source_room_id, predicate, user, out_room_id, out_distance);
}

bool room_graph_find_nearest_dead_end_room(int source_room_id,
                                           int* out_room_id,
                                           int* out_distance)
{
    return room_graph_find_nearest_room_matching(source_room_id,
                                                 room_is_dead_end_from_metadata_or_degree,
                                                 NULL,
                                                 out_room_id,
                                                 out_distance);
}

// ---- debug overlay data access (used by renderer_debug.c) -------------------

int room_graph_node_count(void)
{
    return g_ready ? g_room_count : 0;
}

void room_graph_node_info(int idx, int* out_room_id, float* out_cx, float* out_cy)
{
    if (idx < 0 || idx >= g_room_count) return;
    if (out_room_id) *out_room_id = g_rooms[idx].room_id;
    if (out_cx) *out_cx = g_rooms[idx].center_x;
    if (out_cy) *out_cy = g_rooms[idx].center_y;
}

int room_graph_node_edge_count(int idx)
{
    if (idx < 0 || idx >= g_room_count) return 0;
    return g_rooms[idx].edge_count;
}

void room_graph_node_edge(int node_idx, int edge_idx,
                          int* out_neighbor_room_id, int* out_connector_id,
                          float* out_ncx, float* out_ncy)
{
    if (node_idx < 0 || node_idx >= g_room_count) return;
    const room_node_t* n = &g_rooms[node_idx];
    if (edge_idx < 0 || edge_idx >= n->edge_count) return;
    int ni = n->edges[edge_idx].neighbor_idx;
    if (out_neighbor_room_id) *out_neighbor_room_id = g_rooms[ni].room_id;
    if (out_connector_id) *out_connector_id = n->edges[edge_idx].connector_id;
    if (out_ncx) *out_ncx = g_rooms[ni].center_x;
    if (out_ncy) *out_ncy = g_rooms[ni].center_y;
}
