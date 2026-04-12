// No RNG: purely geometric.

#include "struts.h"

#include <math.h>
#include <stdlib.h>

#define PLAIN_WALL 6
#define TILE_PX    32
#define MIN_RUN    4
#define MIN_DEPTH  4

#define STRUT_DOWN_LEFT_PORT   4
#define STRUT_DOWN_LEFT_BODY   41
#define STRUT_DOWN_RIGHT_PORT  8
#define STRUT_DOWN_RIGHT_BODY  45
#define STRUT_UP_LEFT_PORT     374
#define STRUT_UP_LEFT_BODY     337
#define STRUT_UP_RIGHT_PORT    378
#define STRUT_UP_RIGHT_BODY    341

typedef struct {
    uint8_t *bits;
    int w, h;
} TileMask;

static TileMask mask_alloc(int w, int h) {
    TileMask m = { .bits = calloc((size_t)(w * h), 1), .w = w, .h = h };
    return m;
}
static void mask_free(TileMask *m) { free(m->bits); m->bits = NULL; }
static bool mask_has(const TileMask *m, int x, int y) {
    if (x < 0 || y < 0 || x >= m->w || y >= m->h) return false;
    return m->bits[y * m->w + x] != 0;
}
static void mask_add(TileMask *m, int x, int y) {
    if (x < 0 || y < 0 || x >= m->w || y >= m->h) return;
    m->bits[y * m->w + x] = 1;
}

// Convert every placed entity's pixel bbox to tile coverage.
static TileMask build_occupied(const Placement *placement, int w, int h) {
    TileMask m = mask_alloc(w, h);
    if (!placement) return m;
    for (int i = 0; i < placement->entity_count; i++) {
        const PlacedEntity *e = &placement->entities[i];
        double ew = e->w > 0 ? (double)e->w : 1.0;
        double eh = e->h > 0 ? (double)e->h : 1.0;
        int x0 = (int)floor(e->x / TILE_PX);
        int y0 = (int)floor(e->y / TILE_PX);
        int x1 = (int)floor((e->x + ew - 0.001) / TILE_PX);
        int y1 = (int)floor((e->y + eh - 0.001) / TILE_PX);
        for (int y = y0; y <= y1; y++) {
            for (int x = x0; x <= x1; x++) mask_add(&m, x, y);
        }
    }
    return m;
}

typedef struct { int start, length; } Run;

// Scan a single wall row; qualifying cells have walls[row]==PLAIN_WALL and
// walls[bodyRow]==0. Caller passes runs_cap sized to at least (colMax-colMin+1)/2+1.
static int find_runs(const int *walls, int w, int h, int row, int col_min, int col_max,
                     int body_row, Run *out, int out_cap) {
    int count = 0;
    int start = -1;
    for (int c = col_min; c <= col_max + 1; c++) {
        bool clear = false;
        if (c <= col_max && row >= 0 && row < h && body_row >= 0 && body_row < h) {
            clear = walls[row * w + c] == PLAIN_WALL && walls[body_row * w + c] == 0;
        }
        if (clear) {
            if (start < 0) start = c;
        } else if (start >= 0) {
            int len = c - start;
            if (len >= MIN_RUN && count < out_cap) {
                out[count++] = (Run){ .start = start, .length = len };
            }
            start = -1;
        }
    }
    return count;
}

typedef enum { VARIANT_LEFT, VARIANT_RIGHT } Variant;
typedef struct { int col; Variant variant; } Centre;

static Centre centre_choice(Run run) {
    int mid = run.length / 2;
    if (run.length % 2 == 0) {
        return (Centre){ .col = run.start + mid - 1, .variant = VARIANT_RIGHT };
    }
    return (Centre){ .col = run.start + mid, .variant = VARIANT_LEFT };
}

static bool has_room_depth(const Grid2D *grid, int col, int body_row, int dir_step) {
    for (int i = 0; i < MIN_DEPTH; i++) {
        int r = body_row + i * dir_step;
        if (grid_get(grid, col, r) != CELL_ROOM) return false;
    }
    return true;
}

static void try_place(int *walls, int w, const Grid2D *grid, const TileMask *occupied,
                      Run run, int port_row, int body_row, int dir_step,
                      int left_port, int left_body, int right_port, int right_body) {
    Centre c = centre_choice(run);
    int port_idx = port_row * w + c.col;
    int body_idx = body_row * w + c.col;
    if (mask_has(occupied, c.col, port_row)) return;
    if (mask_has(occupied, c.col, body_row)) return;
    if (!has_room_depth(grid, c.col, body_row, dir_step)) return;
    walls[port_idx] = c.variant == VARIANT_LEFT ? left_port : right_port;
    walls[body_idx] = c.variant == VARIANT_LEFT ? left_body : right_body;
}

void place_struts(Dungeon *dungeon, const Areas *areas, const Placement *placement) {
    if (!dungeon || !dungeon->tiled_walls || !areas) return;

    int *walls = dungeon->tiled_walls;
    int w = dungeon->grid.width;
    int h = dungeon->grid.height;
    TileMask occupied = build_occupied(placement, w, h);

    // Runs-per-wall upper bound: plain-wall segments alternate with breaks,
    // so a row can have at most ceil(w/2) runs. One buffer reused per wall.
    int runs_cap = w / 2 + 2;
    Run *runs = malloc(sizeof(Run) * (size_t)runs_cap);

    for (int i = 0; i < areas->room_count; i++) {
        const RoomAreaRect *rect = &areas->rooms[i];
        int col_min = rect->x;
        int col_max = rect->x + rect->w - 1;
        int north   = rect->y - 1;
        int south   = rect->y + rect->h;

        int n = find_runs(walls, w, h, north, col_min, col_max, north + 1, runs, runs_cap);
        for (int r = 0; r < n; r++) {
            try_place(walls, w, &dungeon->grid, &occupied, runs[r], north, north + 1, +1,
                      STRUT_DOWN_LEFT_PORT,  STRUT_DOWN_LEFT_BODY,
                      STRUT_DOWN_RIGHT_PORT, STRUT_DOWN_RIGHT_BODY);
        }

        n = find_runs(walls, w, h, south, col_min, col_max, south - 1, runs, runs_cap);
        for (int r = 0; r < n; r++) {
            try_place(walls, w, &dungeon->grid, &occupied, runs[r], south, south - 1, -1,
                      STRUT_UP_LEFT_PORT,  STRUT_UP_LEFT_BODY,
                      STRUT_UP_RIGHT_PORT, STRUT_UP_RIGHT_BODY);
        }
    }

    free(runs);
    mask_free(&occupied);
}
