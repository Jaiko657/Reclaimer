#include "unity.h"

#include "engine/ecs/ecs.h"
#include "engine/ecs/core/ecs_core.h"
#include "game/ecs/ecs_game.h"
#include "game/ecs/ecs_components_game_register_all.h"
#include "game/prefab/pf_components_game.h"
#include "game/services/navigation/location_point.h"

static prefab_component_t make_comp(const char* type_name, prefab_kv_t* props, size_t prop_count)
{
    return (prefab_component_t){
        .id = ECS_MAX_COMPONENTS,
        .type_name = (char*)type_name,
        .props = props,
        .prop_count = prop_count,
        .override_after_spawn = false,
    };
}

void setUp(void)
{
    ecs_init();
    ecs_components_game_register_all();
}

void tearDown(void)
{
    ecs_shutdown();
}

static void assert_tag_ops_applies(const pf_component_ops_t* ops, ComponentMask bit)
{
    prefab_component_t comp = make_comp("X", NULL, 0);
    TEST_ASSERT_TRUE(ops->build(&comp, NULL, NULL));
    ecs_entity_t e = ecs_create();
    ops->apply(e, NULL);
    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE(idx >= 0);
    TEST_ASSERT_TRUE((ecs_mask[idx] & bit) != 0);
}

void test_prefab_cmp_game_misc_tag_components_apply_mask_bits(void)
{
    {
        typedef struct {
            role_t role;
            const char* base_name;
        } test_role_cfg_t;
        const pf_component_ops_t* role_ops = pf_component_role_ops();
        prefab_kv_t props[] = {{.name = "role", .value = "player"}};
        prefab_component_t comp = make_comp("ROLE", props, 1);
        test_role_cfg_t cfg = {0};
        TEST_ASSERT_TRUE(role_ops->build(&comp, NULL, &cfg));
        ecs_entity_t e = ecs_create();
        role_ops->apply(e, &cfg);
        int idx = ent_index_checked(e);
        TEST_ASSERT_TRUE((ecs_mask[idx] & CMP_MASK(CMP_ROLE)) != 0);
        TEST_ASSERT_EQUAL_INT(ROLE_PLAYER, cmp_role[idx].role);
    }
    assert_tag_ops_applies(pf_component_opens_door_ops(), CMP_MASK(CMP_OPENS_DOOR));
    assert_tag_ops_applies(pf_component_gun_charger_ops(), CMP_MASK(CMP_GUN_CHARGER));
    assert_tag_ops_applies(pf_component_unpacker_ops(), CMP_MASK(CMP_UNPACKER));
    assert_tag_ops_applies(pf_component_tardas_ops(), CMP_MASK(CMP_TARDAS));
    assert_tag_ops_applies(pf_component_mech_action_ops(), CMP_MASK(CMP_MECH_ACTION));
    assert_tag_ops_applies(pf_component_ai_facts_ops(), CMP_MASK(CMP_AI_FACTS));
    assert_tag_ops_applies(pf_component_perception_inbox_ops(), CMP_MASK(CMP_PERCEPTION_INBOX));
    assert_tag_ops_applies(pf_component_nav_intent_ops(), CMP_MASK(CMP_NAV_INTENT));
}

void test_prefab_cmp_game_misc_nav_plan_build_defaults_true(void)
{
    prefab_component_t comp = make_comp("NAV_PLAN", NULL, 0);
    const pf_component_ops_t* ops = pf_component_nav_plan_ops();
    bool data = false;
    TEST_ASSERT_TRUE(ops->build(&comp, NULL, &data));
    TEST_ASSERT_TRUE(data);
}

void test_prefab_cmp_game_misc_nav_plan_build_parses_two_phase(void)
{
    prefab_kv_t props[] = {{.name = "two_phase", .value = "0"}};
    prefab_component_t comp = make_comp("NAV_PLAN", props, 1);
    const pf_component_ops_t* ops = pf_component_nav_plan_ops();
    bool data = true;
    TEST_ASSERT_TRUE(ops->build(&comp, NULL, &data));
    TEST_ASSERT_FALSE(data);
}

void test_prefab_cmp_game_misc_nav_plan_apply_sets_component_data(void)
{
    const pf_component_ops_t* ops = pf_component_nav_plan_ops();
    ecs_entity_t e = ecs_create();
    bool two_phase = false;
    ops->apply(e, &two_phase);
    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE((ecs_mask[idx] & CMP_MASK(CMP_NAV_PLAN)) != 0);
    TEST_ASSERT_FALSE(cmp_nav_plan[idx].two_phase_door);
}

static perception_event_t make_noise_event(int room_hops, int src_idx, int src_gen)
{
    perception_event_t ev = {0};
    ev.sound_noise.type = PERCEPT_EVENT_SOUND_NOISE;
    ev.sound_noise.location = location_point_room(2, 10.0f, 20.0f);
    ev.sound_noise.room_hops = room_hops;
    ev.sound_noise.source_entity = (ecs_entity_t){ .idx = (uint32_t)src_idx, .gen = (uint32_t)src_gen };
    return ev;
}

static perception_event_t make_door_event(int connector_id)
{
    perception_event_t ev = {0};
    ev.sound_door.type = PERCEPT_EVENT_SOUND_DOOR;
    ev.sound_door.connector_id = connector_id;
    ev.sound_door.location = location_point_door(1, 2, 12.0f, 14.0f);
    return ev;
}

static perception_event_t make_sight_seen_event(int idx, int gen)
{
    perception_event_t ev = {0};
    ev.sight_seen.type = PERCEPT_EVENT_SIGHT_TARGET_SEEN;
    ev.sight_seen.subject = (ecs_entity_t){ .idx = (uint32_t)idx, .gen = (uint32_t)gen };
    ev.sight_seen.location = location_point_room(4, 30.0f, 5.0f);
    return ev;
}

