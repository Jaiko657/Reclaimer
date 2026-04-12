// Shared, implementation-private helpers for phases/01_generation/*.
//
// Anything declared here is visible across the generation-phase .c files but
// NOT exposed via any public header.
#ifndef PHASE_01_GENERATION_INTERNAL_H
#define PHASE_01_GENERATION_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "../../dungeon.h"
#include "../../lib/geometry.h"
#include "../../lib/grid.h"

#ifdef __cplusplus
extern "C" {
#endif

// ---- growable vectors used during triangulation ----
typedef struct {
    Triangle *items;
    int count;
    int capacity;
} TriangleVec;

typedef struct {
    Edge *items;
    int count;
    int capacity;
} EdgeVec;

bool tri_vec_push(TriangleVec *v, Triangle t);
bool edge_vec_push(EdgeVec *v, Edge e);

// ---- room helpers ----
static inline int room_x_min(const Room *r) { return r->x; }
static inline int room_x_max(const Room *r) { return r->x + r->w; }
static inline int room_y_min(const Room *r) { return r->y; }
static inline int room_y_max(const Room *r) { return r->y + r->h; }

static inline Point2D room_center(const Room *r) {
    Point2D p;
    p.x = (double)r->x + (double)r->w * 0.5;
    p.y = (double)r->y + (double)r->h * 0.5;
    return p;
}

bool room_intersect(const Room *a, const Room *b);

// ---- triangulation + MST ----
void delaunay_triangulate(const Point2D *points,
                          int n_points,
                          TriangleVec *out_tris,
                          EdgeVec *out_edges);

void build_mst(const Point2D *pts,
               int n_pts,
               const Edge *edges,
               int edge_count,
               EdgeVec *out_mst);

// ---- pathfinding + room-corner check (used by corridors + validation) ----

// True if (x, y) is one of the four corner cells of any room.
bool dungeon_is_room_corner(const Dungeon *d, int x, int y);

// A* over the 4-connected grid. Allocates out_path->cells on success; caller
// frees via free(out_path->cells).
bool find_path_astar(const Dungeon *d,
                     int sx, int sy,
                     int gx, int gy,
                     const DungeonConfig *cfg,
                     Path *out_path);

// ---- generation steps (0..5) ----
bool dungeon_step0_init(Dungeon *d, const DungeonConfig *cfg, uint32_t *rng_state);
bool dungeon_step1_place_rooms(Dungeon *d, const DungeonConfig *cfg, uint32_t *rng_state);
bool dungeon_step2_triangulate(Dungeon *d);
bool dungeon_step3_mst(Dungeon *d);
bool dungeon_step4_extra_edges(Dungeon *d, const DungeonConfig *cfg, uint32_t *rng_state);
bool dungeon_step5_pathfind(Dungeon *d, const DungeonConfig *cfg);

// Append a Room to d->rooms, growing the dynamic array as needed.
bool dungeon_add_room(Dungeon *d, const Room *room);

// ---- seed-fix stats (owned by seed_fix.c; exposed so generator.c can reset) ----
void seed_fix_stats_reset(void);
void seed_fix_stats_set(int post_generation_failures, int post_structural_failures,
                        GenerateStatus status);

#ifdef __cplusplus
}
#endif

#endif // PHASE_01_GENERATION_INTERNAL_H
