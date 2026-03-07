#include "engine/services/navigation/navigation.h"

#include "engine/debug/profile_trace/profiler_trace.h"
#include "engine/world/world_query.h"
#include "engine/world/world_areas.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

// ===== Nav Cost Grid =====
static uint8_t* g_cost_grid     = NULL;
static int      g_cost_grid_w   = 0;
static int      g_cost_grid_h   = 0;
static uint32_t g_cost_gen      = UINT32_MAX;

/* Scratch for union-of-rects room footprint (per-room reuse in nav_cost_grid_build). */
static uint8_t* g_union_scratch = NULL;
static size_t   g_union_scratch_cap = 0;

typedef struct {
    float g;
    float f;
    int parent;
    int heap_index;
    unsigned char open;
    unsigned char closed;
} nav_node_t;

typedef struct {
    int* items;
    int count;
    int capacity;
} nav_open_heap_t;

static void nav_cell_center(int sx, int sy, int ss, float* out_x, float* out_y)
{
    if (out_x) *out_x = ((float)sx + 0.5f) * (float)ss;
    if (out_y) *out_y = ((float)sy + 0.5f) * (float)ss;
}

static bool nav_world_to_subtile(float x, float y, int ss, int grid_w, int grid_h, int* out_sx, int* out_sy)
{
    if (ss <= 0 || grid_w <= 0 || grid_h <= 0) return false;
    int sx = (int)floorf(x / (float)ss);
    int sy = (int)floorf(y / (float)ss);
    if (sx < 0 || sy < 0 || sx >= grid_w || sy >= grid_h) return false;
    if (out_sx) *out_sx = sx;
    if (out_sy) *out_sy = sy;
    return true;
}

static bool nav_query_walkable(const nav_query_t* query, float cx, float cy)
{
    if (query && query->walkable_fn) {
        return query->walkable_fn(cx, cy, query->hx, query->hy, query->walkable_user);
    }
    return world_is_walkable_rect_px(cx, cy, query ? query->hx : 0.0f, query ? query->hy : 0.0f);
}

static uint8_t nav_query_extra_cost(const nav_query_t* query, float cx, float cy)
{
    if (query && query->extra_cost_fn) {
        return query->extra_cost_fn(cx, cy, query->hx, query->hy, query->walkable_user);
    }
    return 0;
}

static bool nav_query_has_direct_path(const nav_query_t* query)
{
    int ss = world_subtile_size();
    if (ss <= 0) return false;

    float dx = query->goal_x - query->start_x;
    float dy = query->goal_y - query->start_y;
    float dist2 = dx * dx + dy * dy;
    if (dist2 <= 0.0f) return true;

    float dist = sqrtf(dist2);
    float step = (float)ss * 0.5f;
    if (step <= 0.0f) step = 4.0f;
    int steps = (int)ceilf(dist / step);
    if (steps < 1) steps = 1;
    float inv_steps = 1.0f / (float)steps;

    for (int i = 0; i <= steps; ++i) {
        float t = (float)i * inv_steps;
        float px = query->start_x + dx * t;
        float py = query->start_y + dy * t;
        if (!nav_query_walkable(query, px, py)) return false;
        if (nav_query_extra_cost(query, px, py) > 0) return false;
    }
    return true;
}

static bool nav_cell_walkable(const nav_query_t* query, int sx, int sy, int ss, int grid_w, int grid_h)
{
    if (sx < 0 || sy < 0 || sx >= grid_w || sy >= grid_h) return false;
    float px = 0.0f;
    float py = 0.0f;
    nav_cell_center(sx, sy, ss, &px, &py);
    return nav_query_walkable(query, px, py);
}

static float nav_heuristic(int sx, int sy, int gx, int gy, bool allow_diag)
{
    float dx = (float)abs(gx - sx);
    float dy = (float)abs(gy - sy);
    if (!allow_diag) return dx + dy;
    float mn = dx < dy ? dx : dy;
    float mx = dx > dy ? dx : dy;
    return 1.41421356237f * mn + (mx - mn);
}

static bool nav_union_scratch_ensure(int grid_w, int grid_h)
{
    size_t n = (size_t)grid_w * (size_t)grid_h;
    if (n == 0) return false;
    if (g_union_scratch_cap >= n) return true;
    uint8_t* p = (uint8_t*)realloc(g_union_scratch, n);
    if (!p) return false;
    g_union_scratch = p;
    g_union_scratch_cap = n;
    return true;
}

