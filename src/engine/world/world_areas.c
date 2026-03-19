#include "engine/world/world_areas.h"
#include "engine/core/logger/logger.h"

#include <stdlib.h>
#include <string.h>
#include <math.h>

static world_areas_t g_areas  = {0};
static bool          g_ready  = false;

// ---- property helpers -------------------------------------------------------

static const char *prop_str(const tiled_object_t *obj, const char *key)
{
    for (size_t i = 0; i < obj->property_count; ++i) {
        if (obj->properties[i].name && strcmp(obj->properties[i].name, key) == 0)
            return obj->properties[i].value;
    }
    return NULL;
}

static int prop_int(const tiled_object_t *obj, const char *key, int def)
{
    const char *v = prop_str(obj, key);
    return v ? atoi(v) : def;
}

static float prop_float(const tiled_object_t *obj, const char *key, float def)
{
    const char *v = prop_str(obj, key);
    return v ? (float)atof(v) : def;
}

static area_room_type_t parse_room_type(const char* s)
{
    if (!s) return AREA_ROOM_TYPE_UNKNOWN;
    if (strcmp(s, "start") == 0) return AREA_ROOM_TYPE_START;
    if (strcmp(s, "junction") == 0) return AREA_ROOM_TYPE_JUNCTION;
    if (strcmp(s, "corridor") == 0) return AREA_ROOM_TYPE_CORRIDOR;
    if (strcmp(s, "deadend") == 0) return AREA_ROOM_TYPE_DEADEND;
    return AREA_ROOM_TYPE_UNKNOWN;
}

static area_room_color_t parse_room_color(const char* s)
{
    if (!s) return AREA_ROOM_COLOR_UNKNOWN;
    if (strcmp(s, "Blue") == 0) return AREA_ROOM_COLOR_BLUE;
    if (strcmp(s, "Orange") == 0) return AREA_ROOM_COLOR_ORANGE;
    if (strcmp(s, "Red") == 0) return AREA_ROOM_COLOR_RED;
    return AREA_ROOM_COLOR_UNKNOWN;
}

// ---- room helpers -----------------------------------------------------------

static area_room_t *find_or_create_room(world_areas_t *a, room_id_t id)
{
    for (int i = 0; i < a->room_count; ++i) {
        if (a->rooms[i].id == id) return &a->rooms[i];
    }
    if (a->room_count >= WORLD_AREAS_MAX_ROOMS) {
        LOGC(LOGCAT_WORLD, LOG_LVL_WARN, "world_areas: room limit (%d) reached", WORLD_AREAS_MAX_ROOMS);
        return NULL;
    }
    area_room_t *r = &a->rooms[a->room_count++];
    r->id = id;
    r->rect_count = 0;
    r->neighbor_count = 0;
    r->bounds_x = r->bounds_y = r->bounds_w = r->bounds_h = 0.0f;
    r->meta = (area_room_meta_t){
        .type = AREA_ROOM_TYPE_UNKNOWN,
        .color = AREA_ROOM_COLOR_UNKNOWN,
        .distance_from_start = -1,
        .door_count = -1,
        .importance = 0.0f,
        .has_authored_meta = false,
    };
    return r;
}

static void room_add_rect(area_room_t *r, float x, float y, float w, float h)
{
    if (r->rect_count >= WORLD_AREAS_MAX_RECTS) return;
    r->rects[r->rect_count++] = (area_rect_t){ x, y, w, h };

    if (r->rect_count == 1) {
        r->bounds_x = x;
        r->bounds_y = y;
        r->bounds_w = w;
        r->bounds_h = h;
    } else {
        float x1 = r->bounds_x < x ? r->bounds_x : x;
        float y1 = r->bounds_y < y ? r->bounds_y : y;
        float x2_a = r->bounds_x + r->bounds_w;
        float x2_b = x + w;
        float y2_a = r->bounds_y + r->bounds_h;
        float y2_b = y + h;
        r->bounds_x = x1;
        r->bounds_y = y1;
        r->bounds_w = (x2_a > x2_b ? x2_a : x2_b) - x1;
        r->bounds_h = (y2_a > y2_b ? y2_a : y2_b) - y1;
    }
}

