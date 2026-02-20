#pragma once

#include <stdbool.h>

#define ROOM_GRAPH_MAX_ROOMS 32
#define ROOM_GRAPH_MAX_STEPS 32

typedef struct {
    int room_ids[ROOM_GRAPH_MAX_ROOMS];
    int count;
} room_graph_room_list_t;

typedef struct {
    int room_id;
    int connector_id; // index into world_areas doors[], -1 for start
} room_graph_step_t;

typedef struct {
    room_graph_step_t steps[ROOM_GRAPH_MAX_STEPS];
    int   count;
    bool  reachable;
} room_graph_route_t;

// Edge cost callback for weighted routing. Return INFINITY to block an edge.
// connector_id is the index into world_areas doors[].
typedef float (*room_graph_cost_fn)(int connector_id, void* user);
typedef bool  (*room_graph_room_predicate_fn)(int room_id, void* user);

// Build / tear down
bool room_graph_rebuild_from_world_areas(void);
void room_graph_shutdown(void);
bool room_graph_ready(void);

// Ring queries
bool room_graph_get_rooms_at_distance(int source_room_id, int k, room_graph_room_list_t* out);
bool room_graph_get_rooms_within_distance(int source_room_id, int k, room_graph_room_list_t* out);

// Routing
bool room_graph_find_route(int room_a, int room_b, room_graph_route_t* out);
bool room_graph_find_route_weighted(int room_a, int room_b,
                                    room_graph_cost_fn cost_fn, void* user,
                                    room_graph_route_t* out);
bool room_graph_find_nearest_room_matching(int source_room_id,
                                           room_graph_room_predicate_fn predicate,
                                           void* user,
                                           int* out_room_id,
                                           int* out_distance);
bool room_graph_find_nearest_dead_end_room(int source_room_id,
                                           int* out_room_id,
                                           int* out_distance);

// Utility
int  room_graph_distance(int room_a, int room_b);
int  room_graph_room_degree(int room_id);

// Iteration helpers (used by debug overlay and debug commands)
int  room_graph_node_count(void);
void room_graph_node_info(int idx, int* out_room_id, float* out_cx, float* out_cy);
int  room_graph_node_edge_count(int idx);
void room_graph_node_edge(int node_idx, int edge_idx,
                          int* out_neighbor_room_id, int* out_connector_id,
                          float* out_ncx, float* out_ncy);

#if DEBUG_BUILD
void debug_command_register_room_graph(void);
#else
static inline void debug_command_register_room_graph(void) {}
#endif