/* Pixel rect → inclusive subtile bounds, clamped to the grid. */
static void nav_rect_subtiles_clamped(const area_rect_t* rect, int ss, int grid_w, int grid_h,
                                      int* out_l, int* out_t, int* out_r, int* out_b)
{
    int left   = (int)floorf(rect->x / (float)ss);
    int top    = (int)floorf(rect->y / (float)ss);
    int right  = (int)floorf((rect->x + rect->w) / (float)ss) - 1;
    int bottom = (int)floorf((rect->y + rect->h) / (float)ss) - 1;
    if (left < 0) left = 0;
    if (top < 0) top = 0;
    if (right >= grid_w) right = grid_w - 1;
    if (bottom >= grid_h) bottom = grid_h - 1;
    *out_l = left;
    *out_t = top;
    *out_r = right;
    *out_b = bottom;
}

/* Bounding box of all rects in a room (subtiles, clamped). Returns false if no valid rects. */
static bool nav_room_subtile_bbox(const area_room_t* room, int ss, int grid_w, int grid_h,
                                  int* out_min_l, int* out_min_t, int* out_max_r, int* out_max_b)
{
    int min_l = grid_w;
    int min_t = grid_h;
    int max_r = -1;
    int max_b = -1;

    for (int ri = 0; ri < room->rect_count; ++ri) {
        int l, t, r, b;
        nav_rect_subtiles_clamped(&room->rects[ri], ss, grid_w, grid_h, &l, &t, &r, &b);
        if (l > r || t > b) continue;
        if (l < min_l) min_l = l;
        if (t < min_t) min_t = t;
        if (r > max_r) max_r = r;
        if (b > max_b) max_b = b;
    }

    if (max_r < 0) return false;
    *out_min_l = min_l;
    *out_min_t = min_t;
    *out_max_r = max_r;
    *out_max_b = max_b;
    return true;
}

/* Fill scratch with 1 for every subtile inside any rect of the room. */
static void nav_room_union_fill(const area_room_t* room, int ss, int grid_w, int grid_h,
                                uint8_t* scratch)
{
    for (int ri = 0; ri < room->rect_count; ++ri) {
        int l, t, r, b;
        nav_rect_subtiles_clamped(&room->rects[ri], ss, grid_w, grid_h, &l, &t, &r, &b);
        if (l > r || t > b) continue;
        for (int sy = t; sy <= b; ++sy) {
            uint8_t* row = scratch + (size_t)sy * (size_t)grid_w;
            for (int sx = l; sx <= r; ++sx) {
                row[sx] = 1;
            }
        }
    }
}

/* True if orthogonal neighbor is inside the same room union (scratch==1 in bbox). */
static bool nav_room_union_neighbor_inside(const uint8_t* scratch, int grid_w, int grid_h,
                                          int min_l, int min_t, int max_r, int max_b,
                                          int sx, int sy, int dx, int dy)
{
    int nx = sx + dx;
    int ny = sy + dy;
    if (nx < 0 || ny < 0 || nx >= grid_w || ny >= grid_h) return false;
    if (nx < min_l || nx > max_r || ny < min_t || ny > max_b) return false;
    return scratch[(size_t)ny * (size_t)grid_w + (size_t)nx] != 0;
}