static void add_neighbor(area_room_t *r, room_id_t neighbor_id)
{
    for (int i = 0; i < r->neighbor_count; ++i) {
        if (r->neighbors[i] == neighbor_id) return;
    }
    if (r->neighbor_count < WORLD_AREAS_MAX_NEIGHBORS)
        r->neighbors[r->neighbor_count++] = neighbor_id;
}

// ---- room grid --------------------------------------------------------------

static void build_room_grid(world_areas_t *a, const world_map_t *map)
{
    int w = map->width;
    int h = map->height;
    int tw = map->tilewidth;
    int th = map->tileheight;

    a->room_grid = (int *)malloc((size_t)(w * h) * sizeof(int));
    if (!a->room_grid) {
        LOGC(LOGCAT_WORLD, LOG_LVL_WARN, "world_areas: out of memory for room grid");
        return;
    }
    for (int i = 0; i < w * h; ++i) a->room_grid[i] = -1;
    a->grid_w = w;
    a->grid_h = h;
    a->tile_w = tw;
    a->tile_h = th;

    for (int ri = 0; ri < a->room_count; ++ri) {
        const area_room_t *room = &a->rooms[ri];
        for (int rci = 0; rci < room->rect_count; ++rci) {
            const area_rect_t *rect = &room->rects[rci];
            int tx0 = (int)floorf(rect->x / (float)tw);
            int ty0 = (int)floorf(rect->y / (float)th);
            int tx1 = (int)ceilf((rect->x + rect->w) / (float)tw);
            int ty1 = (int)ceilf((rect->y + rect->h) / (float)th);
            if (tx0 < 0) tx0 = 0;
            if (ty0 < 0) ty0 = 0;
            if (tx1 > w) tx1 = w;
            if (ty1 > h) ty1 = h;
            for (int ty = ty0; ty < ty1; ++ty) {
                for (int tx = tx0; tx < tx1; ++tx) {
                    a->room_grid[ty * w + tx] = room->id;
                }
            }
        }
    }
}

// ---- public api -------------------------------------------------------------

bool world_areas_load(const world_map_t *map)
{
    world_areas_shutdown();

    if (!map) return false;

    world_areas_t a = {0};

    for (size_t i = 0; i < map->object_count; ++i) {
        const tiled_object_t *obj = &map->objects[i];
        if (!obj->layer_name || strcmp(obj->layer_name, "Areas") != 0) continue;

        const char *area_type = prop_str(obj, "AreaType");
        if (!area_type) continue;

        if (strcmp(area_type, "room") == 0) {
            int id = prop_int(obj, "area_id", -1);
            if (id < 0) continue;
            area_room_t *r = find_or_create_room(&a, id);
            if (r) {
                room_add_rect(r, obj->x, obj->y, obj->w, obj->h);
                if (!r->meta.has_authored_meta) {
                    r->meta.type = parse_room_type(prop_str(obj, "room_type"));
                    r->meta.color = parse_room_color(prop_str(obj, "room_color"));
                    r->meta.distance_from_start = prop_int(obj, "distance_from_start", -1);
                    r->meta.door_count = prop_int(obj, "door_count", -1);
                    r->meta.importance = prop_float(obj, "importance", 0.0f);
                    r->meta.has_authored_meta = true;
                }
            }

        } else if (strcmp(area_type, "door") == 0) {
            int room_a = prop_int(obj, "room_a", -1);
            int room_b = prop_int(obj, "room_b", -1);
            if (room_a < 0 || room_b < 0) continue;
            if (a.door_count < WORLD_AREAS_MAX_DOORS) {
                a.doors[a.door_count++] = (area_door_t){
                    .room_a = room_a,
                    .room_b = room_b,
                    .rect_x = obj->x, .rect_y = obj->y,
                    .rect_w = obj->w, .rect_h = obj->h,
                };
            }
        }
    }

    // Build adjacency from doors.
    for (int i = 0; i < a.door_count; ++i) {
        int ra = a.doors[i].room_a;
        int rb = a.doors[i].room_b;
        area_room_t *room_a_ptr = find_or_create_room(&a, ra);
        area_room_t *room_b_ptr = find_or_create_room(&a, rb);
        if (room_a_ptr) add_neighbor(room_a_ptr, rb);
        if (room_b_ptr) add_neighbor(room_b_ptr, ra);
    }

    build_room_grid(&a, map);

    g_areas = a;
    g_ready = true;

    LOGC(LOGCAT_WORLD, LOG_LVL_INFO, "world_areas: loaded %d rooms, %d doors",
         g_areas.room_count, g_areas.door_count);
    return true;
}

