#include "unity.h"

#include <string.h>

#include "engine/ecs/ecs.h"
#include "engine/debug/debug_str/debug_str_registry.h"
#include "game/ecs/ecs_game.h"
#include "debug_str_stubs.h"

void debug_str_register_role(void);
void debug_str_register_recycle_bin(void);
void debug_str_register_conveyor(void);
void debug_str_register_conveyor_rider(void);
void debug_str_register_grav_gun(void);
void debug_str_register_gun_charger(void);
void debug_str_register_liftable(void);
void debug_str_register_door(void);
void debug_str_register_ai_sight(void);
void debug_str_register_ai_hearing(void);
void debug_str_register_ai_patrol(void);
void debug_str_register_ai_facts(void);
void debug_str_register_ai_task(void);
void debug_str_register_perception_inbox(void);

static const ecs_entity_t k_entity = { .idx = 12, .gen = 1 };

void test_debug_str_game_constants_and_guards(void)
{
    char out[64] = {0};
    char short_player[5];
    char short_recycle[8];

    debug_str_stub_reset();
    debug_str_register_role();
    debug_str_register_recycle_bin();

    cmp_role[k_entity.idx].role = ROLE_PLAYER;
    TEST_ASSERT_TRUE_MESSAGE(debug_str_component(CMP_ROLE, k_entity, out, sizeof(out)), "player full");
    TEST_ASSERT_EQUAL_STRING("ROLE(PLAYER)", out);
    TEST_ASSERT_FALSE(debug_str_component(CMP_ROLE, k_entity, NULL, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_ROLE, k_entity, out, 0));

    memset(short_player, 'X', sizeof(short_player));
    TEST_ASSERT_TRUE_MESSAGE(debug_str_component(CMP_ROLE, k_entity, short_player, sizeof(short_player)), "player short");
    TEST_ASSERT_EQUAL_CHAR('\0', short_player[sizeof(short_player) - 1]);
    TEST_ASSERT_TRUE(strlen(short_player) < strlen("ROLE(PLAYER)"));

    TEST_ASSERT_TRUE_MESSAGE(debug_str_component(CMP_RECYCLE_BIN, k_entity, out, sizeof(out)), "recycle full");
    TEST_ASSERT_EQUAL_STRING("RECYCLE_BIN()", out);
    TEST_ASSERT_FALSE(debug_str_component(CMP_RECYCLE_BIN, k_entity, NULL, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_RECYCLE_BIN, k_entity, out, 0));

    memset(short_recycle, 'Y', sizeof(short_recycle));
    TEST_ASSERT_TRUE_MESSAGE(debug_str_component(CMP_RECYCLE_BIN, k_entity, short_recycle, sizeof(short_recycle)), "recycle short");
    TEST_ASSERT_EQUAL_CHAR('\0', short_recycle[sizeof(short_recycle) - 1]);
    TEST_ASSERT_TRUE(strlen(short_recycle) < strlen("RECYCLE_BIN()"));
}

void test_debug_str_game_motion_formatters(void)
{
    char out[96] = {0};
    char short_out[16];
    const ecs_entity_t e = { .idx = 3, .gen = 1 };

    debug_str_stub_reset();
    debug_str_register_conveyor();
    debug_str_register_conveyor_rider();

    cmp_conveyor[3].direction = DIR_SOUTHWEST;
    cmp_conveyor[3].speed = 1.25f;
    cmp_conveyor[3].block_player_input = true;
    TEST_ASSERT_TRUE_MESSAGE(debug_str_component(CMP_CONVEYOR, e, out, sizeof(out)), "conveyor full");
    TEST_ASSERT_EQUAL_STRING("CONVEYOR(dir=5, speed=1.25, block=1)", out);
    TEST_ASSERT_FALSE(debug_str_component(CMP_CONVEYOR, e, NULL, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_CONVEYOR, e, out, 0));

    memset(short_out, 'Z', sizeof(short_out));
    TEST_ASSERT_TRUE_MESSAGE(debug_str_component(CMP_CONVEYOR, e, short_out, sizeof(short_out)), "conveyor short");
    TEST_ASSERT_EQUAL_CHAR('\0', short_out[sizeof(short_out) - 1]);
    TEST_ASSERT_TRUE(strlen(short_out) < strlen("CONVEYOR(dir=5, speed=1.25, block=1)"));

    cmp_conveyor_rider[3].active_count = 4;
    cmp_conveyor_rider[3].block_player_input = false;
    cmp_conveyor_rider[3].vel_x = -2.5f;
    cmp_conveyor_rider[3].vel_y = 3.75f;
    TEST_ASSERT_TRUE_MESSAGE(debug_str_component(CMP_CONVEYOR_RIDER, e, out, sizeof(out)), "rider full");
    TEST_ASSERT_EQUAL_STRING("CONVEYOR_RIDER(active=4, block=0, vel=(-2.50,3.75))", out);
    TEST_ASSERT_FALSE(debug_str_component(CMP_CONVEYOR_RIDER, e, NULL, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_CONVEYOR_RIDER, e, out, 0));
}