static void nav_cost_grid_build(int grid_w, int grid_h, int ss)
{
    // Reallocate if dimensions changed
    if (!g_cost_grid || g_cost_grid_w != grid_w || g_cost_grid_h != grid_h) {
        free(g_cost_grid);
        g_cost_grid = (uint8_t*)malloc((size_t)grid_w * grid_h);
        if (!g_cost_grid) return;
    }
    g_cost_grid_w = grid_w;
    g_cost_grid_h = grid_h;
    memset(g_cost_grid, 1, (size_t)grid_w * grid_h);  // default cost = 1

    const world_areas_t* areas = world_areas_get();
    if (!areas) return;

    if (nav_union_scratch_ensure(grid_w, grid_h)) {
        /* Per room: union of rects → cost 2 only on the perimeter of that union (not internal seams). */
        for (int r = 0; r < areas->room_count; ++r) {
            const area_room_t* room = &areas->rooms[r];
            if (room->rect_count <= 0) continue;

            int min_l, min_t, max_r, max_b;
            if (!nav_room_subtile_bbox(room, ss, grid_w, grid_h, &min_l, &min_t, &max_r, &max_b)) continue;

            for (int sy = min_t; sy <= max_b; ++sy) {
                memset(g_union_scratch + (size_t)sy * (size_t)grid_w + (size_t)min_l, 0,
                       (size_t)(max_r - min_l + 1));
            }

            nav_room_union_fill(room, ss, grid_w, grid_h, g_union_scratch);

            for (int sy = min_t; sy <= max_b; ++sy) {
                for (int sx = min_l; sx <= max_r; ++sx) {
                    size_t idx = (size_t)sy * (size_t)grid_w + (size_t)sx;
                    if (!g_union_scratch[idx]) continue;

                    bool n_l = nav_room_union_neighbor_inside(g_union_scratch, grid_w, grid_h,
                                                              min_l, min_t, max_r, max_b, sx, sy, -1, 0);
                    bool n_r = nav_room_union_neighbor_inside(g_union_scratch, grid_w, grid_h,
                                                              min_l, min_t, max_r, max_b, sx, sy, 1, 0);
                    bool n_u = nav_room_union_neighbor_inside(g_union_scratch, grid_w, grid_h,
                                                              min_l, min_t, max_r, max_b, sx, sy, 0, -1);
                    bool n_d = nav_room_union_neighbor_inside(g_union_scratch, grid_w, grid_h,
                                                              min_l, min_t, max_r, max_b, sx, sy, 0, 1);
                    if (!n_l || !n_r || !n_u || !n_d) {
                        g_cost_grid[idx] = 2;
                    }
                }
            }
        }
    }

    // Mark door edges: leftmost 1 and rightmost 1 subcell have cost 5 (inside door rect)
    for (int d = 0; d < areas->door_count; ++d) {
        const area_door_t* door = &areas->doors[d];

        // Convert door pixel bounds to subcell coordinates
        int door_left   = (int)floorf(door->rect_x / (float)ss);
        int door_top    = (int)floorf(door->rect_y / (float)ss);
        int door_right  = (int)floorf((door->rect_x + door->rect_w) / (float)ss) - 1;
        int door_bottom = (int)floorf((door->rect_y + door->rect_h) / (float)ss) - 1;

        // Mark leftmost 1 subcell as cost 5
        if (door_left >= 0 && door_left < grid_w) {
            for (int sy = door_top; sy <= door_bottom; ++sy) {
                if (sy >= 0 && sy < grid_h) {
                    g_cost_grid[sy * grid_w + door_left] = 10;
                }
            }
        }

        // Mark rightmost 1 subcell as cost 5
        if (door_right >= 0 && door_right < grid_w) {
            for (int sy = door_top; sy <= door_bottom; ++sy) {
                if (sy >= 0 && sy < grid_h) {
                    g_cost_grid[sy * grid_w + door_right] = 10;
                }
            }
        }
    }
}

static void nav_cost_grid_ensure(int grid_w, int grid_h, int ss)
{
    uint32_t cur_gen = world_map_generation();
    if (g_cost_gen == cur_gen && g_cost_grid) return;
    nav_cost_grid_build(grid_w, grid_h, ss);
    g_cost_gen = cur_gen;
}

static void nav_open_heap_swap(nav_open_heap_t* heap, nav_node_t* nodes, int a, int b)
{
    int tmp = heap->items[a];
    heap->items[a] = heap->items[b];
    heap->items[b] = tmp;
    nodes[heap->items[a]].heap_index = a;
    nodes[heap->items[b]].heap_index = b;
}

static bool nav_open_heap_less(const nav_node_t* nodes, int lhs_idx, int rhs_idx)
{
    const nav_node_t* lhs = &nodes[lhs_idx];
    const nav_node_t* rhs = &nodes[rhs_idx];
    if (lhs->f < rhs->f) return true;
    if (lhs->f > rhs->f) return false;
    return lhs->g < rhs->g;
}

static void nav_open_heap_sift_up(nav_open_heap_t* heap, nav_node_t* nodes, int idx)
{
    while (idx > 0) {
        int parent = (idx - 1) / 2;
        if (!nav_open_heap_less(nodes, heap->items[idx], heap->items[parent])) break;
        nav_open_heap_swap(heap, nodes, idx, parent);
        idx = parent;
    }
}

static void nav_open_heap_sift_down(nav_open_heap_t* heap, nav_node_t* nodes, int idx)
{
    while (1) {
        int left = idx * 2 + 1;
        int right = left + 1;
        int smallest = idx;

        if (left < heap->count
            && nav_open_heap_less(nodes, heap->items[left], heap->items[smallest])) {
            smallest = left;
        }
        if (right < heap->count
            && nav_open_heap_less(nodes, heap->items[right], heap->items[smallest])) {
            smallest = right;
        }
        if (smallest == idx) break;

        nav_open_heap_swap(heap, nodes, idx, smallest);
        idx = smallest;
    }
}