void world_areas_shutdown(void)
{
    if (g_areas.room_grid) {
        free(g_areas.room_grid);
        g_areas.room_grid = NULL;
    }
    g_areas = (world_areas_t){0};
    g_ready = false;
}

bool world_areas_ready(void)
{
    return g_ready;
}

const world_areas_t *world_areas_get(void)
{
    return g_ready ? &g_areas : NULL;
}

const area_room_t* world_areas_room_by_id(room_id_t room_id)
{
    if (!g_ready) return NULL;
    for (int i = 0; i < g_areas.room_count; ++i) {
        if (g_areas.rooms[i].id == room_id) return &g_areas.rooms[i];
    }
    return NULL;
}

bool world_areas_room_meta(room_id_t room_id, area_room_meta_t* out_meta)
{
    if (!out_meta) return false;
    const area_room_t* r = world_areas_room_by_id(room_id);
    if (!r) return false;
    *out_meta = r->meta;
    return true;
}

const area_door_t* world_areas_door_at_point(float wx, float wy);

world_areas_point_kind_t world_areas_room_at_point(float wx, float wy, room_id_t* out_room)
{
    if (out_room) *out_room = ROOM_ID_INVALID;
    if (!g_ready) return WORLD_AREAS_POINT_NOT_READY;

    /* Authored room rectangles first (same order as historical room_at_point). */
    for (int ri = 0; ri < g_areas.room_count; ++ri) {
        const area_room_t* room = &g_areas.rooms[ri];
        for (int rci = 0; rci < room->rect_count; ++rci) {
            const area_rect_t* rect = &room->rects[rci];
            if (wx >= rect->x && wx < rect->x + rect->w &&
                wy >= rect->y && wy < rect->y + rect->h) {
                if (out_room) *out_room = room->id;
                return WORLD_AREAS_POINT_IN_ROOM;
            }
        }
    }

    if (world_areas_door_at_point(wx, wy))
        return WORLD_AREAS_POINT_IN_DOOR;

    if (g_areas.tile_w <= 0 || g_areas.tile_h <= 0)
        return WORLD_AREAS_POINT_OUTSIDE;

    int tx = (int)floorf(wx / (float)g_areas.tile_w);
    int ty = (int)floorf(wy / (float)g_areas.tile_h);
    room_id_t grid_rid = world_areas_room_at_tile(tx, ty);
    if (grid_rid >= 0) {
        if (out_room) *out_room = grid_rid;
        return WORLD_AREAS_POINT_IN_ROOM;
    }
    return WORLD_AREAS_POINT_OUTSIDE;
}

int world_areas_room_id_for_nav_walk(float wx, float wy)
{
    room_id_t r = ROOM_ID_INVALID;
    world_areas_point_kind_t k = world_areas_room_at_point(wx, wy, &r);
    if (k == WORLD_AREAS_POINT_IN_ROOM)
        return (int)r;
    return -1;
}

void world_areas_debug_log_point(const char* tag, float wx, float wy)
{
    room_id_t rid = ROOM_ID_INVALID;
    world_areas_point_kind_t k = world_areas_room_at_point(wx, wy, &rid);
    int nwid = world_areas_room_id_for_nav_walk(wx, wy);
    LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
         "[nav_areas] %s (%.1f, %.1f) -> %s rect_room=%d nav_walk_id=%d",
         tag ? tag : "point", wx, wy, world_areas_point_kind_str(k),
         (int)rid, nwid);
}

