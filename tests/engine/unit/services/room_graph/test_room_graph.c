#include "unity.h"

#include "engine/services/room_graph/room_graph.h"
#include "room_graph_stubs.h"

#include <math.h>
#include <string.h>

static bool list_has_room(const room_graph_room_list_t* list, int room_id)
{
    for (int i = 0; i < list->count; ++i) {
        if (list->room_ids[i] == room_id) return true;
    }
    return false;
}

static void build_branch_fixture(void)
{
    room_graph_stub_world_mut();
    room_graph_stub_add_room(10, 0.0f, 0.0f, 10.0f, 10.0f, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_room(20, 10.0f, 0.0f, 10.0f, 10.0f, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_room(30, 20.0f, 0.0f, 10.0f, 10.0f, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_room(40, 20.0f, 10.0f, 10.0f, 10.0f, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_door(10, 20); /* 0 */
    room_graph_stub_add_door(20, 30); /* 1 */
    room_graph_stub_add_door(20, 40); /* 2 */
}

static float weighted_cost(int connector_id, void* user)
{
    const float* costs = (const float*)user;
    return costs[connector_id];
}

static bool room_id_is_40(int room_id, void* user)
{
    (void)user;
    return room_id == 40;
}

static bool never_match(int room_id, void* user)
{
    (void)room_id;
    (void)user;
    return false;
}

void setUp(void)
{
    room_graph_stub_reset();
    room_graph_shutdown();
}

void tearDown(void)
{
    room_graph_shutdown();
}

void test_rebuild_fails_when_world_areas_missing(void)
{
    TEST_ASSERT_FALSE(room_graph_rebuild_from_world_areas());
    TEST_ASSERT_FALSE(room_graph_ready());
    TEST_ASSERT_TRUE(strstr(room_graph_stub_last_log(), "world_areas not loaded") != NULL);
}

void test_rebuild_sets_ready_and_copies_rooms(void)
{
    room_graph_stub_world_mut();
    room_graph_stub_add_room(11, 4.0f, 8.0f, 6.0f, 10.0f, AREA_ROOM_TYPE_UNKNOWN);

    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());
    TEST_ASSERT_TRUE(room_graph_ready());
    TEST_ASSERT_EQUAL_INT(1, room_graph_node_count());

    int room_id = -1;
    float cx = 0.0f;
    float cy = 0.0f;
    room_graph_node_info(0, &room_id, &cx, &cy);
    TEST_ASSERT_EQUAL_INT(11, room_id);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 7.0f, cx);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 13.0f, cy);
}

void test_shutdown_clears_state(void)
{
    room_graph_stub_world_mut();
    room_graph_stub_add_room(1, 0, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());
    TEST_ASSERT_TRUE(room_graph_ready());

    room_graph_shutdown();
    TEST_ASSERT_FALSE(room_graph_ready());
    TEST_ASSERT_EQUAL_INT(0, room_graph_node_count());
    TEST_ASSERT_EQUAL_INT(-1, room_graph_distance(1, 1));
}

void test_rebuild_truncates_room_count_to_max_rooms(void)
{
    room_graph_stub_world_mut();
    for (int i = 0; i < ROOM_GRAPH_MAX_ROOMS + 1; ++i) {
        room_graph_stub_add_room(100 + i, (float)i, 0.0f, 2.0f, 2.0f, AREA_ROOM_TYPE_UNKNOWN);
    }
    room_graph_stub_add_door(100 + ROOM_GRAPH_MAX_ROOMS - 1, 100 + ROOM_GRAPH_MAX_ROOMS);

    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());
    TEST_ASSERT_EQUAL_INT(ROOM_GRAPH_MAX_ROOMS, room_graph_node_count());
    TEST_ASSERT_EQUAL_INT(-1, room_graph_distance(100, 100 + ROOM_GRAPH_MAX_ROOMS));
}