void test_debug_str_game_grav_tools_formatters(void)
{
    char out[96] = {0};
    char short_out[18];
    const ecs_entity_t e = { .idx = 5, .gen = 1 };

    debug_str_stub_reset();
    debug_str_register_grav_gun();
    debug_str_register_gun_charger();

    cmp_grav_gun[5].held = true;
    cmp_grav_gun[5].holder = (ecs_entity_t){ .idx = 9, .gen = 2 };
    cmp_grav_gun[5].charge = 0.25f;
    cmp_grav_gun[5].max_charge = 1.0f;
    TEST_ASSERT_TRUE_MESSAGE(debug_str_component(CMP_GRAV_GUN, e, out, sizeof(out)), "grav full");
    TEST_ASSERT_EQUAL_STRING("GRAV_GUN(held=1, holder=9, charge=0.25/1.00)", out);
    TEST_ASSERT_FALSE(debug_str_component(CMP_GRAV_GUN, e, NULL, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_GRAV_GUN, e, out, 0));

    memset(short_out, 'Q', sizeof(short_out));
    TEST_ASSERT_TRUE_MESSAGE(debug_str_component(CMP_GRAV_GUN, e, short_out, sizeof(short_out)), "grav short");
    TEST_ASSERT_EQUAL_CHAR('\0', short_out[sizeof(short_out) - 1]);
    TEST_ASSERT_TRUE(strlen(short_out) < strlen("GRAV_GUN(held=1, holder=9, charge=0.25/1.00)"));

    cmp_gun_charger[5].stored_gun = (ecs_entity_t){ .idx = 11, .gen = 3 };
    cmp_gun_charger[5].flash_timer = 4.5f;
    TEST_ASSERT_TRUE_MESSAGE(debug_str_component(CMP_GUN_CHARGER, e, out, sizeof(out)), "charger full");
    TEST_ASSERT_EQUAL_STRING("GUN_CHARGER(stored=11, flash=4.50)", out);
    TEST_ASSERT_FALSE(debug_str_component(CMP_GUN_CHARGER, e, NULL, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_GUN_CHARGER, e, out, 0));
}

void test_debug_str_game_liftable_and_door_formatters(void)
{
    char out[128] = {0};
    char short_out[20];
    const ecs_entity_t e = { .idx = 7, .gen = 1 };

    debug_str_stub_reset();
    debug_str_register_liftable();
    debug_str_register_door();

    cmp_liftable[7].state = GRAV_GUN_STATE_FREE;
    cmp_liftable[7].holder = (ecs_entity_t){ .idx = 44, .gen = 1 };
    cmp_liftable[7].just_dropped = true;
    TEST_ASSERT_TRUE_MESSAGE(debug_str_component(CMP_LIFTABLE, e, out, sizeof(out)), "liftable free full");
    TEST_ASSERT_EQUAL_STRING("LIFTABLE(state=FREE, holder=44, drop=1)", out);

    cmp_liftable[7].state = GRAV_GUN_STATE_HELD;
    cmp_liftable[7].holder = (ecs_entity_t){ .idx = 8, .gen = 1 };
    cmp_liftable[7].just_dropped = false;
    TEST_ASSERT_TRUE_MESSAGE(debug_str_component(CMP_LIFTABLE, e, out, sizeof(out)), "liftable held full");
    TEST_ASSERT_EQUAL_STRING("LIFTABLE(state=HELD, holder=8, drop=0)", out);

    memset(short_out, 'L', sizeof(short_out));
    TEST_ASSERT_TRUE_MESSAGE(debug_str_component(CMP_LIFTABLE, e, short_out, sizeof(short_out)), "liftable short");
    TEST_ASSERT_EQUAL_CHAR('\0', short_out[sizeof(short_out) - 1]);
    TEST_ASSERT_TRUE(strlen(short_out) < strlen("LIFTABLE(state=HELD, holder=8, drop=0)"));

    cmp_door[7].state = DOOR_OPENING;
    cmp_door[7].prox_radius = 5.5f;
    cmp_door[7].tile_count = 3;
    cmp_door[7].intent_open = true;
    cmp_door[7].locked = false;
    TEST_ASSERT_TRUE_MESSAGE(debug_str_component(CMP_DOOR, e, out, sizeof(out)), "door opening");
    TEST_ASSERT_EQUAL_STRING("DOOR(state=OPENING, prox=5.5, tiles=3, intent=1, locked=0)", out);

    cmp_door[7].state = 99;
    cmp_door[7].prox_radius = 2.0f;
    cmp_door[7].tile_count = 1;
    cmp_door[7].intent_open = false;
    cmp_door[7].locked = true;
    TEST_ASSERT_TRUE_MESSAGE(debug_str_component(CMP_DOOR, e, out, sizeof(out)), "door unknown");
    TEST_ASSERT_EQUAL_STRING("DOOR(state=?, prox=2.0, tiles=1, intent=0, locked=1)", out);
    TEST_ASSERT_FALSE(debug_str_component(CMP_DOOR, e, NULL, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_DOOR, e, out, 0));
}

