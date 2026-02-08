#include "engine/services/navigation/navigation.h"

#include "engine/world/world_query.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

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

static bool nav_cell_walkable(int sx, int sy, int ss, int grid_w, int grid_h, float hx, float hy)
{
    if (sx < 0 || sy < 0 || sx >= grid_w || sy >= grid_h) return false;
    float px = 0.0f;
    float py = 0.0f;
    nav_cell_center(sx, sy, ss, &px, &py);
    return world_is_walkable_rect_px(px, py, hx, hy);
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

static nav_result_t nav_reconstruct_and_smooth(const nav_query_t* query,
                                               const nav_node_t* nodes,
                                               int goal_idx,
                                               int ss,
                                               int grid_w,
                                               nav_path_t* out_path)
{
    int raw_count = 0;
    int cursor = goal_idx;
    while (cursor >= 0) {
        raw_count++;
        cursor = nodes[cursor].parent;
    }
    if (raw_count <= 1) {
        return NAV_RESULT_ALREADY_THERE;
    }

    int* raw = (int*)malloc((size_t)raw_count * sizeof(int));
    if (!raw) return NAV_RESULT_BUDGET_EXCEEDED;

    cursor = goal_idx;
    for (int i = raw_count - 1; i >= 0; --i) {
        raw[i] = cursor;
        cursor = nodes[cursor].parent;
    }

    int out_count = 0;
    int anchor = 0;
    float anchor_x = query->start_x;
    float anchor_y = query->start_y;

    while (anchor < raw_count - 1) {
        int best = anchor + 1;
        for (int cand = anchor + 1; cand < raw_count; ++cand) {
            float cand_x = 0.0f;
            float cand_y = 0.0f;
            if (cand == raw_count - 1) {
                cand_x = query->goal_x;
                cand_y = query->goal_y;
            } else {
                int sx = raw[cand] % grid_w;
                int sy = raw[cand] / grid_w;
                nav_cell_center(sx, sy, ss, &cand_x, &cand_y);
            }

            if (!world_has_line_of_sight(anchor_x, anchor_y, cand_x, cand_y, -1.0f, query->hx, query->hy)) {
                break;
            }
            best = cand;
        }

        if (out_count >= NAV_PATH_MAX_POINTS) {
            free(raw);
            return NAV_RESULT_BUDGET_EXCEEDED;
        }

        if (best == raw_count - 1) {
            out_path->points[out_count++] = (nav_point_t){ .x = query->goal_x, .y = query->goal_y };
            anchor_x = query->goal_x;
            anchor_y = query->goal_y;
        } else {
            int sx = raw[best] % grid_w;
            int sy = raw[best] / grid_w;
            nav_cell_center(sx, sy, ss, &anchor_x, &anchor_y);
            out_path->points[out_count++] = (nav_point_t){ .x = anchor_x, .y = anchor_y };
        }
        anchor = best;
    }

    free(raw);
    out_path->point_count = out_count;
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

    if (!world_is_walkable_rect_px(query->start_x, query->start_y, query->hx, query->hy)) {
        return NAV_RESULT_INVALID_QUERY;
    }
    if (!world_is_walkable_rect_px(query->goal_x, query->goal_y, query->hx, query->hy)) {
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
            result = nav_reconstruct_and_smooth(query, nodes, goal_idx, ss, grid_w, out_path);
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
            if (!nav_cell_walkable(nx, ny, ss, grid_w, grid_h, query->hx, query->hy)) continue;

            if (dx != 0 && dy != 0) {
                if (!nav_cell_walkable(cx + dx, cy, ss, grid_w, grid_h, query->hx, query->hy)) continue;
                if (!nav_cell_walkable(cx, cy + dy, ss, grid_w, grid_h, query->hx, query->hy)) continue;
            }

            int next_idx = ny * grid_w + nx;
            if (nodes[next_idx].closed) continue;

            float step_cost = (dx != 0 && dy != 0) ? 1.41421356237f : 1.0f;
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
