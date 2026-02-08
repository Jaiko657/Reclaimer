#include "game/ecs/ecs_game.h"
#include "engine/ecs/ecs_physics.h"
#include "engine/world/world_query.h"

#include <string.h>

ComponentMask   ecs_mask[ECS_MAX_ENTITIES];
uint32_t        ecs_gen[ECS_MAX_ENTITIES];
uint32_t        ecs_next_gen[ECS_MAX_ENTITIES];

bool g_world_has_map = true;
int g_world_subtile = 0;
bool g_world_has_los = true;
bool g_world_walkable = true;
int g_world_resolve_axis_calls = 0;
int g_world_resolve_mtv_calls = 0;
int g_phys_create_calls = 0;
uint32_t g_world_map_gen = 1;
uint32_t g_world_collision_gen = 1;
nav_result_t g_nav_stub_result = NAV_RESULT_OK;
nav_path_t g_nav_stub_path;
ecs_entity_t g_player = { UINT32_MAX, 0 };
cmp_position_t cmp_pos[ECS_MAX_ENTITIES];
cmp_velocity_t cmp_vel[ECS_MAX_ENTITIES];
cmp_anim_t cmp_anim[ECS_MAX_ENTITIES];
cmp_sprite_t cmp_spr[ECS_MAX_ENTITIES];
cmp_collider_t cmp_col[ECS_MAX_ENTITIES];
cmp_phys_body_t cmp_phys_body[ECS_MAX_ENTITIES];

void ecs_system_domains_stub_reset(void)
{
    memset(ecs_mask, 0, sizeof(ecs_mask));
    memset(ecs_gen, 0, sizeof(ecs_gen));
    memset(ecs_next_gen, 0, sizeof(ecs_next_gen));
    memset(cmp_pos, 0, sizeof(cmp_pos));
    memset(cmp_vel, 0, sizeof(cmp_vel));
    memset(cmp_anim, 0, sizeof(cmp_anim));
    memset(cmp_spr, 0, sizeof(cmp_spr));
    memset(cmp_col, 0, sizeof(cmp_col));
    memset(cmp_phys_body, 0, sizeof(cmp_phys_body));
    g_world_has_map = true;
    g_world_subtile = 0;
    g_world_has_los = true;
    g_world_walkable = true;
    g_world_resolve_axis_calls = 0;
    g_world_resolve_mtv_calls = 0;
    g_phys_create_calls = 0;
    g_world_map_gen = 1;
    g_world_collision_gen = 1;
    nav_path_reset(&g_nav_stub_path);
    g_nav_stub_result = NAV_RESULT_OK;
    g_player = ecs_null();
}

bool ecs_alive_idx(int i)
{
    return ecs_gen[i] != 0;
}

int ent_index_checked(ecs_entity_t e)
{
    return (e.idx < ECS_MAX_ENTITIES && ecs_gen[e.idx] == e.gen && e.gen != 0)
        ? (int)e.idx : -1;
}

int ent_index_unchecked(ecs_entity_t e)
{
    return (int)e.idx;
}

bool ecs_alive_handle(ecs_entity_t e)
{
    return ent_index_checked(e) >= 0;
}

ecs_entity_t handle_from_index(int i)
{
    return (ecs_entity_t){ (uint32_t)i, ecs_gen[i] };
}

ecs_entity_t ecs_find_player(void)
{
    return g_player;
}

int world_subtile_size(void)
{
    return g_world_subtile;
}

int world_tile_size(void)
{
    return 32;
}

bool world_size_tiles(int* out_w, int* out_h)
{
    if (out_w) *out_w = 20;
    if (out_h) *out_h = 20;
    return g_world_has_map;
}

uint32_t world_map_generation(void)
{
    return g_world_map_gen;
}

uint32_t world_collision_generation(void)
{
    return g_world_collision_gen;
}

bool world_has_line_of_sight(
    float ax, float ay,
    float bx, float by,
    float max_dist,
    float clear_hx,
    float clear_hy)
{
    (void)ax;
    (void)ay;
    (void)bx;
    (void)by;
    (void)max_dist;
    (void)clear_hx;
    (void)clear_hy;
    return g_world_has_los;
}

bool world_is_walkable_rect_px(float x, float y, float hx, float hy)
{
    (void)x;
    (void)y;
    (void)hx;
    (void)hy;
    return g_world_walkable;
}

bool world_has_map(void)
{
    return g_world_has_map;
}

void nav_path_reset(nav_path_t* path)
{
    if (!path) return;
    memset(path, 0, sizeof(*path));
    path->result = NAV_RESULT_INVALID_QUERY;
}

nav_result_t nav_find_path(const nav_query_t* query, nav_path_t* out_path)
{
    (void)query;
    if (!out_path) return NAV_RESULT_INVALID_QUERY;
    *out_path = g_nav_stub_path;
    out_path->result = g_nav_stub_result;
    return g_nav_stub_result;
}

bool world_resolve_rect_axis_px(float* cx, float* cy, float hx, float hy, bool resolve_x)
{
    (void)cx;
    (void)cy;
    (void)hx;
    (void)hy;
    (void)resolve_x;
    g_world_resolve_axis_calls++;
    return false;
}

bool world_resolve_rect_mtv_px(float* cx, float* cy, float hx, float hy)
{
    (void)cx;
    (void)cy;
    (void)hx;
    (void)hy;
    g_world_resolve_mtv_calls++;
    return false;
}

void ecs_phys_body_create_for_entity(int idx)
{
    g_phys_create_calls++;
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_phys_body[idx].created = true;
}