static bool nav_open_heap_init(nav_open_heap_t* heap, int capacity)
{
    if (!heap || capacity <= 0) return false;
    heap->items = (int*)malloc((size_t)capacity * sizeof(int));
    if (!heap->items) {
        heap->count = 0;
        heap->capacity = 0;
        return false;
    }
    heap->count = 0;
    heap->capacity = capacity;
    return true;
}

static void nav_open_heap_shutdown(nav_open_heap_t* heap)
{
    if (!heap) return;
    free(heap->items);
    heap->items = NULL;
    heap->count = 0;
    heap->capacity = 0;
}

static bool nav_open_heap_push(nav_open_heap_t* heap, nav_node_t* nodes, int node_idx)
{
    if (!heap || !nodes || node_idx < 0) return false;
    if (heap->count >= heap->capacity) return false;

    int idx = heap->count++;
    heap->items[idx] = node_idx;
    nodes[node_idx].heap_index = idx;
    nav_open_heap_sift_up(heap, nodes, idx);
    return true;
}

static void nav_open_heap_update(nav_open_heap_t* heap, nav_node_t* nodes, int node_idx)
{
    if (!heap || !nodes || node_idx < 0) return;
    int idx = nodes[node_idx].heap_index;
    if (idx < 0 || idx >= heap->count) return;
    nav_open_heap_sift_up(heap, nodes, idx);
}

static int nav_open_heap_pop(nav_open_heap_t* heap, nav_node_t* nodes)
{
    if (!heap || !nodes || heap->count <= 0) return -1;

    int result = heap->items[0];
    nodes[result].heap_index = -1;
    heap->count--;
    if (heap->count > 0) {
        heap->items[0] = heap->items[heap->count];
        nodes[heap->items[0]].heap_index = 0;
        nav_open_heap_sift_down(heap, nodes, 0);
    }
    return result;
}

static nav_result_t nav_reconstruct_path(const nav_query_t* query,
                                         const nav_node_t* nodes,
                                         int goal_idx,
                                         int ss,
                                         int grid_w,
                                         nav_path_t* out_path)
{
    // Collect nodes from goal->...->(child of start), excluding the start node.
    // We'll reverse afterward so followers consume waypoints start->goal.
    int out_idx = 0;
    int cursor = goal_idx;
    while (cursor >= 0 && nodes[cursor].parent >= 0) {
        if (out_idx >= NAV_PATH_MAX_POINTS) {
            return NAV_RESULT_BUDGET_EXCEEDED;
        }

        int sx = cursor % grid_w;
        int sy = cursor / grid_w;
        float px = 0.0f, py = 0.0f;
        nav_cell_center(sx, sy, ss, &px, &py);
        out_path->points[out_idx++] = (nav_point_t){ .x = px, .y = py };

        cursor = nodes[cursor].parent;
    }

    if (out_idx <= 0) {
        return NAV_RESULT_ALREADY_THERE;
    }

    // Reverse in place to get start->goal ordering.
    for (int i = 0, j = out_idx - 1; i < j; ++i, --j) {
        nav_point_t tmp = out_path->points[i];
        out_path->points[i] = out_path->points[j];
        out_path->points[j] = tmp;
    }

    // Force the final waypoint to the exact requested goal position.
    out_path->points[out_idx - 1] = (nav_point_t){ .x = query->goal_x, .y = query->goal_y };
    out_path->point_count = out_idx;
    return NAV_RESULT_OK;
}

void nav_path_reset(nav_path_t* path)
{
    if (!path) return;
    memset(path, 0, sizeof(*path));
    path->result = NAV_RESULT_INVALID_QUERY;
}

