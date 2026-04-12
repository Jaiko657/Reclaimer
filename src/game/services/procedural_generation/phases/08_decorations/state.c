
#include "internal.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static const char *HOSTILE_ENTITY_PREFIXES[] = {
    "mech_room_",
    "security_system_room_",
    "security_node_room_",
    "drone_room_",
};
#define HOSTILE_PREFIX_COUNT (sizeof(HOSTILE_ENTITY_PREFIXES) / sizeof(HOSTILE_ENTITY_PREFIXES[0]))
#define HOSTILE_CLEARANCE    1
#define DOOR_CLEARANCE_TILES 1

// ---- TileMask ----

static void tm_init(TileMask *m, int w, int h) {
    m->w = w; m->h = h;
    m->bits = calloc((size_t)(w * h), 1);
}
static void tm_free(TileMask *m) { free(m->bits); m->bits = NULL; }

bool tm_has(const TileMask *m, int x, int y) {
    if (x < 0 || y < 0 || x >= m->w || y >= m->h) return false;
    return m->bits[y * m->w + x] != 0;
}
void tm_add(TileMask *m, int x, int y) {
    if (x < 0 || y < 0 || x >= m->w || y >= m->h) return;
    m->bits[y * m->w + x] = 1;
}
bool tm_has_idx(const TileMask *m, int idx) {
    if (idx < 0 || idx >= m->w * m->h) return false;
    return m->bits[idx] != 0;
}
void tm_add_idx(TileMask *m, int idx) {
    if (idx < 0 || idx >= m->w * m->h) return;
    m->bits[idx] = 1;
}

// ---- DecoObjectList ----

static void list_push(DecoObjectList *l, DecoObject obj) {
    if (l->count >= l->capacity) {
        int new_cap = l->capacity ? l->capacity * 2 : 16;
        l->data = realloc(l->data, sizeof(DecoObject) * (size_t)new_cap);
        l->capacity = new_cap;
    }
    l->data[l->count++] = obj;
}

// ---- Occupied / door-blocked builders ----

static bool starts_with(const char *s, const char *prefix) {
    if (!s || !prefix) return false;
    while (*prefix) {
        if (*s++ != *prefix++) return false;
    }
    return true;
}

static bool is_hostile_entity(const char *name) {
    if (!name || !*name) return false;
    for (size_t i = 0; i < HOSTILE_PREFIX_COUNT; i++) {
        if (starts_with(name, HOSTILE_ENTITY_PREFIXES[i])) return true;
    }
    return false;
}

static void build_occupied(TileMask *out, const Placement *placement, int w, int h) {
    tm_init(out, w, h);
    if (!placement) return;
    for (int i = 0; i < placement->entity_count; i++) {
        const PlacedEntity *e = &placement->entities[i];
        double ew = e->w > 0 ? (double)e->w : 1.0;
        double eh = e->h > 0 ? (double)e->h : 1.0;
        int pad = is_hostile_entity(e->name) ? HOSTILE_CLEARANCE : 0;
        int x0 = (int)floor(e->x / DECO_TILE_PX) - pad;
        int y0 = (int)floor(e->y / DECO_TILE_PX) - pad;
        int x1 = (int)floor((e->x + ew - 0.001) / DECO_TILE_PX) + pad;
        int y1 = (int)floor((e->y + eh - 0.001) / DECO_TILE_PX) + pad;
        // tm_add silently drops out-of-bounds coords, so no clamping needed.
        for (int y = y0; y <= y1; y++) {
            for (int x = x0; x <= x1; x++) tm_add(out, x, y);
        }
    }
}

static void build_door_blocked(TileMask *out, const Areas *areas, int w, int h) {
    tm_init(out, w, h);
    if (!areas) return;
    for (int i = 0; i < areas->door_count; i++) {
        const DoorAreaRect *d = &areas->doors[i];
        int dw = d->w > 0 ? d->w : 1;
        int dh = d->h > 0 ? d->h : 1;
        for (int dy = d->y - DOOR_CLEARANCE_TILES; dy < d->y + dh + DOOR_CLEARANCE_TILES; dy++) {
            for (int dx = d->x - DOOR_CLEARANCE_TILES; dx < d->x + dw + DOOR_CLEARANCE_TILES; dx++) {
                tm_add(out, dx, dy);
            }
        }
    }
}

// ---- Rooms sort (by room_id ascending) ----

static int cmp_room_by_id(const void *a, const void *b) {
    const RoomAreaRect *ra = a;
    const RoomAreaRect *rb = b;
    if (ra->room_id < rb->room_id) return -1;
    if (ra->room_id > rb->room_id) return 1;
    return 0;
}

