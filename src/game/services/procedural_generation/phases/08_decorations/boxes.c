
#include "internal.h"

#include <stdlib.h>

#define BOX_PRIMARY_GID  1009u
#define VARIANT_CHANCE   0.15
#define SKIP_ROOM_CHANCE 0.40
#define TRIANGLE_CHANCE  0.70

static const uint32_t BOX_VARIANT_GIDS[] = { 1007u, 1055u };
#define BOX_VARIANT_COUNT (sizeof(BOX_VARIANT_GIDS) / sizeof(BOX_VARIANT_GIDS[0]))

typedef struct {
    int dx, dy;
} PxOffset;

// Triangle (anchor + right + top-middle), BL pixel coords.
static const PxOffset TRIANGLE_OFFSETS[] = {
    {  0,   0 },
    { 26,   0 },
    { 13, -11 },
};
#define TRIANGLE_COUNT (sizeof(TRIANGLE_OFFSETS) / sizeof(TRIANGLE_OFFSETS[0]))

typedef struct {
    int x, y, idx;
    int score;
} BoxCandidate;

static uint32_t pick_box_gid(DecoState *s) {
    if (!rng_chance(&s->rng, VARIANT_CHANCE)) return BOX_PRIMARY_GID;
    return BOX_VARIANT_GIDS[rng_choice_index(&s->rng, BOX_VARIANT_COUNT)];
}

static int find_wall_adjacent_floors(const DecoState *s, const RoomAreaRect *rect,
                                     BoxCandidate *out, int out_cap) {
    int count = 0;
    int x0 = rect->x < 0 ? 0 : rect->x;
    int y0 = rect->y < 0 ? 0 : rect->y;
    int x1 = rect->x + rect->w - 1; if (x1 > s->w - 1) x1 = s->w - 1;
    int y1 = rect->y + rect->h - 1; if (y1 > s->h - 1) y1 = s->h - 1;

    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            int idx = y * s->w + x;
            if (s->cells[idx] != CELL_ROOM) continue;
            if (s->walls[idx] != 0) continue;
            if (tm_has_idx(&s->occupied, idx)) continue;
            if (tm_has_idx(&s->door_blocked, idx)) continue;

            int score = 0;
            if (deco_is_wallish(s, x, y - 1)) score++;
            if (deco_is_wallish(s, x, y + 1)) score++;
            if (deco_is_wallish(s, x - 1, y)) score++;
            if (deco_is_wallish(s, x + 1, y)) score++;
            if (score == 0) continue;
            if (count < out_cap) {
                out[count++] = (BoxCandidate){ .x = x, .y = y, .idx = idx, .score = score };
            }
        }
    }
    return count;
}

static void claim_tile(DecoState *s, int cx, int cy) {
    tm_add(&s->occupied, cx, cy);
}

static void place_cluster(DecoState *s, const BoxCandidate *anchor, bool triangle) {
    int ax = anchor->x * DECO_TILE_PX;
    int ay = (anchor->y + 1) * DECO_TILE_PX;

    if (triangle) {
        for (size_t i = 0; i < TRIANGLE_COUNT; i++) {
            deco_emit(s, DECO_LAYER_BOXES, pick_box_gid(s),
                      ax + TRIANGLE_OFFSETS[i].dx, ay + TRIANGLE_OFFSETS[i].dy);
        }
        claim_tile(s, anchor->x,     anchor->y);
        claim_tile(s, anchor->x + 1, anchor->y);
        claim_tile(s, anchor->x,     anchor->y - 1);
        claim_tile(s, anchor->x + 1, anchor->y - 1);
    } else {
        deco_emit(s, DECO_LAYER_BOXES, pick_box_gid(s), ax, ay);
        claim_tile(s, anchor->x, anchor->y);
    }
}

void deco_place_boxes(DecoState *s) {
    int cap = s->w * s->h;
    BoxCandidate *buf = malloc(sizeof(BoxCandidate) * (size_t)cap);
    BoxCandidate *top = malloc(sizeof(BoxCandidate) * (size_t)cap);

    for (int i = 0; i < s->room_count; i++) {
        const RoomAreaRect *rect = &s->rooms[i];
        if (deco_is_acid_room_rect(s, rect)) continue;
        if (rng_chance(&s->rng, SKIP_ROOM_CHANCE)) continue;

        int n = find_wall_adjacent_floors(s, rect, buf, cap);
        if (n == 0) continue;

        int best_score = 0;
        for (int k = 0; k < n; k++) if (buf[k].score > best_score) best_score = buf[k].score;

        int top_count = 0;
        for (int k = 0; k < n; k++) if (buf[k].score == best_score) top[top_count++] = buf[k];
        size_t pick = rng_choice_index(&s->rng, (size_t)top_count);
        BoxCandidate anchor = top[pick];

        bool triangle = rng_chance(&s->rng, TRIANGLE_CHANCE);
        place_cluster(s, &anchor, triangle);
    }

    free(top);
    free(buf);
}