nav_result_t nav_find_path(const nav_query_t* query, nav_path_t* out_path)
{
    ProfilerSubscopeHandle scope = PROFILE_SUB_BEGIN("nav_find_path_total");
    if (!query || !out_path) return NAV_RESULT_INVALID_QUERY;
    nav_path_reset(out_path);

    int tiles_w = 0;
    int tiles_h = 0;
    int ss = world_subtile_size();
    int tile_px = world_tile_size();
    if (ss <= 0 || tile_px <= 0 || tile_px % ss != 0) {
        PROFILE_SUB_END(scope);
        return NAV_RESULT_INVALID_QUERY;
    }
    if (!world_size_tiles(&tiles_w, &tiles_h)) {
        PROFILE_SUB_END(scope);
        return NAV_RESULT_INVALID_QUERY;
    }

    int subtiles_per_tile = tile_px / ss;
    int grid_w = tiles_w * subtiles_per_tile;
    int grid_h = tiles_h * subtiles_per_tile;
    if (grid_w <= 0 || grid_h <= 0) {
        PROFILE_SUB_END(scope);
        return NAV_RESULT_INVALID_QUERY;
    }

    // Ensure cost grid is built/rebuilt if world changed
    nav_cost_grid_ensure(grid_w, grid_h, ss);

    if (!nav_query_walkable(query, query->start_x, query->start_y)) {
        PROFILE_SUB_END(scope);
        return NAV_RESULT_INVALID_QUERY;
    }
    if (!nav_query_walkable(query, query->goal_x, query->goal_y)) {
        PROFILE_SUB_END(scope);
        return NAV_RESULT_UNREACHABLE;
    }

    int start_sx = 0, start_sy = 0;
    int goal_sx = 0, goal_sy = 0;
    if (!nav_world_to_subtile(query->start_x, query->start_y, ss, grid_w, grid_h, &start_sx, &start_sy)) {
        PROFILE_SUB_END(scope);
        return NAV_RESULT_INVALID_QUERY;
    }
    if (!nav_world_to_subtile(query->goal_x, query->goal_y, ss, grid_w, grid_h, &goal_sx, &goal_sy)) {
        PROFILE_SUB_END(scope);
        return NAV_RESULT_UNREACHABLE;
    }

    if (fabsf(query->goal_x - query->start_x) <= 0.5f && fabsf(query->goal_y - query->start_y) <= 0.5f) {
        out_path->result = NAV_RESULT_ALREADY_THERE;
        PROFILE_SUB_END(scope);
        return out_path->result;
    }

    ProfilerSubscopeHandle direct_path_scope = PROFILE_SUB_BEGIN("direct_path_check");
    bool has_direct_path = nav_query_has_direct_path(query);
    PROFILE_SUB_END(direct_path_scope);
    if (has_direct_path) {
        out_path->point_count = 1;
        out_path->points[0] = (nav_point_t){ .x = query->goal_x, .y = query->goal_y };
        out_path->result = NAV_RESULT_OK;
        PROFILE_SUB_END(scope);
        return out_path->result;
    }

    const bool allow_diag = (query->flags & NAV_FLAG_ALLOW_DIAGONAL) != 0;
    const int node_count = grid_w * grid_h;
    const int start_idx = start_sy * grid_w + start_sx;
    const int goal_idx = goal_sy * grid_w + goal_sx;
    const int budget = query->max_nodes > 0 ? query->max_nodes : node_count;

    ProfilerSubscopeHandle alloc_scope = PROFILE_SUB_BEGIN("node_alloc_init");
    nav_node_t* nodes = (nav_node_t*)malloc((size_t)node_count * sizeof(nav_node_t));
    if (!nodes) {
        PROFILE_SUB_END(alloc_scope);
        PROFILE_SUB_END(scope);
        return NAV_RESULT_BUDGET_EXCEEDED;
    }
    nav_open_heap_t open_heap = {0};
    if (!nav_open_heap_init(&open_heap, node_count)) {
        free(nodes);
        PROFILE_SUB_END(alloc_scope);
        PROFILE_SUB_END(scope);
        return NAV_RESULT_BUDGET_EXCEEDED;
    }

    for (int i = 0; i < node_count; ++i) {
        nodes[i] = (nav_node_t){
            .g = FLT_MAX,
            .f = FLT_MAX,
            .parent = -1,
            .heap_index = -1,
            .open = 0,
            .closed = 0
        };
    }
    PROFILE_SUB_END(alloc_scope);

    nodes[start_idx].g = 0.0f;
    nodes[start_idx].f = nav_heuristic(start_sx, start_sy, goal_sx, goal_sy, allow_diag);
    nodes[start_idx].open = 1;
    if (!nav_open_heap_push(&open_heap, nodes, start_idx)) {
        nav_open_heap_shutdown(&open_heap);
        free(nodes);
        PROFILE_SUB_END(scope);
        return NAV_RESULT_BUDGET_EXCEEDED;
    }

    static const int dirs8[8][2] = {
        { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 },
        { 1, 1 }, { 1, -1 }, { -1, 1 }, { -1, -1 }
    };
    static const int dirs4[4][2] = {
        { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }
    };

    int explored = 0;
    nav_result_t result = NAV_RESULT_UNREACHABLE;

    ProfilerSubscopeHandle search_scope = PROFILE_SUB_BEGIN("astar_search");
    while (1) {
        int current = nav_open_heap_pop(&open_heap, nodes);
        if (current < 0) break;
        if (explored >= budget) {
            result = NAV_RESULT_BUDGET_EXCEEDED;
            break;
        }

        nodes[current].open = 0;
        nodes[current].closed = 1;
        explored++;

        if (current == goal_idx) {
            result = nav_reconstruct_path(query, nodes, goal_idx, ss, grid_w, out_path);
            if (result == NAV_RESULT_ALREADY_THERE) {
                out_path->point_count = 0;
            }
            break;
        }

        int cx = current % grid_w;
        int cy = current / grid_w;
        const int (*dirs)[2] = allow_diag ? dirs8 : dirs4;
        const int dir_count = allow_diag ? 8 : 4;

        for (int di = 0; di < dir_count; ++di) {
            int dx = dirs[di][0];
            int dy = dirs[di][1];
            int nx = cx + dx;
            int ny = cy + dy;
            if (!nav_cell_walkable(query, nx, ny, ss, grid_w, grid_h)) continue;

            if (dx != 0 && dy != 0) {
                if (!nav_cell_walkable(query, cx + dx, cy, ss, grid_w, grid_h)) continue;
                if (!nav_cell_walkable(query, cx, cy + dy, ss, grid_w, grid_h)) continue;
            }

            int next_idx = ny * grid_w + nx;
            if (nodes[next_idx].closed) continue;

            float base_cost = (dx != 0 && dy != 0) ? 1.41421356237f : 1.0f;
            uint8_t cell_cost = (g_cost_grid) ? g_cost_grid[next_idx] : 1;
            float px = 0.0f, py = 0.0f;
            nav_cell_center(nx, ny, ss, &px, &py);
            uint8_t dynamic_extra = nav_query_extra_cost(query, px, py);
            float step_cost = base_cost * (float)(cell_cost + dynamic_extra);
            float tentative_g = nodes[current].g + step_cost;
            if (!nodes[next_idx].open || tentative_g < nodes[next_idx].g) {
                nodes[next_idx].parent = current;
                nodes[next_idx].g = tentative_g;
                nodes[next_idx].f = tentative_g + nav_heuristic(nx, ny, goal_sx, goal_sy, allow_diag);
                if (!nodes[next_idx].open) {
                    nodes[next_idx].open = 1;
                    if (!nav_open_heap_push(&open_heap, nodes, next_idx)) {
                        result = NAV_RESULT_BUDGET_EXCEEDED;
                        goto nav_search_done;
                    }
                } else {
                    nav_open_heap_update(&open_heap, nodes, next_idx);
                }
            }
        }
    }
nav_search_done:

    out_path->explored_nodes = explored;
    out_path->result = result;
    PROFILE_SUB_END(search_scope);
    nav_open_heap_shutdown(&open_heap);
    free(nodes);
    PROFILE_SUB_END(scope);
    return out_path->result;
}