// ---- State init / free ----

void deco_state_init(DecoState *s,
                     const Dungeon *dungeon,
                     const Areas *areas,
                     const Placement *placement,
                     uint32_t seed,
                     Decorations *out) {
    memset(s, 0, sizeof(*s));
    int w = dungeon->grid.width;
    int h = dungeon->grid.height;

    s->w = w;
    s->h = h;
    s->walls = dungeon->tiled_walls;
    s->cells = dungeon->grid.cells;
    s->room_meta = areas ? areas->room_meta : NULL;
    s->room_meta_count = areas ? areas->room_meta_count : 0;

    // each pass entry; we sort once here and reuse the ordering everywhere.
    if (areas && areas->room_count > 0) {
        RoomAreaRect *rooms = malloc(sizeof(RoomAreaRect) * (size_t)areas->room_count);
        memcpy(rooms, areas->rooms, sizeof(RoomAreaRect) * (size_t)areas->room_count);
        qsort(rooms, (size_t)areas->room_count, sizeof(RoomAreaRect), cmp_room_by_id);
        s->rooms = rooms;
        s->room_count = areas->room_count;
    }

    if (s->room_meta_count > 0) {
        s->rect_count_by_room_id = calloc((size_t)s->room_meta_count, sizeof(int));
        for (int i = 0; i < s->room_count; i++) {
            int rid = s->rooms[i].room_id;
            if (rid >= 0 && rid < s->room_meta_count) s->rect_count_by_room_id[rid]++;
        }
    }

    build_occupied(&s->occupied, placement, w, h);
    build_door_blocked(&s->door_blocked, areas, w, h);

    s->out = out;
    memset(out, 0, sizeof(*out));
    out->screens_w = w;
    out->screens_h = h;

    s->rng = (seed ^ DECO_RNG_SEED_XOR);
    if (s->rng == 0) s->rng = 0xdeadbeefu;
}

void deco_state_free(DecoState *s) {
    free((void *)s->rooms);
    free(s->rect_count_by_room_id);
    tm_free(&s->occupied);
    tm_free(&s->door_blocked);
    memset(s, 0, sizeof(*s));
}

// ---- Emit / geometry helpers ----

void deco_emit(DecoState *s, DecoLayer layer, uint32_t gid, int x_px, int y_px) {
    DecoObject o = { .gid = gid, .x = x_px, .y = y_px };
    switch (layer) {
        case DECO_LAYER_COMPUTERS: list_push(&s->out->computers, o); break;
        case DECO_LAYER_TEACHING:  list_push(&s->out->teaching,  o); break;
        case DECO_LAYER_BOXES:     list_push(&s->out->boxes,     o); break;
        case DECO_LAYER_BINS:      list_push(&s->out->bins,      o); break;
    }
}

bool deco_is_floor_available(const DecoState *s, int idx) {
    if (idx < 0 || idx >= s->w * s->h) return false;
    return s->cells[idx] == CELL_ROOM
        && s->walls[idx] == 0
        && !tm_has_idx(&s->occupied, idx)
        && !tm_has_idx(&s->door_blocked, idx);
}

bool deco_is_wallish(const DecoState *s, int x, int y) {
    if (x < 0 || y < 0 || x >= s->w || y >= s->h) return true;
    int i = y * s->w + x;
    return s->walls[i] != 0 || s->cells[i] != CELL_ROOM;
}

bool deco_wall_is_continuous(const DecoState *s, DecoDir dir,
                             int fixed_axis, int range_start, int range_end) {
    for (int i = range_start; i <= range_end; i++) {
        int col = dir == DECO_DIR_HORIZONTAL ? i : fixed_axis;
        int row = dir == DECO_DIR_HORIZONTAL ? fixed_axis : i;
        if (col < 0 || col >= s->w || row < 0 || row >= s->h) return false;
        if (s->walls[row * s->w + col] == 0) return false;
    }
    return true;
}

bool deco_is_acid_room_rect(const DecoState *s, const RoomAreaRect *rect) {
    if (!rect) return false;
    int rid = rect->room_id;
    if (rid < 0 || rid >= s->room_meta_count || !s->room_meta) return false;
    const RoomMeta *meta = &s->room_meta[rid];
    if (meta->area_type != AREA_TYPE_CORRIDOR) return false;
    if (meta->color != ROOM_COLOR_RED) return false;
    if (s->rect_count_by_room_id[rid] != 1) return false;
    int w = rect->w > 0 ? rect->w : 1;
    int h = rect->h > 0 ? rect->h : 1;
    if (w < 4 || w > 5 || h < 3) return false;
    return true;
}
