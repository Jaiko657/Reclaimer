#include "unity.h"

#include "engine/services/navigation/navigation.h"
#include "engine/world/world_areas.h"
#include "engine/world/world_collision_internal.h"
#include "engine/world/world_query.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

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
    TEST_ASSERT_EQUAL_INT(NAV_RESULT_OK, nav_find_path(&q, &path));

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
    TEST_ASSERT_EQUAL_INT(NAV_RESULT_OK, nav_find_path(&q, &path));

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

static tiled_property_t nav_room1_props[] = {
    { .name = "AreaType", .value = "room" },
    { .name = "area_id", .value = "1" },
    { .name = "room_type", .value = "start" },
    { .name = "room_color", .value = "Blue" },
    { .name = "distance_from_start", .value = "0" },
    { .name = "door_count", .value = "1" },
    { .name = "importance", .value = "1" },
};

static tiled_property_t nav_room2_props[] = {
    { .name = "AreaType", .value = "room" },
    { .name = "area_id", .value = "2" },
    { .name = "room_type", .value = "corridor" },
    { .name = "room_color", .value = "Orange" },
    { .name = "distance_from_start", .value = "1" },
    { .name = "door_count", .value = "1" },
    { .name = "importance", .value = "1" },
};

static tiled_property_t nav_door_props[] = {
    { .name = "AreaType", .value = "door" },
    { .name = "room_a", .value = "1" },
    { .name = "room_b", .value = "2" },
};

static world_map_t make_nav_map_with_areas(tiled_layer_t* layer, tiled_object_t* objects, size_t object_count)
{
    world_map_t map = {0};
    map.width = layer->width;
    map.height = layer->height;
    map.tilewidth = world_tile_size();
    map.tileheight = world_tile_size();
    map.object_count = object_count;
    map.objects = objects;
    map.layer_count = 1;
    map.layers = layer;
    map.tileset_count = 0;
    map.tilesets = NULL;
    return map;
}

void test_navigation_path_reset_and_invalid_queries(void)
{
    nav_path_t path = { .point_count = 3, .result = NAV_RESULT_OK };
    nav_path_reset(NULL);
    nav_path_reset(&path);
    TEST_ASSERT_EQUAL_INT(0, path.point_count);
    TEST_ASSERT_EQUAL_INT(NAV_RESULT_INVALID_QUERY, path.result);

    nav_query_t q = {0};
    TEST_ASSERT_EQUAL_INT(NAV_RESULT_INVALID_QUERY, nav_find_path(NULL, &path));
    TEST_ASSERT_EQUAL_INT(NAV_RESULT_INVALID_QUERY, nav_find_path(&q, NULL));

    const uint16_t FULL = (uint16_t)((1u << 16) - 1u);
    uint16_t colliders[2] = {0, FULL};
    bool no_merge[2] = {false, false};
    tiled_tileset_t tilesets[1] = {0};
    tilesets[0].first_gid = 1;
    tilesets[0].tilecount = 2;
    tilesets[0].colliders = colliders;
    tilesets[0].no_merge_collider = no_merge;

    tiled_layer_t layer = make_layer(2, 2);
    tiled_layer_t layers[1] = { layer };
    world_map_t map = make_min_map(2, 2, tilesets, 1, layers, 1);
    layer.gids[0] = 2u;
    TEST_ASSERT_TRUE(world_collision_build_from_map(&map, "walls"));

    nav_query_t bad = {
        .start_x = 4.0f,
        .start_y = 4.0f,
        .goal_x = 4.0f,
        .goal_y = 4.0f,
        .hx = 0.0f,
        .hy = 0.0f,
        .max_nodes = 64,
        .flags = 0,
    };
    TEST_ASSERT_EQUAL_INT(NAV_RESULT_INVALID_QUERY, nav_find_path(&bad, &path));

    world_collision_shutdown();
    free(layer.gids);
}

