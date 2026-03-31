#include "unity.h"

#include <stdbool.h>

#include "engine/ecs/ecs.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/prefab/loading/pf_post_spawn_jobs.h"
#include "game/ecs/ecs_game.h"
#include "game/prefab/pf_components_game.h"

void test_pf_jobs_set_behavior(bool enqueue_ok, bool run_eager);
void test_pf_jobs_reset(void);
bool test_pf_jobs_has_last(void);
pf_post_spawn_job_result_t test_pf_jobs_run_last(void);

void test_name_map_reset(void);
bool test_name_map_bind(const char* name, ecs_entity_t entity);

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

static void reset_deferred_state(void)
{
    test_pf_jobs_reset();
    test_pf_jobs_set_behavior(true, true);
    test_name_map_reset();
}

void test_prefab_cmp_game_deferred_unloader_build_and_link_success(void)
{
    reset_deferred_state();
    prefab_kv_t props[] = {{.name = "unpacker_name", .value = "u1"}};
    prefab_component_t comp = make_comp("UNLOADER", props, 1);
    pf_component_unloader_t out = {0};
    TEST_ASSERT_TRUE(pf_component_unloader_build(&comp, NULL, &out));

    ecs_entity_t unpacker = ecs_create();
    cmp_add_unpacker(unpacker);
    TEST_ASSERT_TRUE(test_name_map_bind("u1", unpacker));

    ecs_entity_t unloader = ecs_create();
    pf_component_unloader_ops()->apply(unloader, &out);
    int uidx = ent_index_checked(unloader);
    TEST_ASSERT_TRUE((ecs_mask[uidx] & CMP_MASK(CMP_UNLOADER)) != 0);
    TEST_ASSERT_EQUAL_UINT32(unpacker.idx, cmp_unloader[uidx].unpacker_handle.idx);
}

void test_prefab_cmp_game_deferred_unloader_queue_failure_destroys_entity(void)
{
    reset_deferred_state();
    test_pf_jobs_set_behavior(false, false);
    pf_component_unloader_t cfg = {.unpacker_name = "u1"};
    ecs_entity_t e = ecs_create();
    pf_component_unloader_ops()->apply(e, &cfg);
    TEST_ASSERT_FALSE(ecs_alive_handle(e));
}

void test_prefab_cmp_game_deferred_unloader_not_ready_then_ready(void)
{
    reset_deferred_state();
    test_pf_jobs_set_behavior(true, false);
    pf_component_unloader_t cfg = {.unpacker_name = "later_unpacker"};
    ecs_entity_t unloader = ecs_create();
    pf_component_unloader_ops()->apply(unloader, &cfg);
    TEST_ASSERT_TRUE(test_pf_jobs_has_last());
    TEST_ASSERT_EQUAL_INT(PF_POST_SPAWN_JOB_NOT_READY, test_pf_jobs_run_last());

    ecs_entity_t unpacker = ecs_create();
    cmp_add_unpacker(unpacker);
    TEST_ASSERT_TRUE(test_name_map_bind("later_unpacker", unpacker));
    TEST_ASSERT_EQUAL_INT(PF_POST_SPAWN_JOB_DONE, test_pf_jobs_run_last());
}

void test_prefab_cmp_game_deferred_security_node_build_requires_report_forwarding_entity(void)
{
    reset_deferred_state();
    prefab_component_t comp = make_comp("SECURITY_NODE", NULL, 0);
    pf_component_security_node_t out = {0};
    TEST_ASSERT_FALSE(pf_component_security_node_build(&comp, NULL, &out));
}

void test_prefab_cmp_game_deferred_security_node_build_success(void)
{
    reset_deferred_state();
    prefab_kv_t props[] = {{.name = "report_forwarding_entity", .value = "s1"}};
    prefab_component_t comp = make_comp("SECURITY_NODE", props, 1);
    pf_component_security_node_t out = {0};
    TEST_ASSERT_TRUE(pf_component_security_node_build(&comp, NULL, &out));
    TEST_ASSERT_EQUAL_STRING("s1", out.report_forwarding_entity_name);
}

void test_prefab_cmp_game_deferred_security_node_link_mask_failure(void)
{
    reset_deferred_state();
    test_pf_jobs_set_behavior(true, false);
    pf_component_security_node_t cfg = {.report_forwarding_entity_name = "securityA"};
    ecs_entity_t node = ecs_create();
    pf_component_security_node_ops()->apply(node, &cfg);

    ecs_entity_t security_system = ecs_create();
    cmp_add_perception_inbox(security_system);
    TEST_ASSERT_TRUE(test_name_map_bind("securityA", security_system));
    TEST_ASSERT_EQUAL_INT(PF_POST_SPAWN_JOB_FAILED, test_pf_jobs_run_last());
}

