#include "engine/services/navigation/navigation.h"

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

typedef struct {
    float g;
    float f;
    int parent;
    unsigned char open;
    unsigned char closed;
} nav_node_t;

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

    // For each room, mark the border of each rectangle as high cost
    for (int r = 0; r < areas->room_count; ++r) {
        const area_room_t* room = &areas->rooms[r];
        for (int ri = 0; ri < room->rect_count; ++ri) {
            const area_rect_t* rect = &room->rects[ri];

            // Convert pixel bounds to subcell coordinates
            int left   = (int)floorf(rect->x / (float)ss);
            int top    = (int)floorf(rect->y / (float)ss);
            int right  = (int)floorf((rect->x + rect->w) / (float)ss) - 1;
            int bottom = (int)floorf((rect->y + rect->h) / (float)ss) - 1;

            // Mark 1-subcell border inside this rect as cost=2
            // Top and bottom rows
            for (int sx = left; sx <= right; ++sx) {
                if (top >= 0 && top < grid_h && sx >= 0 && sx < grid_w) {
                    g_cost_grid[top * grid_w + sx] = 2;
                }
                if (bottom >= 0 && bottom < grid_h && sx >= 0 && sx < grid_w) {
                    g_cost_grid[bottom * grid_w + sx] = 2;
                }
            }
            // Left and right columns (excluding corners already marked)
            for (int sy = top + 1; sy < bottom; ++sy) {
                if (sy >= 0 && sy < grid_h) {
                    if (left >= 0 && left < grid_w) {
                        g_cost_grid[sy * grid_w + left] = 2;
                    }
                    if (right >= 0 && right < grid_w) {
                        g_cost_grid[sy * grid_w + right] = 2;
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

static int nav_find_open_min(const nav_node_t* nodes, int count)
{
    float best_f = FLT_MAX;
    int best_idx = -1;
    for (int i = 0; i < count; ++i) {
        if (!nodes[i].open || nodes[i].closed) continue;
        if (nodes[i].f < best_f) {
            best_f = nodes[i].f;
            best_idx = i;
        }
    }
    return best_idx;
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
    if (!query || !out_path) return NAV_RESULT_INVALID_QUERY;
    nav_path_reset(out_path);

    int tiles_w = 0;
    int tiles_h = 0;
    int ss = world_subtile_size();
    int tile_px = world_tile_size();
    if (ss <= 0 || tile_px <= 0 || tile_px % ss != 0) return NAV_RESULT_INVALID_QUERY;
    if (!world_size_tiles(&tiles_w, &tiles_h)) return NAV_RESULT_INVALID_QUERY;

    int subtiles_per_tile = tile_px / ss;
    int grid_w = tiles_w * subtiles_per_tile;
    int grid_h = tiles_h * subtiles_per_tile;
    if (grid_w <= 0 || grid_h <= 0) return NAV_RESULT_INVALID_QUERY;

    // Ensure cost grid is built/rebuilt if world changed
    nav_cost_grid_ensure(grid_w, grid_h, ss);

    if (!nav_query_walkable(query, query->start_x, query->start_y)) {
        return NAV_RESULT_INVALID_QUERY;
    }
    if (!nav_query_walkable(query, query->goal_x, query->goal_y)) {
        return NAV_RESULT_UNREACHABLE;
    }

    int start_sx = 0, start_sy = 0;
    int goal_sx = 0, goal_sy = 0;
    if (!nav_world_to_subtile(query->start_x, query->start_y, ss, grid_w, grid_h, &start_sx, &start_sy)) {
        return NAV_RESULT_INVALID_QUERY;
    }
    if (!nav_world_to_subtile(query->goal_x, query->goal_y, ss, grid_w, grid_h, &goal_sx, &goal_sy)) {
        return NAV_RESULT_UNREACHABLE;
    }

    if (fabsf(query->goal_x - query->start_x) <= 0.5f && fabsf(query->goal_y - query->start_y) <= 0.5f) {
        out_path->result = NAV_RESULT_ALREADY_THERE;
        return out_path->result;
    }

    if (world_has_line_of_sight(query->start_x, query->start_y, query->goal_x, query->goal_y, -1.0f, query->hx, query->hy)) {
        out_path->point_count = 1;
        out_path->points[0] = (nav_point_t){ .x = query->goal_x, .y = query->goal_y };
        out_path->result = NAV_RESULT_OK;
        return out_path->result;
    }

    const bool allow_diag = (query->flags & NAV_FLAG_ALLOW_DIAGONAL) != 0;
    const int node_count = grid_w * grid_h;
    const int start_idx = start_sy * grid_w + start_sx;
    const int goal_idx = goal_sy * grid_w + goal_sx;
    const int budget = query->max_nodes > 0 ? query->max_nodes : node_count;

    nav_node_t* nodes = (nav_node_t*)malloc((size_t)node_count * sizeof(nav_node_t));
    if (!nodes) return NAV_RESULT_BUDGET_EXCEEDED;

    for (int i = 0; i < node_count; ++i) {
        nodes[i] = (nav_node_t){ .g = FLT_MAX, .f = FLT_MAX, .parent = -1, .open = 0, .closed = 0 };
    }

    nodes[start_idx].g = 0.0f;
    nodes[start_idx].f = nav_heuristic(start_sx, start_sy, goal_sx, goal_sy, allow_diag);
    nodes[start_idx].open = 1;

    static const int dirs8[8][2] = {
        { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 },
        { 1, 1 }, { 1, -1 }, { -1, 1 }, { -1, -1 }
    };
    static const int dirs4[4][2] = {
        { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }
    };

    int explored = 0;
    nav_result_t result = NAV_RESULT_UNREACHABLE;

    while (1) {
        int current = nav_find_open_min(nodes, node_count);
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
            float step_cost = base_cost * (float)cell_cost;
            float tentative_g = nodes[current].g + step_cost;
            if (!nodes[next_idx].open || tentative_g < nodes[next_idx].g) {
                nodes[next_idx].parent = current;
                nodes[next_idx].g = tentative_g;
                nodes[next_idx].f = tentative_g + nav_heuristic(nx, ny, goal_sx, goal_sy, allow_diag);
                nodes[next_idx].open = 1;
            }
        }
    }

    out_path->explored_nodes = explored;
    out_path->result = result;
    free(nodes);
    return out_path->result;
}

void nav_cost_grid_shutdown(void)
{
    free(g_cost_grid);
    g_cost_grid   = NULL;
    g_cost_grid_w = 0;
    g_cost_grid_h = 0;
    g_cost_gen    = UINT32_MAX;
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