static perception_event_t make_sight_lost_event(int idx, int gen)
{
    perception_event_t ev = {0};
    ev.sight_lost.type = PERCEPT_EVENT_SIGHT_TARGET_LOST;
    ev.sight_lost.subject = (ecs_entity_t){ .idx = (uint32_t)idx, .gen = (uint32_t)gen };
    ev.sight_lost.last_location = location_point_room(5, 40.0f, 8.0f);
    return ev;
}

static perception_event_t make_ally_report_event(int reporter_idx, int subject_idx)
{
    perception_event_t ev = {0};
    ev.ally_report.type = PERCEPT_EVENT_ALLY_REPORT;
    ev.ally_report.reporter = (ecs_entity_t){ .idx = (uint32_t)reporter_idx, .gen = 1u };
    ev.ally_report.subject = (ecs_entity_t){ .idx = (uint32_t)subject_idx, .gen = 1u };
    ev.ally_report.location = location_point_room(7, 77.0f, 17.0f);
    return ev;
}

void test_prefab_cmp_game_misc_perception_push_guard_branches(void)
{
    perception_event_t ev = make_noise_event(1, 1, 1);
    TEST_ASSERT_FALSE(cmp_perception_inbox_push(-1, &ev));
    TEST_ASSERT_FALSE(cmp_perception_inbox_push(ECS_MAX_ENTITIES, &ev));

    int idx = ent_index_checked(ecs_create());
    TEST_ASSERT_TRUE(idx >= 0);
    TEST_ASSERT_FALSE(cmp_perception_inbox_push(idx, &ev));

    cmp_add_perception_inbox(handle_from_index(idx));
    TEST_ASSERT_FALSE(cmp_perception_inbox_push(idx, NULL));

    perception_event_t none = {0};
    none.type = PERCEPT_EVENT_NONE;
    TEST_ASSERT_FALSE(cmp_perception_inbox_push(idx, &none));
}

void test_prefab_cmp_game_misc_perception_dedupes_each_event_type(void)
{
    int idx = ent_index_checked(ecs_create());
    TEST_ASSERT_TRUE(idx >= 0);
    cmp_add_perception_inbox(handle_from_index(idx));

    perception_event_t noise = make_noise_event(2, 11, 3);
    TEST_ASSERT_TRUE(cmp_perception_inbox_push(idx, &noise));
    TEST_ASSERT_FALSE(cmp_perception_inbox_push(idx, &noise));

    perception_event_t door = make_door_event(9);
    TEST_ASSERT_TRUE(cmp_perception_inbox_push(idx, &door));
    TEST_ASSERT_FALSE(cmp_perception_inbox_push(idx, &door));

    perception_event_t seen = make_sight_seen_event(4, 2);
    TEST_ASSERT_TRUE(cmp_perception_inbox_push(idx, &seen));
    TEST_ASSERT_FALSE(cmp_perception_inbox_push(idx, &seen));

    perception_event_t lost = make_sight_lost_event(4, 2);
    TEST_ASSERT_TRUE(cmp_perception_inbox_push(idx, &lost));
    TEST_ASSERT_FALSE(cmp_perception_inbox_push(idx, &lost));

    perception_event_t ally = make_ally_report_event(8, 12);
    TEST_ASSERT_TRUE(cmp_perception_inbox_push(idx, &ally));
    TEST_ASSERT_FALSE(cmp_perception_inbox_push(idx, &ally));
}

void test_prefab_cmp_game_misc_perception_overflow_drops_oldest_and_pop_advances(void)
{
    int idx = ent_index_checked(ecs_create());
    TEST_ASSERT_TRUE(idx >= 0);
    cmp_add_perception_inbox(handle_from_index(idx));

    for (int i = 0; i < PERCEPTION_INBOX_CAP + 3; ++i) {
        perception_event_t ev = make_noise_event(i, i + 10, 1);
        TEST_ASSERT_TRUE(cmp_perception_inbox_push(idx, &ev));
    }

    TEST_ASSERT_EQUAL_UINT16(PERCEPTION_INBOX_CAP, cmp_perception_inbox[idx].count);
    TEST_ASSERT_EQUAL_UINT16(3, cmp_perception_inbox[idx].dropped);

    perception_event_t out = {0};
    TEST_ASSERT_TRUE(cmp_perception_inbox_pop(idx, &out));
    TEST_ASSERT_EQUAL_INT(PERCEPT_EVENT_SOUND_NOISE, out.type);
    TEST_ASSERT_EQUAL_INT(3, out.sound_noise.room_hops);
}

void test_prefab_cmp_game_misc_perception_pop_guards_and_null_output(void)
{
    perception_event_t out = {0};
    TEST_ASSERT_FALSE(cmp_perception_inbox_pop(-1, &out));
    TEST_ASSERT_FALSE(cmp_perception_inbox_pop(ECS_MAX_ENTITIES, &out));

    int idx = ent_index_checked(ecs_create());
    TEST_ASSERT_TRUE(idx >= 0);
    TEST_ASSERT_FALSE(cmp_perception_inbox_pop(idx, &out));

    cmp_add_perception_inbox(handle_from_index(idx));
    TEST_ASSERT_FALSE(cmp_perception_inbox_pop(idx, &out));

    perception_event_t ev = make_door_event(33);
    TEST_ASSERT_TRUE(cmp_perception_inbox_push(idx, &ev));
    TEST_ASSERT_TRUE(cmp_perception_inbox_pop(idx, NULL));
    TEST_ASSERT_EQUAL_UINT16(0, cmp_perception_inbox[idx].count);
}
