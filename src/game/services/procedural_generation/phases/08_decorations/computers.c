// Each candidate is a tagged record (C1/C2/C3/C4); `emit_candidate` dispatches

#include "internal.h"

#include <limits.h>
#include <stdlib.h>

#define BOTTOM_WALL_DY_SHIFT         (-56)
#define C2_MAX_N                     4
#define C3_MIN_N                     2
#define C3_MAX_N                     4
#define C4_MAX_N                     4
#define C4_MONITOR_STEP_PX           38
#define C4_BANK_WIDTH_PX_BASE        12
#define C3_MIN_ROOM_WIDTH_TILES      6
#define C1_TIE_BREAK_BOOST           1
#define LARGE_COMPUTER_MIN_SIZE      4

typedef struct {
    uint32_t gid;
    int dx, dy;
} Sprite;

// C1 top-wall sprites.
static const Sprite C1_SPRITES_TOP[] = {
    {900,  5, 53}, {1031, 6, 57}, {983, 37, 49}, {852, 72, 48},
    {900, 91, 53}, {1031,92, 57},
};
#define C1_SPRITE_COUNT (sizeof(C1_SPRITES_TOP)/sizeof(C1_SPRITES_TOP[0]))

// C2 per-desk sprites (top-wall).
static const Sprite C2_DESK_TOP[] = {
    {900,  0, 48}, {1031, 0, 52},
};
#define C2_DESK_COUNT (sizeof(C2_DESK_TOP)/sizeof(C2_DESK_TOP[0]))

// C3 per-desk sprites (side walls).
static const Sprite C3_DESK_LEFT[] = {
    {900,  5, 29}, {1031, 6, 33},
};
static const Sprite C3_DESK_RIGHT[] = {
    {900, -5, 29}, {1031,-4, 33},
};
#define C3_DESK_COUNT (sizeof(C3_DESK_LEFT)/sizeof(C3_DESK_LEFT[0]))

// C4 per-monitor sprites (bottom-wall reference layer).
static const Sprite C4_MONITOR_BOTTOM[] = {
    {907, 0,  2}, {1032, 2, -8},
};
#define C4_MONITOR_SPRITE_COUNT (sizeof(C4_MONITOR_BOTTOM)/sizeof(C4_MONITOR_BOTTOM[0]))
#define C4_DECOR_DY_BOTTOM  7
#define C4_DECOR_DX_BASE    18

typedef enum { WALL_TOP, WALL_BOTTOM, WALL_LEFT, WALL_RIGHT } WallSide;
typedef enum { KIND_C1, KIND_C2, KIND_C3, KIND_C4 } CompKind;

typedef struct {
    CompKind kind;
    int size; // tile footprint for scoring
    WallSide wall_side;
    // C1/C2/C4: start_col on wall_row/floor_row; C3: wall_col/floor_col + start_row
    int start_col, wall_row, floor_row;
    int wall_col, floor_col, start_row;
    int n;
} CompCandidate;

typedef struct { int start, length; } Run;

// ---- Footprint helpers ----

static int c4_bank_tile_width(int n) {
    int numerator = C4_MONITOR_STEP_PX * n + C4_BANK_WIDTH_PX_BASE;
    return (numerator + DECO_TILE_PX - 1) / DECO_TILE_PX;
}
static int c4_max_n(int L) {
    int n = (L * DECO_TILE_PX - C4_BANK_WIDTH_PX_BASE) / C4_MONITOR_STEP_PX;
    if (n < 0) n = 0;
    if (n > C4_MAX_N) n = C4_MAX_N;
    return n;
}

// ---- Emitters ----

static void claim_horizontal_footprint(DecoState *s, WallSide side, int start_col,
                                       int wall_row, int floor_row, int width) {
    for (int i = 0; i < width; i++) {
        tm_add(&s->occupied, start_col + i, floor_row);
        if (side == WALL_TOP) tm_add(&s->occupied, start_col + i, wall_row);
    }
}

static void emit_C1(DecoState *s, WallSide side, int start_col, int wall_row, int floor_row) {
    int shift = side == WALL_BOTTOM ? BOTTOM_WALL_DY_SHIFT : 0;
    int ax = start_col * DECO_TILE_PX;
    int ay = wall_row * DECO_TILE_PX;
    for (size_t i = 0; i < C1_SPRITE_COUNT; i++) {
        const Sprite *sp = &C1_SPRITES_TOP[i];
        deco_emit(s, DECO_LAYER_COMPUTERS, sp->gid, ax + sp->dx, ay + sp->dy + shift);
    }
    claim_horizontal_footprint(s, side, start_col, wall_row, floor_row, 4);
}

