#include "unity.h"

#include "engine/services/navigation/navigation.h"
#include "engine/world/world_collision_internal.h"
#include "engine/world/world_query.h"

#include <stdlib.h>

static world_map_t make_min_map(int w, int h,
                                tiled_tileset_t* tilesets, size_t tileset_count,
                                tiled_layer_t* layers, size_t layer_count)
{
    world_map_t map = {0};
    map.width = w;
    map.height = h;
    map.tilewidth = world_tile_size();
    map.tileheight = world_tile_size();
    map.tilesets = tilesets;
    map.tileset_count = tileset_count;
    map.layers = layers;
    map.layer_count = layer_count;
    return map;
}

static tiled_layer_t make_layer(int w, int h)
{
    tiled_layer_t layer = {0};
    layer.name = "walls";
    layer.width = w;
    layer.height = h;
    layer.collision = true;
    layer.gids = (uint32_t*)calloc((size_t)w * (size_t)h, sizeof(uint32_t));
    return layer;
}

void test_navigation_finds_route_around_wall(void)
{
    const uint16_t FULL = (uint16_t)((1u << 16) - 1u);
    uint16_t colliders[2] = {0, FULL};
    bool no_merge[2] = {false, false};
    tiled_tileset_t tilesets[1] = {0};
    tilesets[0].first_gid = 1;
    tilesets[0].tilecount = 2;
    tilesets[0].colliders = colliders;
    tilesets[0].no_merge_collider = no_merge;

    tiled_layer_t layer = make_layer(3, 3);
    TEST_ASSERT_NOT_NULL(layer.gids);
    layer.gids[1 + 1 * 3] = 2u; // center solid

    tiled_layer_t layers[1] = { layer };
    world_map_t map = make_min_map(3, 3, tilesets, 1, layers, 1);
    TEST_ASSERT_TRUE(world_collision_build_from_map(&map, "walls"));

    nav_query_t q = {
        .start_x = 4.0f,
        .start_y = 36.0f,
        .goal_x = 68.0f,
        .goal_y = 36.0f,
        .hx = 0.0f,
        .hy = 0.0f,
        .max_nodes = 1024,
        .flags = NAV_FLAG_ALLOW_DIAGONAL,
    };
    nav_path_t path;
    TEST_ASSERT_EQUAL_INT(NAV_RESULT_OK, nav_find_path(&q, &path));
    TEST_ASSERT_TRUE(path.point_count >= 2);
    TEST_ASSERT_FALSE(path.points[0].y == 36.0f && path.points[path.point_count - 1].y == 36.0f && path.point_count == 1);

    world_collision_shutdown();
    free(layer.gids);
}

void test_navigation_reports_unreachable_for_sealed_goal(void)
{
    const uint16_t FULL = (uint16_t)((1u << 16) - 1u);
    uint16_t colliders[2] = {0, FULL};
    bool no_merge[2] = {false, false};
    tiled_tileset_t tilesets[1] = {0};
    tilesets[0].first_gid = 1;
    tilesets[0].tilecount = 2;
    tilesets[0].colliders = colliders;
    tilesets[0].no_merge_collider = no_merge;

    tiled_layer_t layer = make_layer(3, 3);
    TEST_ASSERT_NOT_NULL(layer.gids);
    layer.gids[1] = 2u;
    layer.gids[3] = 2u;
    layer.gids[5] = 2u;
    layer.gids[7] = 2u;

    tiled_layer_t layers[1] = { layer };
    world_map_t map = make_min_map(3, 3, tilesets, 1, layers, 1);
    TEST_ASSERT_TRUE(world_collision_build_from_map(&map, "walls"));

    nav_query_t q = {
        .start_x = 4.0f,
        .start_y = 4.0f,
        .goal_x = 36.0f,
        .goal_y = 36.0f,
        .hx = 0.0f,
        .hy = 0.0f,
        .max_nodes = 1024,
        .flags = NAV_FLAG_ALLOW_DIAGONAL,
    };
    nav_path_t path;
    TEST_ASSERT_EQUAL_INT(NAV_RESULT_UNREACHABLE, nav_find_path(&q, &path));

    world_collision_shutdown();
    free(layer.gids);
}

void test_navigation_rejects_diagonal_corner_cutting(void)
{
    const uint16_t FULL = (uint16_t)((1u << 16) - 1u);
    uint16_t colliders[2] = {0, FULL};
    bool no_merge[2] = {false, false};
    tiled_tileset_t tilesets[1] = {0};
    tilesets[0].first_gid = 1;
    tilesets[0].tilecount = 2;
    tilesets[0].colliders = colliders;
    tilesets[0].no_merge_collider = no_merge;

    tiled_layer_t layer = make_layer(2, 2);
    TEST_ASSERT_NOT_NULL(layer.gids);
    layer.gids[1] = 2u;
    layer.gids[2] = 2u;

    tiled_layer_t layers[1] = { layer };
    world_map_t map = make_min_map(2, 2, tilesets, 1, layers, 1);
    TEST_ASSERT_TRUE(world_collision_build_from_map(&map, "walls"));

    nav_query_t q = {
        .start_x = 4.0f,
        .start_y = 4.0f,
        .goal_x = 36.0f,
        .goal_y = 36.0f,
        .hx = 0.0f,
        .hy = 0.0f,
        .max_nodes = 256,
        .flags = NAV_FLAG_ALLOW_DIAGONAL,
    };
    nav_path_t path;
    TEST_ASSERT_EQUAL_INT(NAV_RESULT_UNREACHABLE, nav_find_path(&q, &path));

    world_collision_shutdown();
    free(layer.gids);
}

void test_navigation_smooths_open_path_to_single_goal_waypoint(void)
{
    uint16_t colliders[1] = {0};
    bool no_merge[1] = {false};
    tiled_tileset_t tilesets[1] = {0};
    tilesets[0].first_gid = 1;
    tilesets[0].tilecount = 1;
    tilesets[0].colliders = colliders;
    tilesets[0].no_merge_collider = no_merge;

    tiled_layer_t layer = make_layer(4, 1);
    TEST_ASSERT_NOT_NULL(layer.gids);
    for (int i = 0; i < 4; ++i) layer.gids[i] = 1u;

    tiled_layer_t layers[1] = { layer };
    world_map_t map = make_min_map(4, 1, tilesets, 1, layers, 1);
    TEST_ASSERT_TRUE(world_collision_build_from_map(&map, "walls"));

    nav_query_t q = {
        .start_x = 4.0f,
        .start_y = 4.0f,
        .goal_x = 100.0f,
        .goal_y = 4.0f,
        .hx = 0.0f,
        .hy = 0.0f,
        .max_nodes = 256,
        .flags = NAV_FLAG_ALLOW_DIAGONAL,
    };
    nav_path_t path;
    TEST_ASSERT_EQUAL_INT(NAV_RESULT_OK, nav_find_path(&q, &path));
    TEST_ASSERT_EQUAL_INT(1, path.point_count);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 100.0f, path.points[0].x);

    world_collision_shutdown();
    free(layer.gids);
}
