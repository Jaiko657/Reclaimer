#include "engine/ecs/ecs.h"

ecs_entity_t ecs_find_player(void)
{
    return ecs_null();
}

bool renderer_screen_to_world(float screen_x, float screen_y, float* out_x, float* out_y)
{
    if (out_x) *out_x = screen_x;
    if (out_y) *out_y = screen_y;
    return true;
}
