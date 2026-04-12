// Template sprite data is embedded inline as static const tables so this file
// is the sole source of truth for teaching sprite layout on the C side. Keep

#include "internal.h"

#include <stdlib.h>

#define PLACE_CHANCE        0.55
#define MIN_ROOM_WIDTH      4
#define MIN_ROOM_HEIGHT     3
#define ANCHOR_Y_NUDGE      9

typedef struct {
    uint32_t gid;
    int dx, dy;
} Sprite;

typedef struct {
    int width_px, height_px;
    const Sprite *sprites;
    int sprite_count;
} Template;

// ---- T1_HALF: 2x2, 1 board + 12 chairs ----
static const Sprite HALF_0[] = {
    {983,13,32},{1031,3,49},{1031,12,49},{1031,21,49},{1031,30,49},
    {1031,0,54},{1031,9,54},{1031,18,54},{1031,27,54},
    {1031,3,59},{1031,12,59},{1031,21,59},{1031,30,59},
};
static const Sprite HALF_1[] = {
    {984,9,32},{1031,0,49},{1031,9,49},{1031,18,49},{1031,27,49},
    {1031,3,54},{1031,12,54},{1031,21,54},{1031,30,54},
    {1031,0,59},{1031,9,59},{1031,18,59},{1031,27,59},
};

// ---- T1_FULL: 4x2, 2 boards + 24 chairs ----
static const Sprite FULL_0[] = {
    {1034,18,32},{983,38,34},
    {1031,3,51},{1031,12,51},{1031,21,51},{1031,30,51},
    {1031,49,51},{1031,58,51},{1031,67,51},{1031,76,51},
    {1031,0,56},{1031,9,56},{1031,18,56},{1031,27,56},
    {1031,52,56},{1031,61,56},{1031,70,56},{1031,79,56},
    {1031,3,61},{1031,12,61},{1031,21,61},{1031,30,61},
    {1031,49,61},{1031,58,61},{1031,67,61},{1031,76,61},
};
static const Sprite FULL_1[] = {
    {1034,58,32},{984,38,34},
    {1031,0,51},{1031,9,51},{1031,18,51},{1031,27,51},
    {1031,46,51},{1031,55,51},{1031,64,51},{1031,73,51},
    {1031,6,56},{1031,15,56},{1031,24,56},
    {1031,49,56},{1031,58,56},{1031,67,56},{1031,76,56},
    {1031,0,61},{1031,9,61},{1031,18,61},{1031,27,61},
    {1031,46,61},{1031,55,61},{1031,64,61},{1031,73,61},
};

// ---- T1_WITH_BINS: 5x2, 3 boards + 30 chairs + 1 bin ----
static const Sprite WITH_BINS_0[] = {
    {1034,18,32},{983,38,34},{984,71,34},{853,96,40},
    {1031,3,51},{1031,12,51},{1031,21,51},{1031,30,51},{1031,39,51},
    {1031,63,51},{1031,72,51},{1031,81,51},{1031,90,51},{1031,99,51},
    {1031,0,56},{1031,9,56},{1031,18,56},{1031,27,56},{1031,36,56},
    {1031,66,56},{1031,75,56},{1031,84,56},{1031,93,56},{1031,102,56},
    {1031,3,61},{1031,12,61},{1031,21,61},{1031,30,61},{1031,39,61},
    {1031,63,61},{1031,72,61},{1031,81,61},{1031,90,61},{1031,99,61},
};

static const Template HALF_TEMPLATES[] = {
    { .width_px = 62,  .height_px = 59, .sprites = HALF_0, .sprite_count = sizeof(HALF_0)/sizeof(HALF_0[0]) },
    { .width_px = 62,  .height_px = 59, .sprites = HALF_1, .sprite_count = sizeof(HALF_1)/sizeof(HALF_1[0]) },
};
static const Template FULL_TEMPLATES[] = {
    { .width_px = 111, .height_px = 61, .sprites = FULL_0, .sprite_count = sizeof(FULL_0)/sizeof(FULL_0[0]) },
    { .width_px = 108, .height_px = 61, .sprites = FULL_1, .sprite_count = sizeof(FULL_1)/sizeof(FULL_1[0]) },
};
static const Template WITH_BINS_TEMPLATES[] = {
    { .width_px = 134, .height_px = 61, .sprites = WITH_BINS_0, .sprite_count = sizeof(WITH_BINS_0)/sizeof(WITH_BINS_0[0]) },
};

typedef struct {
    const Template *templates;
    int count;
} Bucket;

static const Bucket LARGE_BUCKETS[] = {
    { .templates = WITH_BINS_TEMPLATES, .count = sizeof(WITH_BINS_TEMPLATES)/sizeof(WITH_BINS_TEMPLATES[0]) },
    { .templates = FULL_TEMPLATES,      .count = sizeof(FULL_TEMPLATES)/sizeof(FULL_TEMPLATES[0]) },
};
#define LARGE_BUCKET_COUNT (sizeof(LARGE_BUCKETS) / sizeof(LARGE_BUCKETS[0]))

static const Bucket STANDARD_BUCKETS[] = {
    { .templates = HALF_TEMPLATES, .count = sizeof(HALF_TEMPLATES)/sizeof(HALF_TEMPLATES[0]) },
};
#define STANDARD_BUCKET_COUNT (sizeof(STANDARD_BUCKETS) / sizeof(STANDARD_BUCKETS[0]))