void test_debug_str_game_formatters_return_false_for_invalid_entity(void)
{
    char out[96] = {0};
    const ecs_entity_t e = { .idx = 4, .gen = 1 };

    debug_str_stub_reset();
    debug_str_register_conveyor();
    debug_str_register_conveyor_rider();
    debug_str_register_grav_gun();
    debug_str_register_gun_charger();
    debug_str_register_liftable();
    debug_str_register_door();
    debug_str_stub_set_ent_index_result(-1);

    TEST_ASSERT_FALSE(debug_str_component(CMP_CONVEYOR, e, out, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_CONVEYOR_RIDER, e, out, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_GRAV_GUN, e, out, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_GUN_CHARGER, e, out, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_LIFTABLE, e, out, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_DOOR, e, out, sizeof(out)));
}

void test_debug_str_game_ai_sight_hearing_patrol_formatters(void)
{
    char out[160] = {0};
    char short_out[20];
    const ecs_entity_t e = { .idx = 2, .gen = 1 };

    debug_str_stub_reset();
    debug_str_register_ai_sight();
    debug_str_register_ai_hearing();
    debug_str_register_ai_patrol();

    cmp_ai_sight[2].sight_range = 8.5f;
    cmp_ai_sight[2].sight_fov_deg = 115.0f;
    cmp_ai_sight[2].room_chase = true;
    cmp_ai_sight[2].sight_grace_timer = 0.35f;
    cmp_ai_sight[2].target_mask = (ComponentMask)CMP_MASK(CMP_ROLE);
    TEST_ASSERT_TRUE(debug_str_component(CMP_AI_SIGHT, e, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("AI_SIGHT(range=8.5, fov=115.0, room_chase=1, grace=0.35, mask=0x0000000000000080)", out);
    TEST_ASSERT_FALSE(debug_str_component(CMP_AI_SIGHT, e, NULL, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_AI_SIGHT, e, out, 0));

    memset(short_out, 'S', sizeof(short_out));
    TEST_ASSERT_TRUE(debug_str_component(CMP_AI_SIGHT, e, short_out, sizeof(short_out)));
    TEST_ASSERT_EQUAL_CHAR('\0', short_out[sizeof(short_out) - 1]);
    TEST_ASSERT_TRUE(strlen(short_out) < strlen("AI_SIGHT(range=8.5, fov=115.0, room_chase=1, grace=0.35, mask=0x0000000000000080)"));

    cmp_ai_hearing[2].hearing_range = 11.0f;
    cmp_ai_hearing[2].hear_doors = false;
    cmp_ai_hearing[2].hear_doors_radius = 4.5f;
    TEST_ASSERT_TRUE(debug_str_component(CMP_AI_HEARING, e, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("AI_HEARING(range=11.0, hear_doors=0, door_radius=4.5, door_sources=0x0)", out);
    TEST_ASSERT_FALSE(debug_str_component(CMP_AI_HEARING, e, NULL, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_AI_HEARING, e, out, 0));

    cmp_ai_patrol[2].patrol_hops = 6;
    cmp_ai_patrol[2].patrol_pause_min_sec = 1.0f;
    cmp_ai_patrol[2].patrol_pause_max_sec = 2.5f;
    TEST_ASSERT_TRUE(debug_str_component(CMP_AI_PATROL, e, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("AI_PATROL(hops=6, pause=[1.0, 2.5])", out);
    TEST_ASSERT_FALSE(debug_str_component(CMP_AI_PATROL, e, NULL, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_AI_PATROL, e, out, 0));
}

void test_debug_str_game_ai_facts_task_and_inbox_formatters(void)
{
    char out[256] = {0};
    char short_out[18];
    const ecs_entity_t e = { .idx = 6, .gen = 1 };

    debug_str_stub_reset();
    debug_str_register_ai_facts();
    debug_str_register_ai_task();
    debug_str_register_perception_inbox();

    cmp_ai_facts[6].sight.visible_now = true;
    cmp_ai_facts[6].sight.visible_target_loc = location_point_room_only(4);
    cmp_ai_facts[6].sight.last_seen_loc = location_point_room_only(1);
    cmp_ai_facts[6].sight.time_since_last_seen_sec = 0.5f;
    cmp_ai_facts[6].hearing.heard_now = false;
    cmp_ai_facts[6].hearing.heard_loc = location_point_room_only(2);
    cmp_ai_facts[6].hearing.last_heard_loc = location_point_room_only(5);
    cmp_ai_facts[6].hearing.time_since_last_heard_sec = 1.2f;
    cmp_ai_facts[6].report.reported_now = true;
    cmp_ai_facts[6].report.report_loc = location_point_room_only(7);
    cmp_ai_facts[6].report.last_report_loc = location_point_room_only(3);
    cmp_ai_facts[6].report.time_since_last_report_sec = 2.8f;
    TEST_ASSERT_TRUE(debug_str_component(CMP_AI_FACTS, e, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("AI_FACTS(sight[now=1 tgt=4 last=1 t=0.5], hear[now=0 cur=2 last=5 t=1.2], report[now=1 cur=7 last=3 t=2.8])", out);
    TEST_ASSERT_FALSE(debug_str_component(CMP_AI_FACTS, e, NULL, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_AI_FACTS, e, out, 0));

    cmp_ai_task[6].type = AI_TASK_DRONE_SPOT;
    TEST_ASSERT_TRUE(debug_str_component(CMP_AI_TASK, e, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("AI_TASK(type=DRONE_SPOT)", out);
    TEST_ASSERT_FALSE(debug_str_component(CMP_AI_TASK, e, NULL, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_AI_TASK, e, out, 0));

    cmp_perception_inbox[6].count = 3;
    cmp_perception_inbox[6].dropped = 1;
    cmp_perception_inbox[6].has_last_pushed_event = true;
    cmp_perception_inbox[6].last_pushed_event.type = PERCEPT_EVENT_SIGHT_TARGET_SEEN;
    TEST_ASSERT_TRUE(debug_str_component(CMP_PERCEPTION_INBOX, e, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("PERCEPTION_INBOX(count=3/32, dropped=1, last=SIGHT_SEEN)", out);
    TEST_ASSERT_FALSE(debug_str_component(CMP_PERCEPTION_INBOX, e, NULL, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_PERCEPTION_INBOX, e, out, 0));

    memset(short_out, 'P', sizeof(short_out));
    TEST_ASSERT_TRUE(debug_str_component(CMP_PERCEPTION_INBOX, e, short_out, sizeof(short_out)));
    TEST_ASSERT_EQUAL_CHAR('\0', short_out[sizeof(short_out) - 1]);
    TEST_ASSERT_TRUE(strlen(short_out) < strlen("PERCEPTION_INBOX(count=3/32, dropped=1, last=SIGHT_SEEN)"));
}

void test_debug_str_game_new_ai_formatters_return_false_for_invalid_entity(void)
{
    char out[128] = {0};
    const ecs_entity_t e = { .idx = 6, .gen = 1 };

    debug_str_stub_reset();
    debug_str_register_ai_sight();
    debug_str_register_ai_hearing();
    debug_str_register_ai_patrol();
    debug_str_register_ai_facts();
    debug_str_register_ai_task();
    debug_str_register_perception_inbox();
    debug_str_stub_set_ent_index_result(-1);

    TEST_ASSERT_FALSE(debug_str_component(CMP_AI_SIGHT, e, out, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_AI_HEARING, e, out, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_AI_PATROL, e, out, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_AI_FACTS, e, out, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_AI_TASK, e, out, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_PERCEPTION_INBOX, e, out, sizeof(out)));
}