void test_rebuild_skips_doors_with_unknown_room_ids(void)
{
    room_graph_stub_world_mut();
    room_graph_stub_add_room(1, 0, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_room(2, 2, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_door(1, 999);
    room_graph_stub_add_door(1, 2);

    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());
    TEST_ASSERT_EQUAL_INT(1, room_graph_room_degree(1));
    TEST_ASSERT_EQUAL_INT(1, room_graph_distance(1, 2));
}

void test_add_edge_deduplicates_duplicate_doors(void)
{
    room_graph_stub_world_mut();
    room_graph_stub_add_room(1, 0, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_door(1, 1); /* self-loop triggers duplicate add_edge pass */

    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());
    TEST_ASSERT_EQUAL_INT(1, room_graph_room_degree(1));
}

void test_edge_count_capped_at_max_edges_per_room(void)
{
    room_graph_stub_world_mut();
    room_graph_stub_add_room(1, 0, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    for (int i = 0; i < 12; ++i) {
        room_graph_stub_add_room(100 + i, (float)i, 1.0f, 1.0f, 1.0f, AREA_ROOM_TYPE_UNKNOWN);
        room_graph_stub_add_door(1, 100 + i);
    }

    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());
    TEST_ASSERT_EQUAL_INT(8, room_graph_room_degree(1));
}

void test_distance_and_degree_basic_cases(void)
{
    build_branch_fixture();
    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());

    TEST_ASSERT_EQUAL_INT(0, room_graph_distance(10, 10));
    TEST_ASSERT_EQUAL_INT(2, room_graph_distance(10, 30));
    TEST_ASSERT_EQUAL_INT(-1, room_graph_distance(999, 10));
    TEST_ASSERT_EQUAL_INT(3, room_graph_room_degree(20));
    TEST_ASSERT_EQUAL_INT(-1, room_graph_room_degree(999));
}

void test_distance_returns_minus_one_when_unreachable(void)
{
    room_graph_stub_world_mut();
    room_graph_stub_add_room(1, 0, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_room(2, 2, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_room(3, 4, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_door(1, 2);
    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());
    TEST_ASSERT_EQUAL_INT(-1, room_graph_distance(1, 3));
}

void test_get_rooms_at_distance_cases(void)
{
    room_graph_room_list_t out;
    TEST_ASSERT_FALSE(room_graph_get_rooms_at_distance(1, 1, NULL));

    build_branch_fixture();
    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());

    TEST_ASSERT_FALSE(room_graph_get_rooms_at_distance(10, -1, &out));
    TEST_ASSERT_FALSE(room_graph_get_rooms_at_distance(999, 1, &out));
    TEST_ASSERT_TRUE(room_graph_get_rooms_at_distance(10, 0, &out));
    TEST_ASSERT_EQUAL_INT(1, out.count);
    TEST_ASSERT_EQUAL_INT(10, out.room_ids[0]);

    TEST_ASSERT_TRUE(room_graph_get_rooms_at_distance(10, 2, &out));
    TEST_ASSERT_EQUAL_INT(2, out.count);
    TEST_ASSERT_TRUE(list_has_room(&out, 30));
    TEST_ASSERT_TRUE(list_has_room(&out, 40));
}

void test_get_rooms_within_distance_cases(void)
{
    room_graph_room_list_t out;
    TEST_ASSERT_FALSE(room_graph_get_rooms_within_distance(1, 1, NULL));

    build_branch_fixture();
    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());

    TEST_ASSERT_FALSE(room_graph_get_rooms_within_distance(10, -1, &out));
    TEST_ASSERT_FALSE(room_graph_get_rooms_within_distance(999, 1, &out));

    TEST_ASSERT_TRUE(room_graph_get_rooms_within_distance(10, 2, &out));
    TEST_ASSERT_EQUAL_INT(4, out.count);
    TEST_ASSERT_TRUE(list_has_room(&out, 10));
    TEST_ASSERT_TRUE(list_has_room(&out, 20));
    TEST_ASSERT_TRUE(list_has_room(&out, 30));
    TEST_ASSERT_TRUE(list_has_room(&out, 40));
}

