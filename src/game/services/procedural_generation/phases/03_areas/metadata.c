// Phase 03 / metadata — derive per-room metadata (distance from start,
// area type, door count, colour, betweenness importance) from the Areas
// struct produced by compute_areas_for_dungeon

#include <stdbool.h>
#include <stdlib.h>

#include "internal.h"

const char *room_color_name(RoomColor c) {
    switch (c) {
        case ROOM_COLOR_BLUE:   return "Blue";
        case ROOM_COLOR_RED:    return "Red";
        case ROOM_COLOR_ORANGE: return "Orange";
        default:                return "Blue";
    }
}

const char *area_type_name(AreaType t) {
    switch (t) {
        case AREA_TYPE_START:    return "start";
        case AREA_TYPE_DEADEND:  return "deadend";
        case AREA_TYPE_CORRIDOR: return "corridor";
        case AREA_TYPE_JUNCTION: return "junction";
        default:                 return "junction";
    }
}

// Brandes' betweenness centrality on the unweighted door graph. Capped at
// MAX_ROOMS vertices — fine for practical dungeon sizes.
static void compute_betweenness(int n, const int (*neighbors)[MAX_ROOMS], const int *neighbor_count,
                                double *betweenness_out) {
    for (int i = 0; i < n; ++i) betweenness_out[i] = 0.0;

    int dist[MAX_ROOMS];
    double sigma[MAX_ROOMS];
    int pred[MAX_ROOMS][MAX_ROOMS];
    int pred_count[MAX_ROOMS];
    int stack[MAX_ROOMS];
    int stack_len;
    int q[MAX_ROOMS];
    int q_head, q_tail;
    double delta[MAX_ROOMS];

    for (int s = 0; s < n; ++s) {
        for (int i = 0; i < n; ++i) {
            dist[i] = -1;
            sigma[i] = 0.0;
            pred_count[i] = 0;
        }
        dist[s] = 0;
        sigma[s] = 1.0;
        q_head = 0;
        q_tail = 0;
        q[q_tail++] = s;
        stack_len = 0;

        while (q_head < q_tail) {
            int v = q[q_head++];
            stack[stack_len++] = v;
            int d = dist[v];
            double sig = sigma[v];
            for (int k = 0; k < neighbor_count[v]; ++k) {
                int w = neighbors[v][k];
                if (dist[w] < 0) {
                    dist[w] = d + 1;
                    sigma[w] = sig;
                    pred[w][pred_count[w]++] = v;
                    q[q_tail++] = w;
                } else if (dist[w] == d + 1) {
                    sigma[w] += sig;
                    pred[w][pred_count[w]++] = v;
                }
            }
        }

        for (int i = 0; i < n; ++i) delta[i] = 0.0;
        while (stack_len > 0) {
            int w = stack[--stack_len];
            double sigma_w = sigma[w];
            for (int k = 0; k < pred_count[w]; ++k) {
                int v = pred[w][k];
                double sigma_v = sigma[v];
                delta[v] += (sigma_v / sigma_w) * (1.0 + delta[w]);
            }
            if (w != s) {
                betweenness_out[w] += delta[w];
            }
        }
    }
}

void compute_room_metadata(Areas *areas) {
    if (!areas || areas->room_count == 0) return;

    // Adjacency: two rooms are neighbours iff there's a door between them.
    int max_room_id = -1;
    for (int i = 0; i < areas->room_count; ++i) {
        int rid = areas->rooms[i].room_id;
        if (rid > max_room_id) max_room_id = rid;
    }
    for (int i = 0; i < areas->door_count; ++i) {
        if (areas->doors[i].room_a > max_room_id) max_room_id = areas->doors[i].room_a;
        if (areas->doors[i].room_b > max_room_id) max_room_id = areas->doors[i].room_b;
    }
    if (max_room_id < 0) return;
    int n = max_room_id + 1;
    if (n > MAX_ROOMS) n = MAX_ROOMS;

    static int neighbors[MAX_ROOMS][MAX_ROOMS];
    int neighbor_count[MAX_ROOMS];
    for (int i = 0; i < n; ++i) neighbor_count[i] = 0;

    for (int i = 0; i < areas->door_count; ++i) {
        int a = areas->doors[i].room_a;
        int b = areas->doors[i].room_b;
        if (a < 0 || a >= n || b < 0 || b >= n) continue;
        bool has = false;
        for (int k = 0; k < neighbor_count[a]; ++k) if (neighbors[a][k] == b) { has = true; break; }
        if (!has && neighbor_count[a] < MAX_ROOMS - 1) neighbors[a][neighbor_count[a]++] = b;
        has = false;
        for (int k = 0; k < neighbor_count[b]; ++k) if (neighbors[b][k] == a) { has = true; break; }
        if (!has && neighbor_count[b] < MAX_ROOMS - 1) neighbors[b][neighbor_count[b]++] = a;
    }

    // BFS from room 0 (the start room) to fill distance_from_start.
    int dist[MAX_ROOMS];
    for (int i = 0; i < n; ++i) dist[i] = -1;
    dist[0] = 0;
    int q[MAX_ROOMS];
    int q_head = 0, q_tail = 0;
    q[q_tail++] = 0;
    while (q_head < q_tail) {
        int u = q[q_head++];
        int d = dist[u];
        for (int k = 0; k < neighbor_count[u]; ++k) {
            int v = neighbors[u][k];
            if (dist[v] < 0) {
                dist[v] = d + 1;
                q[q_tail++] = v;
            }
        }
    }

    double betweenness[MAX_ROOMS];
    compute_betweenness(n, (const int (*)[MAX_ROOMS])neighbors, neighbor_count, betweenness);

    areas->room_meta = (RoomMeta *)calloc((size_t)n, sizeof(RoomMeta));
    if (!areas->room_meta) return;
    areas->room_meta_count = n;

    // Area type rules: room 0 is always START; 0-1 door -> DEADEND;
    // 2 doors -> CORRIDOR; 3+ -> JUNCTION. Colour cycles by distance%3.
    for (int rid = 0; rid < n; ++rid) {
        RoomMeta *m = &areas->room_meta[rid];
        m->distance_from_start = dist[rid];
        m->importance = betweenness[rid];
        m->door_count = neighbor_count[rid];
        m->area_type = (rid == 0) ? AREA_TYPE_START
            : (neighbor_count[rid] <= 1) ? AREA_TYPE_DEADEND
            : (neighbor_count[rid] == 2) ? AREA_TYPE_CORRIDOR
            : AREA_TYPE_JUNCTION;
        int dist_val = m->distance_from_start >= 0 ? m->distance_from_start : 0;
        int color_index = ((dist_val % 3) + 3) % 3;
        m->color = (color_index == 0) ? ROOM_COLOR_BLUE : (color_index == 1) ? ROOM_COLOR_RED : ROOM_COLOR_ORANGE;
    }
}
