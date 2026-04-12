//
//   * Build a TileMask of forbidden tiles from every "do not place here"
//     source (entities, decoration objects, screens, doors + 1-tile ring).
//   * Group room rects by room_id, sorted ascending; skip start + acid rooms.
//   * For each remaining room, walk its rects, collect eligible "edge floor"
//     tiles, then run a Fisher–Yates partial shuffle that consumes exactly
//     two RNG steps per emitted item (one tile pick + one prefab pick).
//
// Items land in `placement->entities` so the existing TMX writer renders
// them in the same `entities` objectgroup as game entities.

#include "items.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../lib/grid.h"
#include "../../lib/rng.h"

#define TILE_PX               32
#define ITEM_PX               16
#define DOOR_CLEARANCE_TILES  1
#define ITEM_RATE             0.28
#define RNG_SEED_XOR          0x17e90123u

typedef struct {
    const char *name;
    const char *prefab;
} ItemPrefab;

static const ItemPrefab ITEM_PREFABS[] = {
    { "pipe_segment",     "../prefabs/item_pipe_segment.ent" },
    { "cable_bundle",     "../prefabs/item_cable_bundle.ent" },
    { "broken_screen",    "../prefabs/item_broken_screen.ent" },
    { "casing_fragment",  "../prefabs/item_casing_fragment.ent" },
    { "pen_piece",        "../prefabs/item_pen_piece.ent" },
    { "plastic_bottle",   "../prefabs/item_plastic_bottle.ent" },
};
#define ITEM_PREFAB_COUNT (int)(sizeof(ITEM_PREFABS) / sizeof(ITEM_PREFABS[0]))

// ---- TileMask ---------------------------------------------------------------

typedef struct {
    uint8_t *bits;
    int w, h;
} ItemMask;

static void mask_init(ItemMask *m, int w, int h) {
    m->w = w; m->h = h;
    m->bits = (uint8_t *)calloc((size_t)(w * h), 1);
}
static void mask_free(ItemMask *m) { free(m->bits); m->bits = NULL; }

static void mask_set(ItemMask *m, int x, int y) {
    if (x < 0 || y < 0 || x >= m->w || y >= m->h) return;
    m->bits[y * m->w + x] = 1;
}
static bool mask_has_idx(const ItemMask *m, int idx) {
    if (idx < 0 || idx >= m->w * m->h) return false;
    return m->bits[idx] != 0;
}
static void mask_set_idx(ItemMask *m, int idx) {
    if (idx < 0 || idx >= m->w * m->h) return;
    m->bits[idx] = 1;
}

// ---- Mulberry32 closure --------------------------------

static double item_rng_next(uint32_t *state) {
    double v = 0.0;
    *state = rng_next(*state, &v);
    return v;
}

// ---- Occupancy builders -----------------------------------------------------

static void add_entities_occupied(ItemMask *m, const Placement *placement) {
    if (!placement) return;
    for (int i = 0; i < placement->entity_count; i++) {
        const PlacedEntity *e = &placement->entities[i];
        double ew = e->w > 0 ? (double)e->w : 1.0;
        double eh = e->h > 0 ? (double)e->h : 1.0;
        int x0 = (int)floor(e->x / TILE_PX);
        int y0 = (int)floor(e->y / TILE_PX);
        int x1 = (int)floor((e->x + ew - 0.001) / TILE_PX);
        int y1 = (int)floor((e->y + eh - 0.001) / TILE_PX);
        for (int y = y0; y <= y1; y++) {
            for (int x = x0; x <= x1; x++) mask_set(m, x, y);
        }
    }
}