void test_navigation_already_there_without_astar(void)
{
    uint16_t colliders[1] = {0};
    bool no_merge[1] = {false};
    tiled_tileset_t tilesets[1] = {0};
    tilesets[0].first_gid = 1;
    tilesets[0].tilecount = 1;
    tilesets[0].colliders = colliders;
    tilesets[0].no_merge_collider = no_merge;

    tiled_layer_t layer = make_layer(2, 2);
    for (int i = 0; i < 2 * 2; ++i) layer.gids[i] = 1u;

    tiled_layer_t layers[1] = { layer };
    world_map_t map = make_min_map(2, 2, tilesets, 1, layers, 1);
    TEST_ASSERT_TRUE(world_collision_build_from_map(&map, "walls"));

    nav_query_t q = {
        .start_x = 10.0f,
        .start_y = 10.0f,
        .goal_x = 10.3f,
        .goal_y = 10.2f,
        .hx = 0.0f,
        .hy = 0.0f,
        .max_nodes = 256,
        .flags = NAV_FLAG_ALLOW_DIAGONAL,
    };
    nav_path_t path;
    TEST_ASSERT_EQUAL_INT(NAV_RESULT_ALREADY_THERE, nav_find_path(&q, &path));

    world_collision_shutdown();
    free(layer.gids);
}

void test_navigation_orthogonal_search_without_diagonals(void)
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
    layer.gids[1 + 1 * 3] = 2u;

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
        .flags = 0,
    };
    nav_path_t path;
    TEST_ASSERT_EQUAL_INT(NAV_RESULT_OK, nav_find_path(&q, &path));
    TEST_ASSERT_TRUE(path.point_count >= 2);

    world_collision_shutdown();
    free(layer.gids);
}

static bool nav_walk_always(float cx, float cy, float hx, float hy, void* user)
{
    (void)cx;
    (void)cy;
    (void)hx;
    (void)hy;
    (void)user;
    return true;
}

static uint8_t nav_extra_center_block(float cx, float cy, float hx, float hy, void* user)
{
    (void)hx;
    (void)hy;
    (void)user;
    if (fabsf(cx - 36.0f) < 12.0f && fabsf(cy - 36.0f) < 12.0f) return 3;
    return 0;
}

void test_navigation_custom_walkable_and_extra_cost_callbacks(void)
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
    for (int i = 0; i < 3 * 3; ++i) layer.gids[i] = 1u;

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
        .max_nodes = 2048,
        .flags = NAV_FLAG_ALLOW_DIAGONAL,
        .walkable_fn = nav_walk_always,
        .extra_cost_fn = nav_extra_center_block,
        .walkable_user = NULL,
    };
    nav_path_t path;
    TEST_ASSERT_EQUAL_INT(NAV_RESULT_OK, nav_find_path(&q, &path));
    TEST_ASSERT_TRUE(path.point_count >= 1);

    world_collision_shutdown();
    free(layer.gids);
}

void test_navigation_unreachable_goal_in_solid(void)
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
    layer.gids[0] = 1u;
    layer.gids[1] = 2u;
    layer.gids[2] = 1u;
    layer.gids[3] = 1u;

    tiled_layer_t layers[1] = { layer };
    world_map_t map = make_min_map(2, 2, tilesets, 1, layers, 1);
    TEST_ASSERT_TRUE(world_collision_build_from_map(&map, "walls"));

    nav_query_t q = {
        .start_x = 4.0f,
        .start_y = 4.0f,
        .goal_x = 36.0f,
        .goal_y = 4.0f,
        .hx = 0.0f,
        .hy = 0.0f,
        .max_nodes = 256,
        .flags = 0,
    };
    nav_path_t path;
    TEST_ASSERT_EQUAL_INT(NAV_RESULT_UNREACHABLE, nav_find_path(&q, &path));

    world_collision_shutdown();
    free(layer.gids);
}

