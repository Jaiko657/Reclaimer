#include "door_registry_test_wa.h"

#include <string.h>

static world_areas_t g_areas_copy;
static const world_areas_t* g_areas_active;

static door_registry_test_room_at_fn g_room_at_fn;
static void* g_room_at_user;

void door_registry_test_wa_reset(void)
{
    memset(&g_areas_copy, 0, sizeof(g_areas_copy));
    g_areas_active = NULL;
    g_room_at_fn = NULL;
    g_room_at_user = NULL;
}

void door_registry_test_wa_use_static_copy(const world_areas_t* src)
{
    if (!src) {
        g_areas_active = NULL;
        return;
    }
    g_areas_copy = *src;
    g_areas_active = &g_areas_copy;
}

void door_registry_test_wa_set_room_at(door_registry_test_room_at_fn fn, void* user)
{
    g_room_at_fn = fn;
    g_room_at_user = user;
}

const world_areas_t* world_areas_get(void)
{
    return g_areas_active;
}

world_areas_point_kind_t world_areas_room_at_point(float wx, float wy, room_id_t* out_room)
{
    if (g_room_at_fn)
        return g_room_at_fn(wx, wy, out_room, g_areas_active, g_room_at_user);
    if (out_room) *out_room = ROOM_ID_INVALID;
    return WORLD_AREAS_POINT_OUTSIDE;
}
