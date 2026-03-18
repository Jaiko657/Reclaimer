#include "unity.h"

#include "engine/services/room_graph/room_graph.h"
#include "room_graph_stubs.h"

#include <string.h>

void test_debug_command_register_room_graph_registers_three_commands(void)
{
    debug_command_register_room_graph();
    TEST_ASSERT_EQUAL_INT(3, room_graph_stub_registered_run_count());
    TEST_ASSERT_EQUAL_STRING("room_graph_log", room_graph_stub_registered_run_name(0));
    TEST_ASSERT_EQUAL_STRING("room_graph_route", room_graph_stub_registered_run_name(1));
    TEST_ASSERT_EQUAL_STRING("room_graph_ring", room_graph_stub_registered_run_name(2));
}

void test_run_room_graph_log_reports_not_built(void)
{
    debug_command_register_room_graph();
    TEST_ASSERT_TRUE(room_graph_stub_invoke_run("room_graph_log", ""));
    TEST_ASSERT_TRUE(strstr(room_graph_stub_reply_text(), "room_graph: not built") != NULL);
}

void test_run_room_graph_log_lists_rooms_and_neighbors(void)
{
    world_areas_t* world = room_graph_stub_world_mut();
    (void)world;
    room_graph_stub_add_room(1, 0, 0, 2, 2, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_room(2, 2, 0, 2, 2, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_room(3, 4, 0, 2, 2, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_door(1, 2);
    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());

    debug_command_register_room_graph();
    TEST_ASSERT_TRUE(room_graph_stub_invoke_run("room_graph_log", ""));

    TEST_ASSERT_TRUE(strstr(room_graph_stub_reply_text(), "room_graph: 3 rooms") != NULL);
    TEST_ASSERT_TRUE(strstr(room_graph_stub_reply_text(), "room 1 [door 0]") != NULL);
    TEST_ASSERT_TRUE(strstr(room_graph_stub_reply_text(), "(no neighbors)") != NULL);
}

void test_run_room_graph_route_usage_and_no_route_and_success(void)
{
    room_graph_stub_world_mut();
    room_graph_stub_add_room(1, 0, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_room(2, 2, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_room(3, 4, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_door(1, 2);
    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());

    debug_command_register_room_graph();

    TEST_ASSERT_TRUE(room_graph_stub_invoke_run("room_graph_route", "bad args"));
    TEST_ASSERT_TRUE(strstr(room_graph_stub_reply_text(), "usage: run room_graph_route <room_a> <room_b>") != NULL);

    room_graph_stub_clear_reply_text();
    TEST_ASSERT_TRUE(room_graph_stub_invoke_run("room_graph_route", "1 3"));
    TEST_ASSERT_TRUE(strstr(room_graph_stub_reply_text(), "no route from room 1 to room 3") != NULL);

    room_graph_stub_clear_reply_text();
    TEST_ASSERT_TRUE(room_graph_stub_invoke_run("room_graph_route", "1 2"));
    TEST_ASSERT_TRUE(strstr(room_graph_stub_reply_text(), "room_graph: route 1 -> 2") != NULL);
    TEST_ASSERT_TRUE(strstr(room_graph_stub_reply_text(), "(start)") != NULL);
    TEST_ASSERT_TRUE(strstr(room_graph_stub_reply_text(), "via door 0") != NULL);
}

void test_run_room_graph_ring_usage_failure_and_success(void)
{
    room_graph_stub_world_mut();
    room_graph_stub_add_room(1, 0, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_room(2, 2, 0, 1, 1, AREA_ROOM_TYPE_UNKNOWN);
    room_graph_stub_add_door(1, 2);
    TEST_ASSERT_TRUE(room_graph_rebuild_from_world_areas());

    debug_command_register_room_graph();

    TEST_ASSERT_TRUE(room_graph_stub_invoke_run("room_graph_ring", "bad args"));
    TEST_ASSERT_TRUE(strstr(room_graph_stub_reply_text(), "usage: run room_graph_ring <room_id> <k>") != NULL);

    room_graph_stub_clear_reply_text();
    TEST_ASSERT_TRUE(room_graph_stub_invoke_run("room_graph_ring", "9 1"));
    TEST_ASSERT_TRUE(strstr(room_graph_stub_reply_text(), "query failed for room 9") != NULL);

    room_graph_stub_clear_reply_text();
    TEST_ASSERT_TRUE(room_graph_stub_invoke_run("room_graph_ring", "1 1"));
    TEST_ASSERT_TRUE(strstr(room_graph_stub_reply_text(), "rooms within 1 hops of room 1") != NULL);
    TEST_ASSERT_TRUE(strstr(room_graph_stub_reply_text(), "room 2 (dist 1)") != NULL);
}