static void emit_C2(DecoState *s, WallSide side, int start_col, int wall_row, int floor_row, int n) {
    int shift = side == WALL_BOTTOM ? BOTTOM_WALL_DY_SHIFT : 0;
    int ay = wall_row * DECO_TILE_PX;
    for (int i = 0; i < n; i++) {
        int ax = (start_col + i) * DECO_TILE_PX;
        for (size_t k = 0; k < C2_DESK_COUNT; k++) {
            const Sprite *sp = &C2_DESK_TOP[k];
            deco_emit(s, DECO_LAYER_COMPUTERS, sp->gid, ax + sp->dx, ay + sp->dy + shift);
        }
    }
    claim_horizontal_footprint(s, side, start_col, wall_row, floor_row, n);
}

static void emit_C3(DecoState *s, WallSide side, int wall_col, int floor_col, int start_row, int n) {
    const Sprite *desk = (side == WALL_LEFT) ? C3_DESK_LEFT : C3_DESK_RIGHT;
    int ax = wall_col * DECO_TILE_PX;
    for (int i = 0; i < n; i++) {
        int ay = (start_row + i) * DECO_TILE_PX;
        for (size_t k = 0; k < C3_DESK_COUNT; k++) {
            const Sprite *sp = &desk[k];
            deco_emit(s, DECO_LAYER_COMPUTERS, sp->gid, ax + sp->dx, ay + sp->dy);
        }
    }
    for (int i = 0; i < n; i++) tm_add(&s->occupied, floor_col, start_row + i);
}

static void emit_C4(DecoState *s, WallSide side, int start_col, int wall_row, int floor_row, int n) {
    bool top_wall = (side == WALL_TOP);
    int monitor_shift = top_wall ? -BOTTOM_WALL_DY_SHIFT : 0;
    int decor_dy = C4_DECOR_DY_BOTTOM + monitor_shift;
    int ax = start_col * DECO_TILE_PX;
    int ay = wall_row * DECO_TILE_PX;

    for (int i = 0; i < n; i++) {
        int step_x = C4_MONITOR_STEP_PX * i;
        for (size_t k = 0; k < C4_MONITOR_SPRITE_COUNT; k++) {
            const Sprite *sp = &C4_MONITOR_BOTTOM[k];
            deco_emit(s, DECO_LAYER_COMPUTERS, sp->gid,
                      ax + sp->dx + step_x, ay + sp->dy + monitor_shift);
        }
    }
    for (int i = 0; i < n; i++) {
        uint32_t gid = (n == 1 || i > 0) ? 853u : 852u;
        int dx = C4_DECOR_DX_BASE + C4_MONITOR_STEP_PX * i;
        deco_emit(s, DECO_LAYER_COMPUTERS, gid, ax + dx, ay + decor_dy);
    }

    claim_horizontal_footprint(s, side, start_col, wall_row, floor_row, c4_bank_tile_width(n));
}

static void emit_candidate(DecoState *s, const CompCandidate *c) {
    switch (c->kind) {
        case KIND_C1: emit_C1(s, c->wall_side, c->start_col, c->wall_row, c->floor_row); break;
        case KIND_C2: emit_C2(s, c->wall_side, c->start_col, c->wall_row, c->floor_row, c->n); break;
        case KIND_C3: emit_C3(s, c->wall_side, c->wall_col,  c->floor_col, c->start_row, c->n); break;
        case KIND_C4: emit_C4(s, c->wall_side, c->start_col, c->wall_row, c->floor_row, c->n); break;
    }
}

// ---- Run scanners ----

static int find_runs_horizontal(const DecoState *s, int row, int col_start, int col_end,
                                Run *out, int out_cap) {
    int count = 0;
    int start = -1;
    for (int c = col_start; c <= col_end + 1; c++) {
        bool avail = c <= col_end && deco_is_floor_available(s, row * s->w + c);
        if (avail) {
            if (start < 0) start = c;
        } else if (start >= 0) {
            if (count < out_cap) out[count++] = (Run){ .start = start, .length = c - start };
            start = -1;
        }
    }
    return count;
}