static void add_deco_objects_occupied(ItemMask *m, const DecoObjectList *objs) {
    if (!objs) return;
    for (int i = 0; i < objs->count; i++) {
        const DecoObject *o = &objs->data[i];
        double ow = TILE_PX, oh = TILE_PX; // all decoration objects are 32x32
        int x0 = (int)floor((double)o->x / TILE_PX);
        int y0 = (int)floor((double)o->y / TILE_PX);
        int x1 = (int)floor(((double)o->x + ow - 0.001) / TILE_PX);
        int y1 = (int)floor(((double)o->y + oh - 0.001) / TILE_PX);
        for (int y = y0; y <= y1; y++) {
            for (int x = x0; x <= x1; x++) mask_set(m, x, y);
        }
    }
}

static void add_screens_occupied(ItemMask *m, const Decorations *deco, int w, int h) {
    if (!deco || !deco->screens) return;
    if (deco->screens_w != w || deco->screens_h != h) return;
    int n = w * h;
    for (int i = 0; i < n; i++) {
        if (deco->screens[i] != 0) mask_set_idx(m, i);
    }
}

static void add_doors_occupied(ItemMask *m, const Areas *areas) {
    if (!areas) return;
    for (int i = 0; i < areas->door_count; i++) {
        const DoorAreaRect *d = &areas->doors[i];
        int dw = d->w > 0 ? d->w : 1;
        int dh = d->h > 0 ? d->h : 1;
        for (int dy = d->y - DOOR_CLEARANCE_TILES; dy < d->y + dh + DOOR_CLEARANCE_TILES; dy++) {
            for (int dx = d->x - DOOR_CLEARANCE_TILES; dx < d->x + dw + DOOR_CLEARANCE_TILES; dx++) {
                mask_set(m, dx, dy);
            }
        }
    }
}

// ---- Geometry helpers -------------------------------------------------------

static bool in_room_rect_union(const RoomAreaRect *const *rects, int count, int x, int y) {
    for (int i = 0; i < count; i++) {
        const RoomAreaRect *r = rects[i];
        if (x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h) return true;
    }
    return false;
}

static bool is_near_room_edge(const RoomAreaRect *const *rects, int rect_count,
                              const int32_t *walls, const uint8_t *cells,
                              int w, int h, int x, int y) {
    static const int dxs[4] = { 1, -1, 0, 0 };
    static const int dys[4] = { 0, 0, 1, -1 };
    for (int k = 0; k < 4; k++) {
        int nx = x + dxs[k];
        int ny = y + dys[k];
        if (nx < 0 || ny < 0 || nx >= w || ny >= h) return true;
        int ni = ny * w + nx;
        if (walls[ni] != 0) return true;
        if (cells[ni] != CELL_ROOM) return true;
        if (!in_room_rect_union(rects, rect_count, nx, ny)) return true;
    }
    return false;
}

static bool is_acid_room_rect(const Areas *areas, const int *rect_count_by_room_id,
                              const RoomAreaRect *rect) {
    if (!rect) return false;
    int rid = rect->room_id;
    if (rid < 0 || rid >= areas->room_meta_count || !areas->room_meta) return false;
    const RoomMeta *meta = &areas->room_meta[rid];
    if (meta->area_type != AREA_TYPE_CORRIDOR) return false;
    if (meta->color != ROOM_COLOR_RED) return false;
    if (rect_count_by_room_id[rid] != 1) return false;
    int rw = rect->w > 0 ? rect->w : 1;
    int rh = rect->h > 0 ? rect->h : 1;
    if (rw < 4 || rw > 5 || rh < 3) return false;
    return true;
}

// ---- Per-room placement -----------------------------------------------------

static void collect_eligible_tiles(int *out, int *out_count, ItemMask *seen,
                                   const RoomAreaRect *const *rects, int rect_count,
                                   const int32_t *walls, const uint8_t *cells,
                                   int w, int h, const ItemMask *occupied) {
    for (int r = 0; r < rect_count; r++) {
        const RoomAreaRect *rect = rects[r];
        for (int y = rect->y; y < rect->y + rect->h; y++) {
            for (int x = rect->x; x < rect->x + rect->w; x++) {
                int idx = y * w + x;
                if (idx < 0 || idx >= w * h) continue;
                if (mask_has_idx(seen, idx)) continue;
                mask_set_idx(seen, idx);
                if (cells[idx] != CELL_ROOM) continue;
                if (walls[idx] != 0) continue;
                if (mask_has_idx(occupied, idx)) continue;
                if (!is_near_room_edge(rects, rect_count, walls, cells, w, h, x, y)) continue;
                out[(*out_count)++] = idx;
            }
        }
    }
}