static int ceil_div(int a, int b) { return (a + b - 1) / b; }
static int tile_width(const Template *t)  { return ceil_div(t->width_px,  DECO_TILE_PX); }
static int tile_height(const Template *t) { return ceil_div(t->height_px, DECO_TILE_PX); }

static bool is_bare_wall(int32_t gid) {
    return gid == 6 || gid == 4 || gid == 8 || gid == 374 || gid == 378;
}

typedef struct { int start, length; } Run;

static Run find_top_wall_floor_run(const DecoState *s, const RoomAreaRect *rect) {
    int floor_row = rect->y;
    int wall_row  = rect->y - 1;
    if (wall_row < 0) return (Run){ .start = -1, .length = 0 };

    int x0 = rect->x + 1; if (x0 < 0) x0 = 0;
    int x1 = rect->x + rect->w - 2; if (x1 > s->w - 1) x1 = s->w - 1;

    int run_start = -1;
    Run longest = { .start = -1, .length = 0 };
    for (int x = x0; x <= x1 + 1; x++) {
        bool floor_ok = x <= x1 && deco_is_floor_available(s, floor_row * s->w + x);
        bool wall_ok  = x <= x1
                     && is_bare_wall(s->walls[wall_row * s->w + x])
                     && !tm_has_idx(&s->occupied, wall_row * s->w + x);
        bool avail = floor_ok && wall_ok;
        if (avail) {
            if (run_start < 0) run_start = x;
        } else if (run_start >= 0) {
            int len = x - run_start;
            if (len > longest.length) longest = (Run){ .start = run_start, .length = len };
            run_start = -1;
        }
    }
    return longest;
}

// Pick the biggest bucket whose templates fit in `run.length`, then a random
// template from that bucket. One rand() call consumed on success.
static const Template *pick_template(DecoState *s, Run run,
                                     const Bucket *buckets, int bucket_count) {
    for (int b = 0; b < bucket_count; b++) {
        const Bucket *bucket = &buckets[b];
        int fitting_count = 0;
        // Gather fitting templates into a small stack array — max 4 per bucket
        // so this is plenty.
        const Template *fitting[8];
        for (int t = 0; t < bucket->count && fitting_count < 8; t++) {
            if (tile_width(&bucket->templates[t]) <= run.length) {
                fitting[fitting_count++] = &bucket->templates[t];
            }
        }
        if (fitting_count == 0) continue;
        size_t pick = rng_choice_index(&s->rng, (size_t)fitting_count);
        return fitting[pick];
    }
    return NULL;
}

static void emit_template(DecoState *s, const Template *t, int start_col, int wall_row) {
    int anchor_x = start_col * DECO_TILE_PX;
    int anchor_y = wall_row * DECO_TILE_PX + ANCHOR_Y_NUDGE;

    for (int i = 0; i < t->sprite_count; i++) {
        const Sprite *sp = &t->sprites[i];
        deco_emit(s, DECO_LAYER_TEACHING, sp->gid, anchor_x + sp->dx, anchor_y + sp->dy);
    }

    int floor_row = wall_row + 1;
    int th = tile_height(t);
    int tw = tile_width(t);
    for (int dy = 0; dy < th; dy++) {
        for (int dx = 0; dx < tw; dx++) {
            int cx = start_col + dx;
            int cy = floor_row + dy;
            if (cx >= 0 && cx < s->w && cy >= 0 && cy < s->h) tm_add(&s->occupied, cx, cy);
        }
    }

    // Also claim wall-row tiles covered by whiteboard sprites (gid 983/984/1034).
    for (int i = 0; i < t->sprite_count; i++) {
        const Sprite *sp = &t->sprites[i];
        if (sp->gid != 983 && sp->gid != 984 && sp->gid != 1034) continue;
        int sprite_left_col  = start_col + (sp->dx / DECO_TILE_PX);
        int sprite_right_col = start_col + ((sp->dx + DECO_TILE_PX - 1) / DECO_TILE_PX);
        for (int c = sprite_left_col; c <= sprite_right_col; c++) {
            if (c >= 0 && c < s->w && wall_row >= 0 && wall_row < s->h) {
                tm_add(&s->occupied, c, wall_row);
            }
        }
    }
}

static void run_teaching_pass(DecoState *s, const Bucket *buckets, int bucket_count) {
    for (int i = 0; i < s->room_count; i++) {
        const RoomAreaRect *rect = &s->rooms[i];
        if (deco_is_acid_room_rect(s, rect)) continue;
        if (rect->w < MIN_ROOM_WIDTH || rect->h < MIN_ROOM_HEIGHT) continue;
        if (!rng_chance(&s->rng, PLACE_CHANCE)) continue;

        Run run = find_top_wall_floor_run(s, rect);
        if (run.length < 2) continue;
        const Template *t = pick_template(s, run, buckets, bucket_count);
        if (!t) continue;
        int max_start = run.start + run.length - tile_width(t);
        int start_col = run.start + (max_start - run.start) / 2;
        emit_template(s, t, start_col, rect->y - 1);
    }
}

void deco_place_large_teaching(DecoState *s) {
    run_teaching_pass(s, LARGE_BUCKETS, LARGE_BUCKET_COUNT);
}
void deco_place_standard_teaching(DecoState *s) {
    run_teaching_pass(s, STANDARD_BUCKETS, STANDARD_BUCKET_COUNT);
}