void nav_cost_grid_shutdown(void)
{
    free(g_cost_grid);
    g_cost_grid   = NULL;
    g_cost_grid_w = 0;
    g_cost_grid_h = 0;
    g_cost_gen    = UINT32_MAX;

    free(g_union_scratch);
    g_union_scratch     = NULL;
    g_union_scratch_cap = 0;
}

uint8_t nav_get_cost_at_world_point(float wx, float wy)
{
    int ss = world_subtile_size();
    int tile_px = world_tile_size();
    int tiles_w = 0, tiles_h = 0;
    if (ss <= 0 || tile_px <= 0 || !world_size_tiles(&tiles_w, &tiles_h)) {
        return 0;
    }

    int subtiles_per_tile = tile_px / ss;
    int grid_w = tiles_w * subtiles_per_tile;
    int grid_h = tiles_h * subtiles_per_tile;

    // Ensure grid is built
    nav_cost_grid_ensure(grid_w, grid_h, ss);

    // Convert world point to subcell
    int sx = (int)floorf(wx / (float)ss);
    int sy = (int)floorf(wy / (float)ss);

    if (sx < 0 || sy < 0 || sx >= grid_w || sy >= grid_h) {
        return 0;
    }

    return g_cost_grid ? g_cost_grid[sy * grid_w + sx] : 1;
}