// Fisher–Yates partial shuffle. Picks `k` distinct tiles, emits one item per
static void pick_and_emit_items(uint32_t *rng_state, int *eligible, int eligible_count,
                                int k, int w, Placement *placement) {
    int picks = k < eligible_count ? k : eligible_count;
    for (int i = 0; i < picks; i++) {
        double v_tile = item_rng_next(rng_state);
        int span = eligible_count - i;
        int j = i + (int)floor(v_tile * (double)span);
        if (j < i) j = i;
        if (j >= eligible_count) j = eligible_count - 1;
        int tmp = eligible[i];
        eligible[i] = eligible[j];
        eligible[j] = tmp;

        int idx = eligible[i];
        int tx = idx % w;
        int ty = idx / w;
        double v_item = item_rng_next(rng_state);
        int item_idx = (int)floor(v_item * (double)ITEM_PREFAB_COUNT) % ITEM_PREFAB_COUNT;
        const ItemPrefab *proto = &ITEM_PREFABS[item_idx];

        // Append directly to placement->entities. We don't reuse
        // placement_push_entity() here so this phase keeps no build-time
        // dependency on phases/05.
        if (placement->entity_count == placement->entity_cap) {
            int cap = placement->entity_cap ? placement->entity_cap * 2 : 16;
            PlacedEntity *ne = (PlacedEntity *)realloc(placement->entities,
                                                      sizeof(PlacedEntity) * (size_t)cap);
            if (!ne) return;
            placement->entities = ne;
            placement->entity_cap = cap;
        }
        PlacedEntity *e = &placement->entities[placement->entity_count++];
        memset(e, 0, sizeof(*e));
        snprintf(e->name, sizeof(e->name), "%s", proto->name);
        snprintf(e->prefab, sizeof(e->prefab), "%s", proto->prefab);
        e->x = (double)tx * TILE_PX + (double)(TILE_PX - ITEM_PX) / 2.0;
        e->y = (double)ty * TILE_PX + (double)(TILE_PX - ITEM_PX) / 2.0;
        e->w = ITEM_PX;
        e->h = ITEM_PX;
    }
}

// ---- Room grouping (rects-by-room_id, ascending) ----------------------------

typedef struct {
    int room_id;
    const RoomAreaRect **rects;
    int rect_count;
    int rect_cap;
} RoomBucket;

static int cmp_room_bucket_id(const void *a, const void *b) {
    const RoomBucket *ra = (const RoomBucket *)a;
    const RoomBucket *rb = (const RoomBucket *)b;
    if (ra->room_id < rb->room_id) return -1;
    if (ra->room_id > rb->room_id) return  1;
    return 0;
}

// ---- Entry point ------------------------------------------------------------