void test_find_route_failure_and_success_cases(void)
{
    room_graph_route_t route;
    TEST_ASSERT_FALSE(room_graph_find_route(1, 2, NULL));
    TEST_ASSERT_FALSE(room_graph_find_route(1, 2, &route));

    build_branch_fixture();
    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());

    TEST_ASSERT_TRUE(room_graph_find_route(10, 10, &route));
    TEST_ASSERT_TRUE(route.reachable);
    TEST_ASSERT_EQUAL_INT(1, route.count);
    TEST_ASSERT_EQUAL_INT(-1, route.steps[0].connector_id);

    TEST_ASSERT_FALSE(room_graph_find_route(10, 999, &route));

    TEST_ASSERT_TRUE(room_graph_find_route(10, 40, &route));
    TEST_ASSERT_TRUE(route.reachable);
    TEST_ASSERT_EQUAL_INT(3, route.count);
    TEST_ASSERT_EQUAL_INT(10, route.steps[0].room_id);
    TEST_ASSERT_EQUAL_INT(20, route.steps[1].room_id);
    TEST_ASSERT_EQUAL_INT(0, route.steps[1].connector_id);
    TEST_ASSERT_EQUAL_INT(40, route.steps[2].room_id);
    TEST_ASSERT_EQUAL_INT(2, route.steps[2].connector_id);
}

