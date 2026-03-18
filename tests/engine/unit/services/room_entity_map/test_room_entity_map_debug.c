#include "unity.h"

#include <string.h>

#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/ecs/core/ecs_engine_components.h"
#include "engine/services/room_entity_map/room_entity_map.h"
#include "room_entity_map_stubs.h"

void room_entity_map_rebuild(void);
void debug_command_register_room_entity_map(void);

static void reset_state(void)
{
    memset(ecs_mask, 0, sizeof(ecs_mask));
    memset(ecs_gen, 0, sizeof(ecs_gen));
    memset(cmp_pos, 0, sizeof(cmp_pos));
    CMP_POS = 0;
    room_entity_map_stub_reset_world();
    room_entity_map_stub_reset_debug_cmds();
    room_entity_map_init();
}

void test_room_entity_map_debug_registers_expected_command(void)
{
    reset_state();
    debug_command_register_room_entity_map();

    TEST_ASSERT_EQUAL_STRING("room_entity_map_log", room_entity_map_stub_get_last_registered_cmd());
    TEST_ASSERT_NOT_NULL(room_entity_map_stub_get_last_registered_run());
}

void test_room_entity_map_debug_reports_missing_world_areas(void)
{
    reset_state();
    debug_command_register_room_entity_map();
    room_entity_map_stub_clear_debug_log();

    room_entity_map_stub_get_last_registered_run()("");

    TEST_ASSERT_NOT_NULL(strstr(room_entity_map_stub_debug_log(), "world_areas not loaded"));
}

void test_room_entity_map_debug_logs_room_entities_and_empty_rooms(void)
{
    reset_state();
    room_entity_map_stub_set_ready(2);
    room_entity_map_stub_set_room_id(0, 3);
    room_entity_map_stub_set_room_id(1, 4);
    room_entity_map_stub_set_room_lookup(WORLD_AREAS_POINT_IN_ROOM, 3);

    ecs_gen[7] = 1;
    ecs_mask[7] = CMP_MASK(CMP_POS);
    cmp_pos[7].x = 2.0f;
    cmp_pos[7].y = 2.0f;
    room_entity_map_rebuild();

    debug_command_register_room_entity_map();
    room_entity_map_stub_clear_debug_log();
    room_entity_map_stub_get_last_registered_run()(NULL);

    TEST_ASSERT_NOT_NULL(strstr(room_entity_map_stub_debug_log(), "room 3: 7"));
    TEST_ASSERT_NOT_NULL(strstr(room_entity_map_stub_debug_log(), "room 4: (empty)"));
}