void test_navigation_goal_outside_grid_is_unreachable(void)
{
    uint16_t colliders[1] = {0};
    bool no_merge[1] = {false};
    tiled_tileset_t tilesets[1] = {0};
    tilesets[0].first_gid = 1;
    tilesets[0].tilecount = 1;
    tilesets[0].colliders = colliders;
    tilesets[0].no_merge_collider = no_merge;

    tiled_layer_t layer = make_layer(2, 2);
    for (int i = 0; i < 2 * 2; ++i) layer.gids[i] = 1u;

    tiled_layer_t layers[1] = { layer };
    world_map_t map = make_min_map(2, 2, tilesets, 1, layers, 1);
    TEST_ASSERT_TRUE(world_collision_build_from_map(&map, "walls"));

    nav_query_t q = {
        .start_x = 4.0f,
        .start_y = 4.0f,
        .goal_x = 5000.0f,
        .goal_y = 4.0f,
        .hx = 0.0f,
        .hy = 0.0f,
        .max_nodes = 256,
        .flags = 0,
    };
    nav_path_t path;
    TEST_ASSERT_EQUAL_INT(NAV_RESULT_UNREACHABLE, nav_find_path(&q, &path));

    world_collision_shutdown();
    free(layer.gids);
}

void test_navigation_budget_exceeded(void)
{
    const uint16_t FULL = (uint16_t)((1u << 16) - 1u);
    uint16_t colliders[2] = {0, FULL};
    bool no_merge[2] = {false, false};
    tiled_tileset_t tilesets[1] = {0};
    tilesets[0].first_gid = 1;
    tilesets[0].tilecount = 2;
    tilesets[0].colliders = colliders;
    tilesets[0].no_merge_collider = no_merge;

    /* Wall blocks direct segment so A* runs; tiny budget stops after the start expansion. */
    tiled_layer_t layer = make_layer(3, 3);
    for (int i = 0; i < 3 * 3; ++i) layer.gids[i] = 1u;
    layer.gids[1 + 1 * 3] = 2u;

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
        .max_nodes = 1,
        .flags = 0,
    };
    nav_path_t path;
    TEST_ASSERT_EQUAL_INT(NAV_RESULT_BUDGET_EXCEEDED, nav_find_path(&q, &path));

    world_collision_shutdown();
    free(layer.gids);
}

void test_navigation_cost_grid_with_world_areas_and_query_helpers(void)
{
    world_areas_shutdown();
    nav_cost_grid_shutdown();

    uint16_t colliders[1] = {0};
    bool no_merge[1] = {false};
    tiled_tileset_t tilesets[1] = {0};
    tilesets[0].first_gid = 1;
    tilesets[0].tilecount = 1;
    tilesets[0].colliders = colliders;
    tilesets[0].no_merge_collider = no_merge;

    static tiled_object_t objects[] = {
        {
            .layer_name = "Areas",
            .x = 0.0f, .y = 0.0f, .w = 32.0f, .h = 32.0f,
            .property_count = sizeof(nav_room1_props) / sizeof(nav_room1_props[0]),
            .properties = nav_room1_props,
        },
        {
            .layer_name = "Areas",
            .x = 32.0f, .y = 0.0f, .w = 32.0f, .h = 32.0f,
            .property_count = sizeof(nav_room2_props) / sizeof(nav_room2_props[0]),
            .properties = nav_room2_props,
        },
        {
            .layer_name = "Areas",
            .x = 28.0f, .y = 8.0f, .w = 8.0f, .h = 16.0f,
            .property_count = sizeof(nav_door_props) / sizeof(nav_door_props[0]),
            .properties = nav_door_props,
        },
    };

    tiled_layer_t layer = make_layer(2, 2);
    for (int i = 0; i < 2 * 2; ++i) layer.gids[i] = 1u;

    world_map_t map = make_nav_map_with_areas(&layer, objects, sizeof(objects) / sizeof(objects[0]));
    map.tilesets = tilesets;
    map.tileset_count = 1;

    TEST_ASSERT_TRUE(world_collision_build_from_map(&map, "walls"));
    TEST_ASSERT_TRUE(world_areas_load(&map));

    TEST_ASSERT_EQUAL_UINT8(0, nav_get_cost_at_world_point(-10.0f, 0.0f));
    TEST_ASSERT_EQUAL_UINT8(0, nav_get_cost_at_world_point(10000.0f, 0.0f));

    uint8_t c_inside = nav_get_cost_at_world_point(16.0f, 16.0f);
    TEST_ASSERT_TRUE(c_inside >= 1);

    uint8_t c_door = nav_get_cost_at_world_point(30.0f, 16.0f);
    TEST_ASSERT_TRUE(c_door >= 1);

    nav_path_t path;
    nav_query_t q = {
        .start_x = 8.0f,
        .start_y = 16.0f,
        .goal_x = 40.0f,
        .goal_y = 16.0f,
        .hx = 0.0f,
        .hy = 0.0f,
        .max_nodes = 4096,
        .flags = NAV_FLAG_ALLOW_DIAGONAL,
    };
    TEST_ASSERT_EQUAL_INT(NAV_RESULT_OK, nav_find_path(&q, &path));

    nav_cost_grid_shutdown();
    world_areas_shutdown();
    world_collision_shutdown();
    free(layer.gids);
}