int place_items(const Dungeon *dungeon,
                const Areas *areas,
                Placement *placement,
                const Decorations *decorations,
                uint32_t seed) {
    if (!dungeon || !dungeon->tiled_walls || !areas || !placement) return 0;

    int w = dungeon->grid.width;
    int h = dungeon->grid.height;
    const int32_t *walls = dungeon->tiled_walls;
    const uint8_t *cells = dungeon->grid.cells;

    // Build occupancy mask.
    ItemMask occupied;
    mask_init(&occupied, w, h);
    add_entities_occupied(&occupied, placement);
    if (decorations) {
        add_deco_objects_occupied(&occupied, &decorations->computers);
        add_deco_objects_occupied(&occupied, &decorations->teaching);
        add_deco_objects_occupied(&occupied, &decorations->boxes);
        add_deco_objects_occupied(&occupied, &decorations->bins);
    }
    add_screens_occupied(&occupied, decorations, w, h);
    add_doors_occupied(&occupied, areas);

    // Per-room rect counts (used by acid-room test).
    int *rect_count_by_room_id = NULL;
    if (areas->room_meta_count > 0) {
        rect_count_by_room_id = (int *)calloc((size_t)areas->room_meta_count, sizeof(int));
    }
    if (rect_count_by_room_id) {
        for (int i = 0; i < areas->room_count; i++) {
            int rid = areas->rooms[i].room_id;
            if (rid >= 0 && rid < areas->room_meta_count) rect_count_by_room_id[rid]++;
        }
    }

    // Group rects by room_id, preserving insertion order within each bucket
    //.
    int bucket_count = 0;
    int bucket_cap = 16;
    RoomBucket *buckets = (RoomBucket *)calloc((size_t)bucket_cap, sizeof(RoomBucket));
    for (int i = 0; i < areas->room_count; i++) {
        const RoomAreaRect *rect = &areas->rooms[i];
        int rid = rect->room_id;
        // find / create bucket
        RoomBucket *b = NULL;
        for (int k = 0; k < bucket_count; k++) {
            if (buckets[k].room_id == rid) { b = &buckets[k]; break; }
        }
        if (!b) {
            if (bucket_count == bucket_cap) {
                bucket_cap *= 2;
                buckets = (RoomBucket *)realloc(buckets, sizeof(RoomBucket) * (size_t)bucket_cap);
                memset(buckets + bucket_count, 0, sizeof(RoomBucket) * (size_t)(bucket_cap - bucket_count));
            }
            b = &buckets[bucket_count++];
            b->room_id = rid;
            b->rect_cap = 4;
            b->rects = (const RoomAreaRect **)calloc((size_t)b->rect_cap, sizeof(RoomAreaRect *));
        }
        if (b->rect_count == b->rect_cap) {
            b->rect_cap *= 2;
            b->rects = (const RoomAreaRect **)realloc(b->rects, sizeof(RoomAreaRect *) * (size_t)b->rect_cap);
        }
        b->rects[b->rect_count++] = rect;
    }

    // Sort buckets by room_id ascending so iteration 
    // Object.keys(rectCountByRoomId).sort((a,b)=>a-b).
    qsort(buckets, (size_t)bucket_count, sizeof(RoomBucket), cmp_room_bucket_id);

    uint32_t rng_state = (seed ^ RNG_SEED_XOR);
    if (rng_state == 0) rng_state = 0xdeadbeef;

    ItemMask seen;
    mask_init(&seen, w, h);

    int *eligible = (int *)malloc(sizeof(int) * (size_t)(w * h));
    int items_emitted_before = placement->entity_count;

    for (int bi = 0; bi < bucket_count; bi++) {
        const RoomBucket *b = &buckets[bi];
        const RoomMeta *meta = NULL;
        if (b->room_id >= 0 && b->room_id < areas->room_meta_count && areas->room_meta) {
            meta = &areas->room_meta[b->room_id];
        }
        if (meta && meta->area_type == AREA_TYPE_START) continue;
        if (b->rect_count == 1 && rect_count_by_room_id &&
            is_acid_room_rect(areas, rect_count_by_room_id, b->rects[0])) continue;

        int eligible_count = 0;
        collect_eligible_tiles(eligible, &eligible_count, &seen,
                               b->rects, b->rect_count,
                               walls, cells, w, h, &occupied);
        if (eligible_count == 0) continue;
        int count = (int)floor((double)eligible_count * ITEM_RATE + 0.5);
        if (count <= 0) continue;
        pick_and_emit_items(&rng_state, eligible, eligible_count, count, w, placement);
    }

    free(eligible);
    mask_free(&seen);
    mask_free(&occupied);
    for (int i = 0; i < bucket_count; i++) free((void *)buckets[i].rects);
    free(buckets);
    free(rect_count_by_room_id);

    return placement->entity_count - items_emitted_before;
}
