#include "unity.h"

#include "engine/prefab/registry/pf_registry.h"
#include "engine/prefab/loading/pf_loading.h"
#include "pf_loading_stubs.h"
#include "game/ecs/ecs_game.h"

typedef struct {
    int marker;
} custom_component_t;

static int g_custom_build_calls = 0;
static int g_custom_apply_calls = 0;
static int g_custom_last_marker = 0;

static void ensure_engine_components_registered(void)
{
    static bool registered = false;
    if (!registered) {
        pf_register_engine_components();
        registered = true;
    }
}

static bool custom_component_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, void* out_component)
{
    (void)comp;
    (void)ovr;
    g_custom_build_calls++;
    custom_component_t* out = (custom_component_t*)out_component;
    out->marker = 1337;
    return true;
}

static void custom_component_apply(ecs_entity_t e, const void* component)
{
    (void)e;
    const custom_component_t* in = (const custom_component_t*)component;
    g_custom_apply_calls++;
    g_custom_last_marker = in ? in->marker : 0;
}

void setUp(void)
{
    pf_loading_stub_reset();
    g_custom_build_calls = 0;
    g_custom_apply_calls = 0;
    g_custom_last_marker = 0;
}

void tearDown(void)
{
}

void test_pf_registry_starts_empty(void)
{
    TEST_ASSERT_NULL(pf_register_get(CMP_POS));
    TEST_ASSERT_NULL(pf_register_get(CMP_COL));
    TEST_ASSERT_NULL(pf_register_get(CMP_SPR));
}

void test_pf_registry_can_register_custom_component_and_spawn_it(void)
{
    const ecs_component_t custom_id = (ecs_component_t)5;
    const pf_component_ops_t ops = {
        .id = custom_id,
        .component_size = sizeof(custom_component_t),
        .build = custom_component_build,
        .apply = custom_component_apply,
        .free = NULL,
        .override = NULL,
        .override_if_missing = false,
    };
    prefab_component_t comp = { .id = custom_id };
    prefab_t prefab = {
        .components = &comp,
        .component_count = 1,
    };

    TEST_ASSERT_TRUE(pf_register_set(&ops));
    TEST_ASSERT_NOT_NULL(pf_register_get(custom_id));

    ecs_entity_t e = pf_spawn_entity(&prefab, NULL);
    TEST_ASSERT_EQUAL_UINT32(0u, e.idx);
    TEST_ASSERT_EQUAL_INT(1, g_custom_build_calls);
    TEST_ASSERT_EQUAL_INT(1, g_custom_apply_calls);
    TEST_ASSERT_EQUAL_INT(1337, g_custom_last_marker);
}

void test_pf_registry_rejects_invalid_ops(void)
{
    const ecs_component_t custom_id = (ecs_component_t)6;
    const pf_component_ops_t valid_ops = {
        .id = custom_id,
        .component_size = sizeof(custom_component_t),
        .build = custom_component_build,
        .apply = custom_component_apply,
        .free = NULL,
        .override = NULL,
        .override_if_missing = false,
    };
    pf_component_ops_t bad = valid_ops;

    TEST_ASSERT_FALSE(pf_register_set(NULL));

    bad.id = (ecs_component_t)ECS_MAX_COMPONENTS;
    TEST_ASSERT_FALSE(pf_register_set(&bad));

    bad = valid_ops;
    bad.apply = NULL;
    TEST_ASSERT_FALSE(pf_register_set(&bad));
}

void test_pf_spawn_entity_adds_default_position(void)
{
    prefab_t prefab = {0};
    ecs_entity_t e = pf_spawn_entity(&prefab, NULL);

    TEST_ASSERT_EQUAL_UINT32(0u, e.idx);
    TEST_ASSERT_EQUAL_INT(0, g_cmp_add_position_calls);
}

void test_pf_spawn_entity_from_path_failure_returns_null(void)
{
    g_prefab_load_result = false;
    ecs_entity_t e = pf_spawn_entity_from_path("missing.ent", NULL);

    TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, e.idx);
}

void test_pf_spawn_from_map_resolves_relative_path(void)
{
    tiled_property_t props[1];
    props[0].name = "entityprefab";
    props[0].value = "foo.ent";
    props[0].type = NULL;

    tiled_object_t obj = {0};
    obj.property_count = 1;
    obj.properties = props;

    world_map_t map = {0};
    map.object_count = 1;
    map.objects = &obj;

    size_t spawned = pf_spawn_from_map(&map, "assets/maps/start.tmx");

    TEST_ASSERT_EQUAL_UINT32(1u, (uint32_t)spawned);
    TEST_ASSERT_EQUAL_INT(1, g_prefab_load_calls);
    TEST_ASSERT_EQUAL_STRING("assets/maps/foo.ent", g_prefab_load_path);
}

void test_pf_spawn_entity_applies_position_overrides(void)
{
    ensure_engine_components_registered();

    tiled_property_t props[2];
    props[0].name = "POS.x";
    props[0].value = "12.5";
    props[0].type = NULL;
    props[1].name = "POS.y";
    props[1].value = "34.0";
    props[1].type = NULL;

    tiled_object_t obj = {0};
    obj.x = 1.0f;
    obj.y = 2.0f;
    obj.property_count = 2;
    obj.properties = props;

    prefab_t prefab = {0};
    ecs_entity_t e = pf_spawn_entity(&prefab, &obj);

    TEST_ASSERT_EQUAL_UINT32(0u, e.idx);
    TEST_ASSERT_EQUAL_INT(1, g_cmp_add_position_calls);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 12.5f, cmp_pos[0].x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 34.0f, cmp_pos[0].y);
}

void test_pf_spawn_entity_overrides_collider_dimensions(void)
{
    ensure_engine_components_registered();

    prefab_component_t comp = {
        .id = CMP_COL,
        .override_after_spawn = true,
    };
    prefab_t prefab = {
        .components = &comp,
        .component_count = 1,
    };

    tiled_object_t obj = {0};
    obj.w = 10.0f;
    obj.h = 6.0f;

    pf_spawn_entity(&prefab, &obj);

    TEST_ASSERT_EQUAL_INT(1, g_cmp_add_size_calls);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 5.0f, g_cmp_add_size_last_hx);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 3.0f, g_cmp_add_size_last_hy);
}

void test_pf_spawn_entity_warns_on_missing_sprite_path(void)
{
    ensure_engine_components_registered();

    prefab_component_t comp = { .id = CMP_SPR };
    prefab_t prefab = {
        .components = &comp,
        .component_count = 1,
    };

    pf_spawn_entity(&prefab, NULL);

    TEST_ASSERT_EQUAL_INT(1, g_log_warn_calls);
}