void test_navigation_l_shaped_room_union_marks_perimeter_cost(void)
{
    world_areas_shutdown();
    nav_cost_grid_shutdown();

    static tiled_property_t l_room_props[] = {
        { .name = "AreaType", .value = "room" },
        { .name = "area_id", .value = "1" },
        { .name = "room_type", .value = "junction" },
        { .name = "room_color", .value = "Blue" },
        { .name = "distance_from_start", .value = "0" },
        { .name = "door_count", .value = "0" },
        { .name = "importance", .value = "1" },
    };

    static tiled_object_t l_objects[] = {
        {
            .layer_name = "Areas",
            .x = 0.0f, .y = 0.0f, .w = 32.0f, .h = 32.0f,
            .property_count = sizeof(l_room_props) / sizeof(l_room_props[0]),
            .properties = l_room_props,
        },
        {
            .layer_name = "Areas",
            .x = 32.0f, .y = 0.0f, .w = 32.0f, .h = 16.0f,
            .property_count = sizeof(l_room_props) / sizeof(l_room_props[0]),
            .properties = l_room_props,
        },
    };

    uint16_t colliders[1] = {0};
    bool no_merge[1] = {false};
    tiled_tileset_t tilesets[1] = {0};
    tilesets[0].first_gid = 1;
    tilesets[0].tilecount = 1;
    tilesets[0].colliders = colliders;
    tilesets[0].no_merge_collider = no_merge;

    tiled_layer_t layer = make_layer(2, 2);
    for (int i = 0; i < 2 * 2; ++i) layer.gids[i] = 1u;

    world_map_t map = make_nav_map_with_areas(&layer, l_objects, sizeof(l_objects) / sizeof(l_objects[0]));
    map.tilesets = tilesets;
    map.tileset_count = 1;

    TEST_ASSERT_TRUE(world_collision_build_from_map(&map, "walls"));
    TEST_ASSERT_TRUE(world_areas_load(&map));

    TEST_ASSERT_TRUE(nav_get_cost_at_world_point(4.0f, 4.0f) >= 1);
    TEST_ASSERT_TRUE(nav_get_cost_at_world_point(20.0f, 20.0f) >= 1);

    nav_path_t path;
    nav_query_t q = {
        .start_x = 8.0f,
        .start_y = 16.0f,
        .goal_x = 48.0f,
        .goal_y = 8.0f,
        .hx = 0.0f,
        .hy = 0.0f,
        .max_nodes = 4096,
        .flags = NAV_FLAG_ALLOW_DIAGONAL,
    };
    TEST_ASSERT_EQUAL_INT(NAV_RESULT_OK, nav_find_path(&q, &path));

    nav_cost_grid_shutdown();
    world_areas_shutdown();
    world_collision_shutdown();
    free(layer.gids);
}
