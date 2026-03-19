#include "unity.h"

#include "engine/world/world_areas.h"

#include <string.h>

static tiled_property_t room1_props[] = {
    { .name = "AreaType", .value = "room" },
    { .name = "area_id", .value = "1" },
    { .name = "room_type", .value = "start" },
    { .name = "room_color", .value = "Blue" },
    { .name = "distance_from_start", .value = "0" },
    { .name = "door_count", .value = "1" },
    { .name = "importance", .value = "2.5" },
};

static tiled_property_t room2_props[] = {
    { .name = "AreaType", .value = "room" },
    { .name = "area_id", .value = "2" },
    { .name = "room_type", .value = "corridor" },
    { .name = "room_color", .value = "Orange" },
    { .name = "distance_from_start", .value = "1" },
    { .name = "door_count", .value = "1" },
    { .name = "importance", .value = "1.0" },
};

static tiled_property_t door_props[] = {
    { .name = "AreaType", .value = "door" },
    { .name = "room_a", .value = "1" },
    { .name = "room_b", .value = "2" },
};

static tiled_property_t ignored_props[] = {
    { .name = "AreaType", .value = "room" },
    { .name = "area_id", .value = "-1" },
};

static world_map_t make_world_areas_test_map(void)
{
    static tiled_object_t objects[] = {
        {
            .layer_name = "Areas",
            .x = 0.0f, .y = 0.0f, .w = 32.0f, .h = 32.0f,
            .property_count = sizeof(room1_props) / sizeof(room1_props[0]),
            .properties = room1_props,
        },
        {
            .layer_name = "Areas",
            .x = 32.0f, .y = 0.0f, .w = 32.0f, .h = 32.0f,
            .property_count = sizeof(room2_props) / sizeof(room2_props[0]),
            .properties = room2_props,
        },
        {
            .layer_name = "Areas",
            .x = 30.0f, .y = 8.0f, .w = 4.0f, .h = 16.0f,
            .property_count = sizeof(door_props) / sizeof(door_props[0]),
            .properties = door_props,
        },
        {
            .layer_name = "Other",
            .x = 0.0f, .y = 0.0f, .w = 10.0f, .h = 10.0f,
            .property_count = sizeof(room1_props) / sizeof(room1_props[0]),
            .properties = room1_props,
        },
        {
            .layer_name = "Areas",
            .x = 80.0f, .y = 0.0f, .w = 16.0f, .h = 16.0f,
            .property_count = sizeof(ignored_props) / sizeof(ignored_props[0]),
            .properties = ignored_props,
        },
    };

    world_map_t map = {0};
    map.width = 4;
    map.height = 2;
    map.tilewidth = 16;
    map.tileheight = 16;
    map.object_count = sizeof(objects) / sizeof(objects[0]);
    map.objects = objects;
    return map;
}

void test_world_areas_load_and_lookup_basics(void)
{
    world_map_t map = make_world_areas_test_map();
    world_areas_shutdown();

    TEST_ASSERT_TRUE(world_areas_load(&map));
    TEST_ASSERT_TRUE(world_areas_ready());
    TEST_ASSERT_NOT_NULL(world_areas_get());
    TEST_ASSERT_EQUAL_INT(2, world_areas_get()->room_count);
    TEST_ASSERT_EQUAL_INT(1, world_areas_get()->door_count);

    const area_room_t* room1 = world_areas_room_by_id(1);
    TEST_ASSERT_NOT_NULL(room1);
    TEST_ASSERT_EQUAL_INT(1, room1->neighbor_count);
    TEST_ASSERT_EQUAL_INT(2, room1->neighbors[0]);
}

void test_world_areas_room_meta_and_string_helpers(void)
{
    world_map_t map = make_world_areas_test_map();
    area_room_meta_t meta = {0};
    world_areas_shutdown();
    TEST_ASSERT_TRUE(world_areas_load(&map));

    TEST_ASSERT_TRUE(world_areas_room_meta(1, &meta));
    TEST_ASSERT_TRUE(meta.has_authored_meta);
    TEST_ASSERT_EQUAL_INT(AREA_ROOM_TYPE_START, meta.type);
    TEST_ASSERT_EQUAL_INT(AREA_ROOM_COLOR_BLUE, meta.color);
    TEST_ASSERT_EQUAL_INT(0, meta.distance_from_start);
    TEST_ASSERT_EQUAL_INT(1, meta.door_count);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 2.5f, meta.importance);

    TEST_ASSERT_EQUAL_STRING("start", world_areas_room_type_str(meta.type));
    TEST_ASSERT_EQUAL_STRING("Blue", world_areas_room_color_str(meta.color));
    TEST_ASSERT_EQUAL_STRING("NOT_READY", world_areas_point_kind_str(WORLD_AREAS_POINT_NOT_READY));
    TEST_ASSERT_EQUAL_STRING("?", world_areas_point_kind_str((world_areas_point_kind_t)999));
}