static int find_runs_vertical(const DecoState *s, int col, int row_start, int row_end,
                              Run *out, int out_cap) {
    int count = 0;
    int start = -1;
    for (int r = row_start; r <= row_end + 1; r++) {
        bool avail = r <= row_end && deco_is_floor_available(s, r * s->w + col);
        if (avail) {
            if (start < 0) start = r;
        } else if (start >= 0) {
            if (count < out_cap) out[count++] = (Run){ .start = start, .length = r - start };
            start = -1;
        }
    }
    return count;
}

// ---- Candidate collection (horizontal walls) ----

static bool spillover_clear(const DecoState *s, int spillover_row, int start, int width) {
    if (spillover_row < 0 || spillover_row >= s->h) return true;
    for (int c = start; c < start + width; c++) {
        if (tm_has_idx(&s->occupied, spillover_row * s->w + c)) return false;
    }
    return true;
}

// Try every position in the run where a footprint of `width` fits with both
// continuous wall and clear spillover row. Returns start col, or -1.
static int run_is_walled(const DecoState *s, Run run, int wall_row, int spillover_row, int width) {
    for (int start = run.start; start + width - 1 < run.start + run.length; start++) {
        if (!deco_wall_is_continuous(s, DECO_DIR_HORIZONTAL, wall_row, start, start + width - 1)) continue;
        if (!spillover_clear(s, spillover_row, start, width)) continue;
        return start;
    }
    return -1;
}

typedef struct {
    CompCandidate *data;
    int count;
    int capacity;
} CandidateList;

static void cand_push(CandidateList *l, CompCandidate c) {
    if (l->count >= l->capacity) {
        int cap = l->capacity ? l->capacity * 2 : 16;
        l->data = realloc(l->data, sizeof(CompCandidate) * (size_t)cap);
        l->capacity = cap;
    }
    l->data[l->count++] = c;
}

static void collect_horizontal(DecoState *s, WallSide side, int wall_row, int floor_row,
                               int col_start, int col_end, CandidateList *out) {
    int runs_cap = (col_end - col_start + 2) / 2 + 2;
    Run *runs = malloc(sizeof(Run) * (size_t)runs_cap);
    int run_count = find_runs_horizontal(s, floor_row, col_start, col_end, runs, runs_cap);
    int spillover_row = floor_row - 1;

    for (int r = 0; r < run_count; r++) {
        Run run = runs[r];
        int L = run.length;

        // "random start" that always lands on `walled` (the sub-run is
        // exactly 4 wide), so we consume one step here to match the stream.
        if (L >= 4) {
            int walled = run_is_walled(s, run, wall_row, spillover_row, 4);
            if (walled >= 0) {
                (void)rng_next_int(&s->rng, walled, walled);
                CompCandidate c = {
                    .kind = KIND_C1, .size = 4 + C1_TIE_BREAK_BOOST,
                    .wall_side = side, .start_col = walled,
                    .wall_row = wall_row, .floor_row = floor_row,
                };
                cand_push(out, c);
            }
        }

        // C2/N — largest N desks that fit and have continuous wall.
        int c2_n = (C2_MAX_N < L) ? C2_MAX_N : L;
        if (c2_n >= 1) {
            int walled = run_is_walled(s, run, wall_row, spillover_row, c2_n);
            if (walled >= 0) {
                CompCandidate c = {
                    .kind = KIND_C2, .size = c2_n,
                    .wall_side = side, .start_col = walled,
                    .wall_row = wall_row, .floor_row = floor_row, .n = c2_n,
                };
                cand_push(out, c);
            }
        }

        // C4/N — largest N monitors that fit.
        int c4_n = c4_max_n(L);
        if (c4_n >= 1) {
            int width = c4_bank_tile_width(c4_n);
            if (width <= L) {
                int walled = run_is_walled(s, run, wall_row, spillover_row, width);
                if (walled >= 0) {
                    CompCandidate c = {
                        .kind = KIND_C4, .size = width,
                        .wall_side = side, .start_col = walled,
                        .wall_row = wall_row, .floor_row = floor_row, .n = c4_n,
                    };
                    cand_push(out, c);
                }
            }
        }
    }

    free(runs);
}

// ---- Candidate collection (vertical walls — C3 only) ----