void test_prefab_cmp_game_deferred_security_node_link_success(void)
{
    reset_deferred_state();
    test_pf_jobs_set_behavior(true, false);
    pf_component_security_node_t cfg = {.report_forwarding_entity_name = "securityGood"};
    ecs_entity_t node = ecs_create();
    pf_component_security_node_ops()->apply(node, &cfg);

    ecs_entity_t security_system = ecs_create();
    cmp_add_security_system(security_system);
    cmp_add_perception_inbox(security_system);
    TEST_ASSERT_TRUE(test_name_map_bind("securityGood", security_system));
    TEST_ASSERT_EQUAL_INT(PF_POST_SPAWN_JOB_DONE, test_pf_jobs_run_last());

    int nidx = ent_index_checked(node);
    TEST_ASSERT_EQUAL_UINT32(security_system.idx, cmp_security_node[nidx].security_system_handle.idx);
}

void test_prefab_cmp_game_deferred_security_node_apply_missing_target_name_destroys_entity(void)
{
    reset_deferred_state();
    pf_component_security_node_t cfg = {.report_forwarding_entity_name = NULL};
    ecs_entity_t e = ecs_create();
    pf_component_security_node_ops()->apply(e, &cfg);
    TEST_ASSERT_FALSE(ecs_alive_handle(e));
}

void test_prefab_cmp_game_deferred_security_node_queue_failure_destroys_entity(void)
{
    reset_deferred_state();
    test_pf_jobs_set_behavior(false, false);
    pf_component_security_node_t cfg = {.report_forwarding_entity_name = "s1"};
    ecs_entity_t e = ecs_create();
    pf_component_security_node_ops()->apply(e, &cfg);
    TEST_ASSERT_FALSE(ecs_alive_handle(e));
}

/* Shadow of the real pf_component_ai_role_cfg_t (private to its TU). We only
   rely on the leading {role_t, const char*} layout; apply() ignores the
   rest. */
typedef struct {
    role_t   role;
    const char* base_name;
    char        _pad[64];
} test_pf_component_ai_role_cfg_t;

void test_prefab_cmp_game_deferred_ai_role_drone_missing_base_destroys_entity(void)
{
    reset_deferred_state();
    test_pf_component_ai_role_cfg_t cfg = {.role = ROLE_DRONE, .base_name = NULL};
    ecs_entity_t drone = ecs_create();
    pf_component_role_ops()->apply(drone, &cfg);
    TEST_ASSERT_FALSE(ecs_alive_handle(drone));
}

void test_prefab_cmp_game_deferred_ai_role_drone_queue_failure_destroys_entity(void)
{
    reset_deferred_state();
    test_pf_jobs_set_behavior(false, false);
    test_pf_component_ai_role_cfg_t cfg = {.role = ROLE_DRONE, .base_name = "base1"};
    ecs_entity_t drone = ecs_create();
    pf_component_role_ops()->apply(drone, &cfg);
    TEST_ASSERT_FALSE(ecs_alive_handle(drone));
}

void test_prefab_cmp_game_deferred_ai_role_drone_link_not_ready_then_success(void)
{
    reset_deferred_state();
    test_pf_jobs_set_behavior(true, false);
    test_pf_component_ai_role_cfg_t cfg = {.role = ROLE_DRONE, .base_name = "base_later"};
    ecs_entity_t drone = ecs_create();
    pf_component_role_ops()->apply(drone, &cfg);
    TEST_ASSERT_EQUAL_INT(PF_POST_SPAWN_JOB_NOT_READY, test_pf_jobs_run_last());

    ecs_entity_t base = ecs_create();
    cmp_add_security_node(base);
    cmp_add_position(base, 1.0f, 2.0f);
    cmp_add_perception_inbox(base);
    TEST_ASSERT_TRUE(test_name_map_bind("base_later", base));
    TEST_ASSERT_EQUAL_INT(PF_POST_SPAWN_JOB_DONE, test_pf_jobs_run_last());

    int didx = ent_index_checked(drone);
    TEST_ASSERT_EQUAL_UINT32(base.idx, cmp_role[didx].transient.drone.base.idx);
}
