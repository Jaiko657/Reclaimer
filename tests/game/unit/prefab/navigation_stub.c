#include "engine/services/navigation/navigation.h"

void nav_path_reset(nav_path_t* path)
{
    if (!path) return;
    path->result = NAV_RESULT_INVALID_QUERY;
    path->point_count = 0;
    path->explored_nodes = 0;
}

nav_result_t nav_find_path(const nav_query_t* query, nav_path_t* out_path)
{
    (void)query;
    nav_path_reset(out_path);
    return NAV_RESULT_UNREACHABLE;
}

void nav_cost_grid_shutdown(void) {}

uint8_t nav_get_cost_at_world_point(float wx, float wy)
{
    (void)wx;
    (void)wy;
    return 0;
}
