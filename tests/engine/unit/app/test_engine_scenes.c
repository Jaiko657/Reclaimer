#include "unity.h"

#include <stdio.h>
#include <string.h>

#include "engine/app/engine_phases/engine_phase.h"
#include "engine/app/engine_scenes/engine_scenes.h"
#include "engine/ecs/ecs_engine.h"
#include "engine_stubs.h"

static int g_unload_phase_calls = 0;
static int g_did_load_phase_calls = 0;

static void capture_unload_phase(engine_phase_t phase, void* data)
{
    (void)data;
    TEST_ASSERT_EQUAL_INT(ENGINE_PHASE_SCENE_WILL_UNLOAD, phase);
    g_unload_phase_calls++;
}

static void capture_did_load_phase(engine_phase_t phase, void* data)
{
    (void)data;
    TEST_ASSERT_EQUAL_INT(ENGINE_PHASE_SCENE_DID_LOAD, phase);
    g_did_load_phase_calls++;
}

static ecs_entity_t stub_make_entity(int idx)
{
    ecs_gen[idx] = 1u;
    return (ecs_entity_t){ .idx = (uint32_t)idx, .gen = 1u };
}

static void scene_test_reset(void)
{
    engine_stub_reset();
    engine_phase_shutdown();
    engine_phase_init();
    engine_scenes_set_current_path("");
    g_unload_phase_calls = 0;
    g_did_load_phase_calls = 0;
}

void test_engine_scenes_transition_options_init_sets_default_replace(void)
{
    scene_test_reset();
    engine_scenes_set_current_path(NULL);
    scene_transition_options_t opts = {
        .default_kind = SCENE_TRANSITION_PRESERVE,
        .rule_count = 7,
    };

    engine_scenes_transition_options_init(&opts);

    TEST_ASSERT_EQUAL_INT(SCENE_TRANSITION_REPLACE, opts.default_kind);
    TEST_ASSERT_EQUAL_INT(0, opts.rule_count);
}

void test_engine_scenes_transition_options_add_accepts_and_rejects_invalid_inputs(void)
{
    scene_test_reset();
    engine_scenes_set_current_path(NULL);
    scene_transition_options_t opts = {0};

    TEST_ASSERT_FALSE(engine_scenes_transition_options_add(NULL, "player", SCENE_TRANSITION_PRESERVE));
    TEST_ASSERT_FALSE(engine_scenes_transition_options_add(&opts, NULL, SCENE_TRANSITION_PRESERVE));
    TEST_ASSERT_FALSE(engine_scenes_transition_options_add(&opts, "", SCENE_TRANSITION_PRESERVE));

    TEST_ASSERT_TRUE(engine_scenes_transition_options_add(&opts, "player", SCENE_TRANSITION_PRESERVE));
    TEST_ASSERT_EQUAL_INT(1, opts.rule_count);
    TEST_ASSERT_EQUAL_STRING("player", opts.rules[0].entity_name);
    TEST_ASSERT_EQUAL_INT(SCENE_TRANSITION_PRESERVE, opts.rules[0].kind);
}

void test_engine_scenes_transition_options_add_rejects_overflow(void)
{
    scene_test_reset();
    engine_scenes_set_current_path(NULL);
    scene_transition_options_t opts = {0};
    char name_buf[32];

    for (int i = 0; i < ENGINE_SCENES_MAX_RULES; ++i) {
        snprintf(name_buf, sizeof(name_buf), "entity_%d", i);
        TEST_ASSERT_TRUE(engine_scenes_transition_options_add(&opts, name_buf, SCENE_TRANSITION_REPLACE));
    }

    TEST_ASSERT_EQUAL_INT(ENGINE_SCENES_MAX_RULES, opts.rule_count);
    TEST_ASSERT_FALSE(engine_scenes_transition_options_add(&opts, "overflow", SCENE_TRANSITION_REPLACE));
}