static void collect_vertical(DecoState *s, WallSide side, int wall_col, int floor_col,
                             int row_start, int row_end, int rect_width, CandidateList *out) {
    if (rect_width < C3_MIN_ROOM_WIDTH_TILES) return;

    int runs_cap = (row_end - row_start + 2) / 2 + 2;
    Run *runs = malloc(sizeof(Run) * (size_t)runs_cap);
    int run_count = find_runs_vertical(s, floor_col, row_start, row_end, runs, runs_cap);

    for (int r = 0; r < run_count; r++) {
        Run run = runs[r];
        int L = run.length;
        int c3_n = (C3_MAX_N < L) ? C3_MAX_N : L;
        if (c3_n < C3_MIN_N) continue;

        int walled = -1;
        for (int start = run.start; start + c3_n - 1 < run.start + run.length; start++) {
            if (deco_wall_is_continuous(s, DECO_DIR_VERTICAL, wall_col, start, start + c3_n - 1)) {
                walled = start;
                break;
            }
        }
        if (walled < 0) continue;
        CompCandidate c = {
            .kind = KIND_C3, .size = c3_n,
            .wall_side = side, .wall_col = wall_col, .floor_col = floor_col,
            .start_row = walled, .n = c3_n,
        };
        cand_push(out, c);
    }

    free(runs);
}

// ---- Pass entry points ----

static void collect_horizontal_candidates(DecoState *s, const RoomAreaRect *rect, CandidateList *out) {
    int inner_col_start = rect->x + 1;
    int inner_col_end   = rect->x + rect->w - 2;
    if (inner_col_start > inner_col_end) return;
    collect_horizontal(s, WALL_TOP, rect->y - 1, rect->y,
                       inner_col_start, inner_col_end, out);
    collect_horizontal(s, WALL_BOTTOM, rect->y + rect->h, rect->y + rect->h - 1,
                       inner_col_start, inner_col_end, out);
}

static void collect_vertical_candidates(DecoState *s, const RoomAreaRect *rect, CandidateList *out) {
    int inner_row_start = rect->y;
    int inner_row_end   = rect->y + rect->h - 1;
    if (inner_row_start > inner_row_end) return;
    collect_vertical(s, WALL_LEFT,  rect->x,              rect->x + 1,
                     inner_row_start, inner_row_end, rect->w, out);
    collect_vertical(s, WALL_RIGHT, rect->x + rect->w - 1, rect->x + rect->w - 2,
                     inner_row_start, inner_row_end, rect->w, out);
}

// Pick the biggest candidate with size in [min_size, max_size] and emit it,
// breaking ties with a uniform random choice. No-op if no candidate qualifies.
// Iteration order of `list` is preserved — needed for deterministic tie-break.
static void pick_and_emit_biggest(DecoState *s, const CandidateList *list,
                                  int min_size, int max_size) {
    int best = -1;
    for (int i = 0; i < list->count; i++) {
        int sz = list->data[i].size;
        if (sz < min_size || sz > max_size) continue;
        if (sz > best) best = sz;
    }
    if (best < 0) return;

    int tie_count = 0;
    for (int i = 0; i < list->count; i++) {
        if (list->data[i].size == best) tie_count++;
    }
    size_t pick = rng_choice_index(&s->rng, (size_t)tie_count);

    int seen = 0;
    for (int i = 0; i < list->count; i++) {
        if (list->data[i].size != best) continue;
        if ((size_t)seen++ == pick) { emit_candidate(s, &list->data[i]); return; }
    }
}

void deco_place_large_computers(DecoState *s) {
    for (int i = 0; i < s->room_count; i++) {
        const RoomAreaRect *rect = &s->rooms[i];
        if (deco_is_acid_room_rect(s, rect)) continue;
        CandidateList list = {0};
        collect_horizontal_candidates(s, rect, &list);
        pick_and_emit_biggest(s, &list, LARGE_COMPUTER_MIN_SIZE, INT_MAX);
        free(list.data);
    }
}

void deco_place_standard_computers(DecoState *s) {
    for (int i = 0; i < s->room_count; i++) {
        const RoomAreaRect *rect = &s->rooms[i];
        if (deco_is_acid_room_rect(s, rect)) continue;
        CandidateList list = {0};
        collect_horizontal_candidates(s, rect, &list);
        pick_and_emit_biggest(s, &list, 0, LARGE_COMPUTER_MIN_SIZE - 1);
        free(list.data);
    }
}

void deco_place_side_computers(DecoState *s) {
    for (int i = 0; i < s->room_count; i++) {
        const RoomAreaRect *rect = &s->rooms[i];
        if (deco_is_acid_room_rect(s, rect)) continue;
        CandidateList list = {0};
        collect_vertical_candidates(s, rect, &list);
        pick_and_emit_biggest(s, &list, 0, INT_MAX);
        free(list.data);
    }
}