static bool room_is_door_neighbor(room_id_t room, room_id_t other)
{
    if (!g_ready || room < 0 || other < 0) return false;
    for (int i = 0; i < g_areas.room_count; ++i) {
        if (g_areas.rooms[i].id != room) continue;
        const area_room_t* rp = &g_areas.rooms[i];
        for (int e = 0; e < rp->neighbor_count; ++e) {
            if (rp->neighbors[e] == other) return true;
        }
        return false;
    }
    return false;
}

bool world_areas_nav_scoped_room_allows(int nav_room_id, int exit_room_id, int cell_room)
{
    if (nav_room_id < 0) return true;
    if (cell_room == nav_room_id) return true;
    if (exit_room_id >= 0 && cell_room == exit_room_id) return true;
    if (cell_room < 0) return true;
    return room_is_door_neighbor((room_id_t)nav_room_id, (room_id_t)cell_room);
}

bool world_areas_room_center(room_id_t room_id, float* out_x, float* out_y)
{
    if (!g_ready || !out_x || !out_y) return false;
    for (int i = 0; i < g_areas.room_count; ++i) {
        if (g_areas.rooms[i].id != room_id) continue;
        const area_room_t* r = &g_areas.rooms[i];
        *out_x = r->bounds_x + r->bounds_w * 0.5f;
        *out_y = r->bounds_y + r->bounds_h * 0.5f;
        return true;
    }
    return false;
}

static uint32_t world_areas_rand_next(uint32_t* rng_state)
{
    if (!rng_state) return 0u;
    *rng_state = *rng_state * 1664525u + 1013904223u;
    return *rng_state;
}

static float world_areas_rand_unit(uint32_t* rng_state)
{
    return (float)(world_areas_rand_next(rng_state) & 0x00ffffffu) / 16777215.0f;
}

static bool world_areas_room_point_valid(room_id_t room_id, float x, float y)
{
    if (world_areas_door_at_point(x, y) != NULL) return false;

    room_id_t rid = ROOM_ID_INVALID;
    world_areas_point_kind_t kind = world_areas_room_at_point(x, y, &rid);
    return kind == WORLD_AREAS_POINT_IN_ROOM && rid == room_id;
}

bool world_areas_room_random_point(room_id_t room_id, uint32_t* rng_state, float inset, float* out_x, float* out_y)
{
    if (!g_ready || !rng_state || !out_x || !out_y) return false;
    if (inset < 0.0f) inset = 0.0f;

    const area_room_t* room = world_areas_room_by_id(room_id);
    if (!room || room->rect_count <= 0) return false;

    for (int attempt = 0; attempt < 64; ++attempt) {
        const int rect_idx = (int)(world_areas_rand_next(rng_state) % (uint32_t)room->rect_count);
        const area_rect_t* rect = &room->rects[rect_idx];

        float min_x = rect->x + inset;
        float min_y = rect->y + inset;
        float max_x = rect->x + rect->w - inset;
        float max_y = rect->y + rect->h - inset;
        if (max_x <= min_x) {
            min_x = rect->x;
            max_x = rect->x + rect->w;
        }
        if (max_y <= min_y) {
            min_y = rect->y;
            max_y = rect->y + rect->h;
        }
        if (max_x <= min_x || max_y <= min_y) continue;

        const float x = min_x + (max_x - min_x) * world_areas_rand_unit(rng_state);
        const float y = min_y + (max_y - min_y) * world_areas_rand_unit(rng_state);
        if (!world_areas_room_point_valid(room_id, x, y)) continue;

        *out_x = x;
        *out_y = y;
        return true;
    }

    float cx = 0.0f;
    float cy = 0.0f;
    if (!world_areas_room_center(room_id, &cx, &cy)) return false;
    if (!world_areas_room_point_valid(room_id, cx, cy)) return false;

    *out_x = cx;
    *out_y = cy;
    return true;
}

room_id_t world_areas_room_at_tile(int tx, int ty)
{
    if (!g_ready || !g_areas.room_grid) return -1;
    if (tx < 0 || ty < 0 || tx >= g_areas.grid_w || ty >= g_areas.grid_h) return -1;
    return g_areas.room_grid[ty * g_areas.grid_w + tx];
}