void test_engine_scenes_err_str_covers_known_codes(void)
{
    scene_test_reset();
    engine_scenes_set_current_path(NULL);
    TEST_ASSERT_EQUAL_STRING("none", engine_scenes_err_str(SCENE_LOAD_ERR_NONE));
    TEST_ASSERT_EQUAL_STRING("bad_args", engine_scenes_err_str(SCENE_LOAD_ERR_BAD_ARGS));
    TEST_ASSERT_EQUAL_STRING("too_many_rules", engine_scenes_err_str(SCENE_LOAD_ERR_TOO_MANY_RULES));
    TEST_ASSERT_EQUAL_STRING("duplicate_rule_name", engine_scenes_err_str(SCENE_LOAD_ERR_DUPLICATE_RULE_NAME));
    TEST_ASSERT_EQUAL_STRING("world_load_failed", engine_scenes_err_str(SCENE_LOAD_ERR_WORLD_LOAD_FAILED));
    TEST_ASSERT_EQUAL_STRING("spawn_failed", engine_scenes_err_str(SCENE_LOAD_ERR_SPAWN_FAILED));
    TEST_ASSERT_EQUAL_STRING("revert_failed", engine_scenes_err_str(SCENE_LOAD_ERR_REVERT_FAILED));
    TEST_ASSERT_EQUAL_STRING("name_rebind_failed", engine_scenes_err_str(SCENE_LOAD_ERR_NAME_REBIND_FAILED));
}

void test_engine_scenes_current_path_round_trips(void)
{
    scene_test_reset();
    engine_scenes_set_current_path(NULL);
    engine_scenes_set_current_path("maps/scene_a.tmx");
    TEST_ASSERT_EQUAL_STRING("maps/scene_a.tmx", engine_scenes_get_current_path());
}

void test_engine_scenes_transition_to_rejects_bad_tmx_path(void)
{
    scene_test_reset();
    TEST_ASSERT_EQUAL_INT(SCENE_LOAD_ERR_BAD_ARGS, engine_scenes_transition_to(NULL, NULL));
    TEST_ASSERT_EQUAL_INT(SCENE_LOAD_ERR_BAD_ARGS, engine_scenes_transition_to("", NULL));
}

void test_engine_scenes_transition_to_rejects_duplicate_rule_names(void)
{
    scene_test_reset();
    scene_transition_options_t opts = {0};
    opts.default_kind = SCENE_TRANSITION_REPLACE;
    opts.rule_count = 2;
    opts.rules[0] = (scene_transition_rule_t){ .entity_name = "player", .kind = SCENE_TRANSITION_PRESERVE };
    opts.rules[1] = (scene_transition_rule_t){ .entity_name = "player", .kind = SCENE_TRANSITION_REPLACE };

    TEST_ASSERT_EQUAL_INT(SCENE_LOAD_ERR_DUPLICATE_RULE_NAME,
                          engine_scenes_transition_to("maps/a.tmx", &opts));
}

void test_engine_scenes_transition_to_fails_when_load_world_fails(void)
{
    scene_test_reset();
    g_world_load_results[0] = false;
    g_world_load_result_count = 1;

    TEST_ASSERT_EQUAL_INT(SCENE_LOAD_ERR_WORLD_LOAD_FAILED,
                          engine_scenes_transition_to("maps/fail.tmx", NULL));
    TEST_ASSERT_EQUAL_INT(1, g_world_load_from_tmx_calls);
}

void test_engine_scenes_transition_to_returns_revert_failed_when_spawn_and_revert_fail(void)
{
    scene_test_reset();
    engine_scenes_set_current_path("maps/previous.tmx");
    g_world_load_results[0] = true;
    g_world_load_results[1] = false;
    g_world_load_result_count = 2;
    g_pf_spawn_from_map_ok = false;

    TEST_ASSERT_EQUAL_INT(SCENE_LOAD_ERR_REVERT_FAILED,
                          engine_scenes_transition_to("maps/new.tmx", NULL));
    TEST_ASSERT_EQUAL_INT(2, g_world_load_from_tmx_calls);
}

void test_engine_scenes_transition_to_success_updates_scene_and_runs_scene_phases(void)
{
    scene_test_reset();
    g_world_load_results[0] = true;
    g_world_load_result_count = 1;
    g_pf_spawn_from_map_ok = true;
    g_pf_spawn_emit_count = 0;

    engine_phase_register(ENGINE_PHASE_SCENE_WILL_UNLOAD, 0, capture_unload_phase, NULL, "capture_unload");
    engine_phase_register(ENGINE_PHASE_SCENE_DID_LOAD, 0, capture_did_load_phase, NULL, "capture_did_load");

    TEST_ASSERT_EQUAL_INT(SCENE_LOAD_ERR_NONE,
                          engine_scenes_transition_to("maps/success.tmx", NULL));
    TEST_ASSERT_EQUAL_STRING("maps/success.tmx", engine_scenes_get_current_path());
    TEST_ASSERT_EQUAL_INT(1, g_unload_phase_calls);
    TEST_ASSERT_EQUAL_INT(1, g_did_load_phase_calls);
}

