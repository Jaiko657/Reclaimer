#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    NAV_RESULT_OK = 0,
    NAV_RESULT_ALREADY_THERE,
    NAV_RESULT_UNREACHABLE,
    NAV_RESULT_BUDGET_EXCEEDED,
    NAV_RESULT_INVALID_QUERY,
} nav_result_t;

enum {
    NAV_FLAG_ALLOW_DIAGONAL = 1u << 0,
};

typedef struct {
    float x;
    float y;
} nav_point_t;

typedef bool (*nav_walkable_fn)(float cx, float cy, float hx, float hy, void* user);
typedef uint8_t (*nav_extra_cost_fn)(float cx, float cy, float hx, float hy, void* user);

#define NAV_PATH_MAX_POINTS 128

typedef struct {
    float start_x;
    float start_y;
    float goal_x;
    float goal_y;
    float hx;
    float hy;
    int max_nodes;
    unsigned int flags;
    nav_walkable_fn walkable_fn;
    nav_extra_cost_fn extra_cost_fn;
    void* walkable_user;
} nav_query_t;

typedef struct {
    nav_result_t result;
    int point_count;
    int explored_nodes;
    nav_point_t points[NAV_PATH_MAX_POINTS];
} nav_path_t;

void nav_path_reset(nav_path_t* path);
nav_result_t nav_find_path(const nav_query_t* query, nav_path_t* out_path);

void nav_cost_grid_shutdown(void);
uint8_t nav_get_cost_at_world_point(float wx, float wy);
