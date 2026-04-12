// No RNG: purely geometric.

#include "internal.h"

#include <stdlib.h>
#include <string.h>

#define SCREEN_LEFT_GID   974
#define SCREEN_RIGHT_GID  975
#define PLAIN_WALL_GID    6
#define MIN_RUN           2
#define MIN_BARE_RUN      2
#define MIN_ROOM_WIDTH    6

static bool is_strut_port(int32_t gid) {
    return gid == 4 || gid == 8 || gid == 374 || gid == 378;
}
static bool is_door(int32_t gid) {
    return gid == 1212 || gid == 1213 || gid == 1332;
}

static int32_t *ensure_screens_layer(DecoState *s) {
    if (!s->out->screens) {
        s->out->screens = calloc((size_t)(s->w * s->h), sizeof(int32_t));
        s->out->screens_w = s->w;
        s->out->screens_h = s->h;
    }
    return s->out->screens;
}

static int pure_offset(int L) { return (L - 2) / 2; }
static int bare_offset(int L) { return (L - 1) / 2; }

static void place_screen_pair(DecoState *s, int row, int run_start, int offset) {
    int32_t *layer = ensure_screens_layer(s);
    int left_col = run_start + offset;
    layer[row * s->w + left_col]     = SCREEN_LEFT_GID;
    layer[row * s->w + left_col + 1] = SCREEN_RIGHT_GID;

    // Conservative: claim the floor tiles directly above and below both screen
    // tiles so bins/boxes don't stack on the same column.
    for (int dx = 0; dx <= 1; dx++) {
        int col = left_col + dx;
        if (row - 1 >= 0)     tm_add(&s->occupied, col, row - 1);
        if (row + 1 < s->h)   tm_add(&s->occupied, col, row + 1);
    }
}

// Expand from `seed_col` outward along `wall_row` while walls != 0.
static void expand_wall_segment(const DecoState *s, int wall_row, int seed_col,
                                int *out_left, int *out_right) {
    int left = seed_col, right = seed_col;
    while (left > 0 && s->walls[wall_row * s->w + (left - 1)] != 0) left--;
    while (right < s->w - 1 && s->walls[wall_row * s->w + (right + 1)] != 0) right++;
    *out_left = left; *out_right = right;
}

typedef struct {
    int start, length;
    int32_t left_bound, right_bound;
} PureRun;

typedef struct {
    int start, length;
} BareRun;

// Pass-level buffers for a single rect. Cap = wall length + 1.
static void process_top_wall(DecoState *s, const RoomAreaRect *rect) {
    int wall_row = rect->y - 1;
    if (wall_row < 0) return;

    int seed_col = rect->x + rect->w / 2;
    int col_start, col_end;
    expand_wall_segment(s, wall_row, seed_col, &col_start, &col_end);
    int span = col_end - col_start + 2;

    PureRun *pure_runs = malloc(sizeof(PureRun) * (size_t)span);
    BareRun *bare_runs = malloc(sizeof(BareRun) * (size_t)span);
    int pure_count = 0, bare_count = 0;

    int pure_start = -1;
    int bare_start = -1;
    int32_t last_non_plain = 0;

    for (int x = col_start; x <= col_end + 1; x++) {
        int32_t gid = (x <= col_end) ? s->walls[wall_row * s->w + x] : 0;
        bool door = is_door(gid);
        int wall_idx = wall_row * s->w + x;
        int floor_below = (wall_row + 1) * s->w + x;
        int floor_above = (wall_row - 1) * s->w + x;
        bool door_adjacent =
            (wall_row + 1 < s->h && tm_has_idx(&s->door_blocked, floor_below)) ||
            (wall_row - 1 >= 0   && tm_has_idx(&s->door_blocked, floor_above));
        bool floor_below_is_room = (wall_row + 1 < s->h)
            && s->cells[floor_below] == CELL_ROOM
            && s->walls[floor_below] == 0;
        bool floor_below_occupied = (wall_row + 1 < s->h) && tm_has_idx(&s->occupied, floor_below);
        bool blocked = (x <= col_end) && (
            tm_has_idx(&s->occupied, wall_idx)
            || door_adjacent
            || !floor_below_is_room
            || floor_below_occupied
        );

        bool is_plain = (gid == PLAIN_WALL_GID) && !blocked && !door;
        bool is_bare  = (is_plain || (is_strut_port(gid) && !blocked)) && !door;

        if (is_plain) {
            if (pure_start < 0) pure_start = x;
        } else {
            if (pure_start >= 0) {
                pure_runs[pure_count++] = (PureRun){
                    .start = pure_start, .length = x - pure_start,
                    .left_bound = last_non_plain, .right_bound = gid,
                };
                pure_start = -1;
            }
            last_non_plain = gid;
        }
        if (is_bare) {
            if (bare_start < 0) bare_start = x;
        } else {
            if (bare_start >= 0) {
                bare_runs[bare_count++] = (BareRun){
                    .start = bare_start, .length = x - bare_start,
                };
                bare_start = -1;
            }
        }
    }
    // Drop pure runs that are strut-sandwiched on both sides, or too short.
    // Then place in every surviving pure run.
    bool any_pure_long_enough = false;
    for (int i = 0; i < pure_count; i++) {
        PureRun *r = &pure_runs[i];
        if (r->length >= MIN_RUN) any_pure_long_enough = true;
        if (r->length < MIN_RUN) continue;
        if (is_strut_port(r->left_bound) && is_strut_port(r->right_bound)) continue;
        place_screen_pair(s, wall_row, r->start, pure_offset(r->length));
    }

    // Fallback: longest bare run, but only when no pure run was long enough
    // in the first place. A pure run that got dropped for being sandwiched
    // still counts — the wall is already "too busy" for a bare fallback.
    if (!any_pure_long_enough) {
        BareRun best = { .start = -1, .length = 0 };
        for (int i = 0; i < bare_count; i++) {
            if (bare_runs[i].length < MIN_BARE_RUN) continue;
            if (bare_runs[i].length > best.length) best = bare_runs[i];
        }
        if (best.start >= 0) {
            place_screen_pair(s, wall_row, best.start, bare_offset(best.length));
        }
    }

    free(pure_runs);
    free(bare_runs);
}

void deco_place_screens(DecoState *s) {
    for (int i = 0; i < s->room_count; i++) {
        const RoomAreaRect *rect = &s->rooms[i];
        if (deco_is_acid_room_rect(s, rect)) continue;
        if (rect->w < MIN_ROOM_WIDTH) continue;
        process_top_wall(s, rect);
    }
}