void test_engine_scenes_transition_to_preserve_move_copies_position_and_resets_facing(void)
{
    scene_test_reset();
    ecs_entity_t old_player = stub_make_entity(7);
    ecs_entity_t new_player = stub_make_entity(9);
    scene_transition_options_t opts = {0};

    ecs_mask[old_player.idx] = CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL);
    cmp_pos[old_player.idx] = (cmp_position_t){ .x = 1.0f, .y = 2.0f };
    cmp_vel[old_player.idx].facing.rawDir = DIR_WEST;
    cmp_vel[old_player.idx].facing.facingDir = DIR_WEST;
    cmp_vel[old_player.idx].facing.candidateDir = DIR_WEST;
    cmp_vel[old_player.idx].facing.candidateTime = 99.0f;

    ecs_mask[new_player.idx] = CMP_MASK(CMP_POS);
    cmp_pos[new_player.idx] = (cmp_position_t){ .x = 33.0f, .y = 44.0f };

    TEST_ASSERT_TRUE(engine_stub_name_map_set("player", old_player));
    g_pf_spawn_emit_count = 1;
    g_pf_spawn_emit_entities[0] = new_player;
    snprintf(g_pf_spawn_emit_names[0], sizeof(g_pf_spawn_emit_names[0]), "%s", "player");

    g_world_load_results[0] = true;
    g_world_load_result_count = 1;
    g_pf_spawn_from_map_ok = true;

    opts.default_kind = SCENE_TRANSITION_REPLACE;
    opts.rule_count = 1;
    opts.rules[0] = (scene_transition_rule_t){
        .entity_name = "player",
        .kind = SCENE_TRANSITION_PRESERVE_MOVE
    };

    TEST_ASSERT_EQUAL_INT(SCENE_LOAD_ERR_NONE, engine_scenes_transition_to("maps/move.tmx", &opts));
    TEST_ASSERT_TRUE(ecs_alive_handle(old_player));
    TEST_ASSERT_FALSE(ecs_alive_handle(new_player));
    TEST_ASSERT_EQUAL_FLOAT(33.0f, cmp_pos[old_player.idx].x);
    TEST_ASSERT_EQUAL_FLOAT(44.0f, cmp_pos[old_player.idx].y);
    TEST_ASSERT_EQUAL_INT(DIR_SOUTH, cmp_vel[old_player.idx].facing.rawDir);
    TEST_ASSERT_EQUAL_INT(DIR_SOUTH, cmp_vel[old_player.idx].facing.facingDir);
    TEST_ASSERT_EQUAL_INT(DIR_SOUTH, cmp_vel[old_player.idx].facing.candidateDir);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, cmp_vel[old_player.idx].facing.candidateTime);
}

void test_engine_scenes_transition_to_returns_name_rebind_failed_when_bind_fails(void)
{
    scene_test_reset();
    ecs_entity_t old_player = stub_make_entity(5);
    ecs_entity_t new_player = stub_make_entity(6);
    scene_transition_options_t opts = {0};

    ecs_mask[old_player.idx] = CMP_MASK(CMP_POS);
    ecs_mask[new_player.idx] = CMP_MASK(CMP_POS);
    TEST_ASSERT_TRUE(engine_stub_name_map_set("player", old_player));

    g_pf_spawn_emit_count = 1;
    g_pf_spawn_emit_entities[0] = new_player;
    g_world_load_results[0] = true;
    g_world_load_result_count = 1;
    g_pf_spawn_from_map_ok = true;
    g_name_entity_map_bind_result = false;

    opts.default_kind = SCENE_TRANSITION_REPLACE;
    opts.rule_count = 1;
    opts.rules[0] = (scene_transition_rule_t){
        .entity_name = "player",
        .kind = SCENE_TRANSITION_PRESERVE
    };

    TEST_ASSERT_EQUAL_INT(SCENE_LOAD_ERR_NAME_REBIND_FAILED,
                          engine_scenes_transition_to("maps/rebind_fail.tmx", &opts));
    TEST_ASSERT_EQUAL_INT(1, g_name_entity_map_unbind_calls);
    TEST_ASSERT_EQUAL_INT(1, g_name_entity_map_bind_calls);
}