const area_door_t *world_areas_door_at_point(float wx, float wy)
{
    if (!g_ready) return NULL;
    for (int i = 0; i < g_areas.door_count; ++i) {
        const area_door_t *d = &g_areas.doors[i];
        if (wx >= d->rect_x && wx < d->rect_x + d->rect_w &&
            wy >= d->rect_y && wy < d->rect_y + d->rect_h)
            return d;
    }
    return NULL;
}

const char* world_areas_point_kind_str(world_areas_point_kind_t k)
{
    switch (k) {
        case WORLD_AREAS_POINT_NOT_READY:     return "NOT_READY";
        case WORLD_AREAS_POINT_IN_ROOM:       return "IN_ROOM";
        case WORLD_AREAS_POINT_IN_DOOR:       return "IN_DOOR";
        case WORLD_AREAS_POINT_OUTSIDE:       return "OUTSIDE";
        default:                              return "?";
    }
}

const char* world_areas_room_type_str(area_room_type_t t)
{
    switch (t) {
        case AREA_ROOM_TYPE_START: return "start";
        case AREA_ROOM_TYPE_JUNCTION: return "junction";
        case AREA_ROOM_TYPE_CORRIDOR: return "corridor";
        case AREA_ROOM_TYPE_DEADEND: return "deadend";
        default: return "unknown";
    }
}

const char* world_areas_room_color_str(area_room_color_t c)
{
    switch (c) {
        case AREA_ROOM_COLOR_BLUE: return "Blue";
        case AREA_ROOM_COLOR_ORANGE: return "Orange";
        case AREA_ROOM_COLOR_RED: return "Red";
        default: return "Unknown";
    }
}

int world_areas_distance(room_id_t room_a, room_id_t room_b)
{
    if (!g_ready) return -1;
    if (room_a == room_b) return 0;

    // BFS over neighbor graph.
    int queue[WORLD_AREAS_MAX_ROOMS];
    int dist[WORLD_AREAS_MAX_ROOMS];
    memset(dist, -1, sizeof(dist));

    // Map room id → index in g_areas.rooms[].
    // Room IDs are not necessarily contiguous; find start index.
    int start_idx = -1;
    for (int i = 0; i < g_areas.room_count; ++i) {
        if (g_areas.rooms[i].id == room_a) { start_idx = i; break; }
    }
    if (start_idx < 0) return -1;

    int head = 0, tail = 0;
    queue[tail++] = start_idx;
    dist[start_idx] = 0;

    while (head < tail) {
        int cur_idx = queue[head++];
        const area_room_t *cur = &g_areas.rooms[cur_idx];
        for (int n = 0; n < cur->neighbor_count; ++n) {
            int nid = cur->neighbors[n];
            // Find neighbor index.
            int nidx = -1;
            for (int i = 0; i < g_areas.room_count; ++i) {
                if (g_areas.rooms[i].id == nid) { nidx = i; break; }
            }
            if (nidx < 0 || dist[nidx] >= 0) continue;
            dist[nidx] = dist[cur_idx] + 1;
            if (g_areas.rooms[nidx].id == room_b) return dist[nidx];
            queue[tail++] = nidx;
        }
    }
    return -1;
}

bool world_areas_reachable(room_id_t room_a, room_id_t room_b, int max_hops)
{
    int d = world_areas_distance(room_a, room_b);
    return d >= 0 && d <= max_hops;
}

location_area_t world_areas_location_at_point(float wx, float wy)
{
    /* Check door first (finer resolution than room rects) */
    const area_door_t *door = world_areas_door_at_point(wx, wy);
    if (door) {
        return (location_area_t){
            .door = { .type = LOCATION_AREA_TYPE_DOOR, .room_a = door->room_a, .room_b = door->room_b }
        };
    }

    /* Fall back to room lookup */
    room_id_t room_id = ROOM_ID_INVALID;
    world_areas_room_at_point(wx, wy, &room_id);
    return (location_area_t){
        .room = { .type = LOCATION_AREA_TYPE_ROOM, .room_id = room_id }
    };
}
