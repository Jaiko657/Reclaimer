// One bin per eligible inside-corner; optional bottom-wall rubbish sprite.

#include "internal.h"

#include <stdlib.h>

#define BIN_STANDARD     852u
#define BIN_FULL         853u
#define BIN_FULL_CHANCE  0.30
#define RUBBISH_CHANCE   0.20
#define TIGHT_TUCK_DX    (-7)

typedef enum { CORNER_NE, CORNER_NW, CORNER_SE, CORNER_SW, CORNER_NONE } Corner;

typedef struct {
    int x, y, idx;
    Corner corner;
} BinCandidate;

static bool is_tight_tuck_gid(int32_t gid) {
    return gid == 41 || gid == 337 || gid == 76 || gid == 40 || gid == 224;
}

static Corner detect_corner(const DecoState *s, int x, int y) {
    bool N = deco_is_wallish(s, x, y - 1);
    bool S = deco_is_wallish(s, x, y + 1);
    bool E = deco_is_wallish(s, x + 1, y);
    bool W = deco_is_wallish(s, x - 1, y);
    if (N && E) return CORNER_NE;
    if (N && W) return CORNER_NW;
    if (S && E) return CORNER_SE;
    if (S && W) return CORNER_SW;
    return CORNER_NONE;
}

static void corner_pixel(int x, int y, Corner c, int *out_px, int *out_py) {
    bool east  = c == CORNER_NE || c == CORNER_SE;
    bool south = c == CORNER_SE || c == CORNER_SW;
    *out_px = (x + (east  ? 1 : 0)) * DECO_TILE_PX;
    *out_py = (y + (south ? 1 : 0)) * DECO_TILE_PX;
}

// Bin pixel offset from the inside-corner pixel. East corners push the sprite
// to the right (+4), west corners to the left (-28). Top corners sit higher
// in the cell (+19), bottom corners lower (+9). A tight-tuck gid on the
// side-wall column shifts dx by -7 so the sprite hugs the visible wall.
static void bin_offset(const DecoState *s, const BinCandidate *c, int *out_dx, int *out_dy) {
    int dx = 0, dy = 0;
    switch (c->corner) {
        case CORNER_NE: dx =   4; dy = 19; break;
        case CORNER_NW: dx = -28; dy = 19; break;
        case CORNER_SE: dx =   4; dy =  9; break;
        case CORNER_SW: dx = -28; dy =  9; break;
        default: break;
    }
    int side_wall_col = (c->corner == CORNER_NE || c->corner == CORNER_SE)
                      ? c->x + 1 : c->x - 1;
    if (side_wall_col >= 0 && side_wall_col < s->w) {
        int32_t gid = s->walls[c->y * s->w + side_wall_col];
        if (is_tight_tuck_gid(gid)) dx += TIGHT_TUCK_DX;
    }
    *out_dx = dx;
    *out_dy = dy;
}

// Reject corners at the end of a 1-tile-wide alcove.
static bool has_width(const DecoState *s, int x, int y, Corner c) {
    int horiz_floor_x = (c == CORNER_NE || c == CORNER_SE) ? x - 1 : x + 1;
    if (horiz_floor_x < 0 || horiz_floor_x >= s->w) return false;
    if (!deco_is_floor_available(s, y * s->w + horiz_floor_x)) return false;
    int wall_y = (c == CORNER_NE || c == CORNER_NW) ? y - 1 : y + 1;
    return deco_is_wallish(s, horiz_floor_x, wall_y);
}

static int find_candidates(const DecoState *s, const RoomAreaRect *rect,
                           BinCandidate *out, int out_cap) {
    int count = 0;
    int x0 = rect->x < 0 ? 0 : rect->x;
    int y0 = rect->y < 0 ? 0 : rect->y;
    int x1 = rect->x + rect->w - 1; if (x1 > s->w - 1) x1 = s->w - 1;
    int y1 = rect->y + rect->h - 1; if (y1 > s->h - 1) y1 = s->h - 1;

    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            int idx = y * s->w + x;
            if (!deco_is_floor_available(s, idx)) continue;
            Corner c = detect_corner(s, x, y);
            if (c == CORNER_NONE) continue;
            if (!has_width(s, x, y, c)) continue;
            if (count < out_cap) {
                out[count++] = (BinCandidate){ .x = x, .y = y, .idx = idx, .corner = c };
            }
        }
    }
    return count;
}

static void maybe_add_rubbish(DecoState *s, const BinCandidate *c, int corner_px, int corner_py) {
    bool is_bottom = c->corner == CORNER_SW || c->corner == CORNER_SE;
    if (!is_bottom) return;
    if (!rng_chance(&s->rng, RUBBISH_CHANCE)) return;
    uint32_t gid = c->corner == CORNER_SW ? 889u : 890u;
    int dx = c->corner == CORNER_SW ? -27 : -6;
    int dy = c->corner == CORNER_SW ?   7 :  6;
    deco_emit(s, DECO_LAYER_BINS, gid, corner_px + dx, corner_py + dy);
}

static void place_bin_at(DecoState *s, const BinCandidate *c) {
    int px, py;
    corner_pixel(c->x, c->y, c->corner, &px, &py);
    int dx, dy;
    bin_offset(s, c, &dx, &dy);

    uint32_t bin_gid = rng_chance(&s->rng, BIN_FULL_CHANCE) ? BIN_FULL : BIN_STANDARD;
    deco_emit(s, DECO_LAYER_BINS, bin_gid, px + dx, py + dy);
    tm_add_idx(&s->occupied, c->idx);

    maybe_add_rubbish(s, c, px, py);
}

void deco_place_bins(DecoState *s) {
    int room_w = s->w;
    int room_h = s->h;
    int cap = room_w * room_h; // upper bound; most rooms produce <20
    BinCandidate *buf = malloc(sizeof(BinCandidate) * (size_t)cap);

    for (int i = 0; i < s->room_count; i++) {
        const RoomAreaRect *rect = &s->rooms[i];
        int n = find_candidates(s, rect, buf, cap);
        if (n == 0) continue;
        size_t pick = rng_choice_index(&s->rng, (size_t)n);
        place_bin_at(s, &buf[pick]);
    }

    free(buf);
}