void test_find_route_unreachable_leaves_route_unreachable(void)
{
    room_graph_stub_world_mut();
    room_graph_stub_add_room(1, 0, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_room(2, 2, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_room(3, 4, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_door(1, 2);
    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());

    room_graph_route_t route;
    TEST_ASSERT_FALSE(room_graph_find_route(1, 3, &route));
    TEST_ASSERT_FALSE(route.reachable);
    TEST_ASSERT_EQUAL_INT(0, route.count);
}

void test_find_route_weighted_core_cases(void)
{
    room_graph_route_t route;
    float costs[8] = {0};
    TEST_ASSERT_FALSE(room_graph_find_route_weighted(1, 2, weighted_cost, costs, NULL));
    TEST_ASSERT_FALSE(room_graph_find_route_weighted(1, 2, NULL, costs, &route));
    TEST_ASSERT_FALSE(room_graph_find_route_weighted(1, 2, weighted_cost, costs, &route));

    room_graph_stub_world_mut();
    room_graph_stub_add_room(1, 0, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_room(2, 2, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_room(3, 4, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_room(4, 6, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_door(1, 2); /* 0 */
    room_graph_stub_add_door(2, 4); /* 1 */
    room_graph_stub_add_door(1, 3); /* 2 */
    room_graph_stub_add_door(3, 4); /* 3 */
    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());

    TEST_ASSERT_TRUE(room_graph_find_route_weighted(1, 1, weighted_cost, costs, &route));
    TEST_ASSERT_EQUAL_INT(1, route.count);
    TEST_ASSERT_EQUAL_INT(-1, route.steps[0].connector_id);

    costs[0] = 5.0f;
    costs[1] = 5.0f;
    costs[2] = 0.0f;
    costs[3] = 0.0f;
    TEST_ASSERT_TRUE(room_graph_find_route_weighted(1, 4, weighted_cost, costs, &route));
    TEST_ASSERT_EQUAL_INT(3, route.count);
    TEST_ASSERT_EQUAL_INT(3, route.steps[1].room_id);
    TEST_ASSERT_EQUAL_INT(2, route.steps[1].connector_id);
}

void test_find_route_weighted_blocks_by_cost_and_nonfinite(void)
{
    room_graph_stub_world_mut();
    room_graph_stub_add_room(1, 0, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_room(2, 2, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_door(1, 2); /* 0 */
    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());

    room_graph_route_t route;
    float costs[4] = {INFINITY, 0, 0, 0};
    TEST_ASSERT_FALSE(room_graph_find_route_weighted(1, 2, weighted_cost, costs, &route));
    TEST_ASSERT_FALSE(route.reachable);
    TEST_ASSERT_EQUAL_INT(0, route.count);

    costs[0] = -1.0f;
    TEST_ASSERT_FALSE(room_graph_find_route_weighted(1, 2, weighted_cost, costs, &route));

    costs[0] = NAN;
    TEST_ASSERT_FALSE(room_graph_find_route_weighted(1, 2, weighted_cost, costs, &route));
}

void test_find_nearest_room_matching_and_dead_end(void)
{
    int out_room = 123;
    int out_dist = 456;
    TEST_ASSERT_FALSE(room_graph_find_nearest_room_matching(1, room_id_is_40, NULL, &out_room, &out_dist));
    TEST_ASSERT_EQUAL_INT(-1, out_room);
    TEST_ASSERT_EQUAL_INT(-1, out_dist);

    build_branch_fixture();
    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());

    TEST_ASSERT_FALSE(room_graph_find_nearest_room_matching(10, NULL, NULL, &out_room, &out_dist));
    TEST_ASSERT_TRUE(room_graph_find_nearest_room_matching(10, room_id_is_40, NULL, &out_room, &out_dist));
    TEST_ASSERT_EQUAL_INT(40, out_room);
    TEST_ASSERT_EQUAL_INT(2, out_dist);
}

void test_find_nearest_room_matching_returns_false_when_no_match_exists(void)
{
    build_branch_fixture();
    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());

    int out_room = 7;
    int out_dist = 9;
    TEST_ASSERT_FALSE(room_graph_find_nearest_room_matching(10, never_match, NULL, &out_room, &out_dist));
    TEST_ASSERT_EQUAL_INT(-1, out_room);
    TEST_ASSERT_EQUAL_INT(-1, out_dist);
}

void test_find_nearest_dead_end_metadata_and_degree_fallback(void)
{
    room_graph_stub_world_mut();
    room_graph_stub_add_room(1, 0, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_room(2, 2, 0, 1, 1, AREA_ROOM_TYPE_DEADEND);
    room_graph_stub_add_room(3, 4, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_room(4, 6, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_door(1, 2);
    room_graph_stub_add_door(2, 3);
    room_graph_stub_add_door(1, 4);
    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());

    int room_id = -1;
    int dist = -1;
    TEST_ASSERT_TRUE(room_graph_find_nearest_dead_end_room(1, &room_id, &dist));
    TEST_ASSERT_EQUAL_INT(2, room_id);
    TEST_ASSERT_EQUAL_INT(1, dist);

    world_areas_t* world = room_graph_stub_world_mut();
    for (int i = 0; i < world->room_count; ++i) {
        world->rooms[i].meta.type = AREA_ROOM_TYPE_UNKNOWN;
    }
    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());
    TEST_ASSERT_TRUE(room_graph_find_nearest_dead_end_room(1, &room_id, &dist));
    TEST_ASSERT_EQUAL_INT(4, room_id);
    TEST_ASSERT_EQUAL_INT(1, dist);
}

void test_node_iteration_helpers_validate_bounds_and_outputs(void)
{
    room_graph_stub_world_mut();
    room_graph_stub_add_room(1, 0, 0, 2, 2, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_room(2, 2, 0, 2, 2, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_door(1, 2);
    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());

    int room = 77;
    float cx = -1.0f;
    float cy = -1.0f;
    room_graph_node_info(-1, &room, &cx, &cy);
    TEST_ASSERT_EQUAL_INT(77, room);

    room_graph_node_info(0, &room, &cx, &cy);
    TEST_ASSERT_EQUAL_INT(1, room);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, cx);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, cy);

    TEST_ASSERT_EQUAL_INT(0, room_graph_node_edge_count(-1));
    TEST_ASSERT_EQUAL_INT(1, room_graph_node_edge_count(0));

    int nbr = 123;
    int conn = 456;
    float ncx = -4.0f;
    float ncy = -4.0f;
    room_graph_node_edge(-1, 0, &nbr, &conn, &ncx, &ncy);
    TEST_ASSERT_EQUAL_INT(123, nbr);

    room_graph_node_edge(0, 0, &nbr, &conn, &ncx, &ncy);
    TEST_ASSERT_EQUAL_INT(2, nbr);
    TEST_ASSERT_EQUAL_INT(0, conn);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 3.0f, ncx);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, ncy);
}