void test_world_areas_point_and_tile_queries(void)
{
    world_map_t map = make_world_areas_test_map();
    room_id_t rid = ROOM_ID_INVALID;
    world_areas_shutdown();
    TEST_ASSERT_TRUE(world_areas_load(&map));

    TEST_ASSERT_EQUAL_INT(WORLD_AREAS_POINT_IN_ROOM, world_areas_room_at_point(8.0f, 8.0f, &rid));
    TEST_ASSERT_EQUAL_INT(1, rid);
    TEST_ASSERT_EQUAL_INT(WORLD_AREAS_POINT_IN_ROOM, world_areas_room_at_point(48.0f, 8.0f, NULL));
    TEST_ASSERT_EQUAL_INT(WORLD_AREAS_POINT_IN_ROOM, world_areas_room_at_point(31.0f, 12.0f, &rid));
    TEST_ASSERT_TRUE(rid >= 0);
    TEST_ASSERT_EQUAL_INT(WORLD_AREAS_POINT_OUTSIDE, world_areas_room_at_point(200.0f, 200.0f, &rid));

    TEST_ASSERT_EQUAL_INT(1, world_areas_room_at_tile(0, 0));
    TEST_ASSERT_TRUE(world_areas_room_at_tile(3, 0) >= 0);
    TEST_ASSERT_EQUAL_INT(-1, world_areas_room_at_tile(-1, 0));
    TEST_ASSERT_EQUAL_INT(-1, world_areas_room_at_tile(99, 99));
}

void test_world_areas_distance_reachable_center_and_location_queries(void)
{
    world_map_t map = make_world_areas_test_map();
    float cx = 0.0f;
    float cy = 0.0f;
    world_areas_shutdown();
    TEST_ASSERT_TRUE(world_areas_load(&map));

    TEST_ASSERT_EQUAL_INT(0, world_areas_distance(1, 1));
    TEST_ASSERT_EQUAL_INT(1, world_areas_distance(1, 2));
    TEST_ASSERT_EQUAL_INT(-1, world_areas_distance(1, 99));
    TEST_ASSERT_TRUE(world_areas_reachable(1, 2, 1));
    TEST_ASSERT_FALSE(world_areas_reachable(1, 2, 0));

    TEST_ASSERT_TRUE(world_areas_room_center(1, &cx, &cy));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 16.0f, cx);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 16.0f, cy);
    TEST_ASSERT_FALSE(world_areas_room_center(99, &cx, &cy));

    location_area_t door_loc = world_areas_location_at_point(31.0f, 12.0f);
    TEST_ASSERT_EQUAL_INT(LOCATION_AREA_TYPE_DOOR, door_loc.type);
    TEST_ASSERT_EQUAL_INT(1, door_loc.door.room_a);
    TEST_ASSERT_EQUAL_INT(2, door_loc.door.room_b);

    location_area_t room_loc = world_areas_location_at_point(8.0f, 8.0f);
    TEST_ASSERT_EQUAL_INT(LOCATION_AREA_TYPE_ROOM, room_loc.type);
    TEST_ASSERT_EQUAL_INT(1, room_loc.room.room_id);
}

void test_world_areas_room_random_point_returns_valid_in_room_point(void)
{
    world_map_t map = make_world_areas_test_map();
    uint32_t rng = 12345u;
    float x = 0.0f;
    float y = 0.0f;
    room_id_t rid = ROOM_ID_INVALID;

    world_areas_shutdown();
    TEST_ASSERT_TRUE(world_areas_load(&map));

    TEST_ASSERT_TRUE(world_areas_room_random_point(1, &rng, 4.0f, &x, &y));
    TEST_ASSERT_EQUAL_INT(WORLD_AREAS_POINT_IN_ROOM, world_areas_room_at_point(x, y, &rid));
    TEST_ASSERT_EQUAL_INT(1, rid);
    TEST_ASSERT_NULL(world_areas_door_at_point(x, y));
    TEST_ASSERT_TRUE(x >= 4.0f);
    TEST_ASSERT_TRUE(x <= 28.0f);
    TEST_ASSERT_TRUE(y >= 4.0f);
    TEST_ASSERT_TRUE(y <= 28.0f);

    TEST_ASSERT_FALSE(world_areas_room_random_point(99, &rng, 4.0f, &x, &y));
    TEST_ASSERT_FALSE(world_areas_room_random_point(1, NULL, 4.0f, &x, &y));
}

void test_world_areas_nav_scoped_room_allows_neighbor_logic(void)
{
    world_map_t map = make_world_areas_test_map();
    world_areas_shutdown();
    TEST_ASSERT_TRUE(world_areas_load(&map));

    TEST_ASSERT_TRUE(world_areas_nav_scoped_room_allows(-1, -1, 99));
    TEST_ASSERT_TRUE(world_areas_nav_scoped_room_allows(1, -1, 1));
    TEST_ASSERT_TRUE(world_areas_nav_scoped_room_allows(1, 2, 2));
    TEST_ASSERT_TRUE(world_areas_nav_scoped_room_allows(1, -1, -1));
    TEST_ASSERT_TRUE(world_areas_nav_scoped_room_allows(1, -1, 2));
    TEST_ASSERT_FALSE(world_areas_nav_scoped_room_allows(1, -1, 3));
}

void test_world_areas_shutdown_and_not_ready_paths(void)
{
    room_id_t rid = ROOM_ID_INVALID;
    area_room_meta_t meta = {0};
    world_areas_shutdown();

    TEST_ASSERT_FALSE(world_areas_ready());
    TEST_ASSERT_NULL(world_areas_get());
    TEST_ASSERT_EQUAL_INT(WORLD_AREAS_POINT_NOT_READY, world_areas_room_at_point(1.0f, 1.0f, &rid));
    TEST_ASSERT_EQUAL_INT(-1, world_areas_room_id_for_nav_walk(1.0f, 1.0f));
    TEST_ASSERT_FALSE(world_areas_room_meta(1, &meta));
    TEST_ASSERT_FALSE(world_areas_room_meta(1, NULL));
    TEST_ASSERT_EQUAL_INT(-1, world_areas_room_at_tile(0, 0));
}
