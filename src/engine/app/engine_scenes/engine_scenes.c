#include "engine/app/engine_scenes/engine_scenes.h"

#include "engine/core/logger/logger.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/app/engine_manager/engine_manager.h"
#include "engine/app/engine_phases/engine_phase.h"
#include "engine/prefab/loading/pf_loading.h"
#include "engine/prefab/loading/pf_post_spawn_jobs.h"
#include "engine/services/name_entity_map/name_entity_map.h"
#include "engine/world/world_map.h"

#include <string.h>

static char s_current_scene_path[256] = {0};

const char* engine_scenes_get_current_path(void)
{
    return s_current_scene_path;
}

void engine_scenes_set_current_path(const char* tmx_path)
{
    if (!tmx_path) return;
    strncpy(s_current_scene_path, tmx_path, sizeof(s_current_scene_path));
    s_current_scene_path[sizeof(s_current_scene_path) - 1] = '\0';
}

typedef struct {
    const char* entity_name;
    scene_transition_rule_kind_t kind;
    ecs_entity_t old_entity;
    ecs_entity_t new_entity;
    bool removed_old_name_binding;
} scene_transition_resolved_t;

typedef struct {
    bool old_alive[ECS_MAX_ENTITIES];
    ecs_entity_t old_entities[ECS_MAX_ENTITIES];
    int old_entity_count;

    ecs_entity_t spawned_entities[ECS_MAX_ENTITIES];
    int spawned_entity_count;

    scene_transition_resolved_t resolved[ENGINE_SCENES_MAX_RULES];
    int resolved_count;
} scene_transition_scratch_t;

static void scene_capture_old_entities(scene_transition_scratch_t* scratch)
{
    memset(scratch, 0, sizeof(*scratch));
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        scratch->old_alive[i] = true;
        scratch->old_entities[scratch->old_entity_count++] = handle_from_index(i);
    }
}

static bool scene_rule_names_duplicate(const scene_transition_options_t* options)
{
    for (int i = 0; i < options->rule_count; ++i) {
        const char* lhs = options->rules[i].entity_name;
        if (!lhs || lhs[0] == '\0') return true;
        for (int j = i + 1; j < options->rule_count; ++j) {
            const char* rhs = options->rules[j].entity_name;
            if (rhs && strcmp(lhs, rhs) == 0) {
                return true;
            }
        }
    }
    return false;
}

static bool scene_is_same_entity(ecs_entity_t a, ecs_entity_t b)
{
    return a.idx == b.idx && a.gen == b.gen;
}

static bool scene_is_explicitly_preserved(const scene_transition_scratch_t* scratch, ecs_entity_t entity)
{
    for (int i = 0; i < scratch->resolved_count; ++i) {
        const scene_transition_resolved_t* resolved = &scratch->resolved[i];
        if (resolved->kind == SCENE_TRANSITION_REPLACE) continue;
        if (scene_is_same_entity(resolved->old_entity, entity)) {
            return true;
        }
    }
    return false;
}

static void scene_on_spawned_entity(ecs_entity_t entity, void* user)
{
    scene_transition_scratch_t* scratch = (scene_transition_scratch_t*)user;
    if (!scratch) return;
    if (scratch->spawned_entity_count >= ECS_MAX_ENTITIES) return;
    scratch->spawned_entities[scratch->spawned_entity_count++] = entity;
}

static void scene_destroy_spawned_entities(const scene_transition_scratch_t* scratch)
{
    for (int i = 0; i < scratch->spawned_entity_count; ++i) {
        ecs_entity_t entity = scratch->spawned_entities[i];
        if (!ecs_alive_handle(entity)) continue;
        ecs_destroy(entity);
    }
}

static scene_transition_rule_kind_t scene_rule_kind_for_name(const scene_transition_options_t* options,
                                                             const char* entity_name)
{
    if (!options || !entity_name) return SCENE_TRANSITION_REPLACE;
    for (int i = 0; i < options->rule_count; ++i) {
        if (strcmp(options->rules[i].entity_name, entity_name) == 0) {
            return options->rules[i].kind;
        }
    }
    return options->default_kind;
}

static scene_load_err_t scene_build_resolved(const scene_transition_options_t* options,
                                             scene_transition_scratch_t* scratch)
{
    for (int i = 0; i < options->rule_count; ++i) {
        scene_transition_resolved_t* resolved = &scratch->resolved[scratch->resolved_count++];
        *resolved = (scene_transition_resolved_t){
            .entity_name = options->rules[i].entity_name,
            .kind = scene_rule_kind_for_name(options, options->rules[i].entity_name),
            .old_entity = ecs_null(),
            .new_entity = ecs_null(),
            .removed_old_name_binding = false
        };
        (void)name_entity_map_get(resolved->entity_name, &resolved->old_entity);
    }
    return SCENE_LOAD_ERR_NONE;
}

static void scene_unbind_preserved_names(scene_transition_scratch_t* scratch)
{
    for (int i = 0; i < scratch->resolved_count; ++i) {
        scene_transition_resolved_t* resolved = &scratch->resolved[i];
        if (resolved->kind == SCENE_TRANSITION_REPLACE) continue;
        if (!ecs_alive_handle(resolved->old_entity)) continue;
        resolved->removed_old_name_binding =
            name_entity_map_unbind(resolved->entity_name, resolved->old_entity);
    }
}

static scene_load_err_t scene_restore_preserved_names(const scene_transition_scratch_t* scratch)
{
    for (int i = 0; i < scratch->resolved_count; ++i) {
        const scene_transition_resolved_t* resolved = &scratch->resolved[i];
        if (!resolved->removed_old_name_binding) continue;
        if (!ecs_alive_handle(resolved->old_entity)) continue;
        if (!name_entity_map_bind(resolved->entity_name, resolved->old_entity)) {
            LOGC(LOGCAT_MAIN, LOG_LVL_ERROR,
                 "scene: failed to restore name binding '%s' to %u:%u",
                 resolved->entity_name,
                 resolved->old_entity.idx,
                 resolved->old_entity.gen);
            return SCENE_LOAD_ERR_NAME_REBIND_FAILED;
        }
    }
    return SCENE_LOAD_ERR_NONE;
}

static void scene_resolve_new_entities(scene_transition_scratch_t* scratch)
{
    for (int i = 0; i < scratch->resolved_count; ++i) {
        scene_transition_resolved_t* resolved = &scratch->resolved[i];
        resolved->new_entity = ecs_null();
        (void)name_entity_map_get(resolved->entity_name, &resolved->new_entity);
    }
}

static void scene_copy_position_if_present(ecs_entity_t dst, ecs_entity_t src)
{
    int dst_idx = ent_index_checked(dst);
    int src_idx = ent_index_checked(src);
    if (dst_idx < 0 || src_idx < 0) return;
    if ((ecs_mask[dst_idx] & CMP_MASK(CMP_POS)) == 0) return;
    if ((ecs_mask[src_idx] & CMP_MASK(CMP_POS)) == 0) return;
    cmp_pos[dst_idx] = cmp_pos[src_idx];
    // Make entity face south, i knew having facing direction in velocity was weird but this works i guess
    if ((ecs_mask[dst_idx] & CMP_MASK(CMP_VEL)) != 0) {
        cmp_vel[dst_idx].facing.rawDir = DIR_SOUTH;
        cmp_vel[dst_idx].facing.facingDir = DIR_SOUTH;
        cmp_vel[dst_idx].facing.candidateDir = DIR_SOUTH;
        cmp_vel[dst_idx].facing.candidateTime = 0.0f;
    }
}

static scene_load_err_t scene_apply_rules(scene_transition_scratch_t* scratch)
{
    for (int i = 0; i < scratch->resolved_count; ++i) {
        scene_transition_resolved_t* resolved = &scratch->resolved[i];

        switch (resolved->kind) {
            case SCENE_TRANSITION_REPLACE:
                if (ecs_alive_handle(resolved->old_entity)) {
                    ecs_destroy(resolved->old_entity);
                }
                break;

            case SCENE_TRANSITION_PRESERVE:
                if (ecs_alive_handle(resolved->old_entity) && ecs_alive_handle(resolved->new_entity)) {
                    ecs_destroy(resolved->new_entity);
                }
                break;

            case SCENE_TRANSITION_PRESERVE_MOVE:
                if (ecs_alive_handle(resolved->old_entity) && ecs_alive_handle(resolved->new_entity)) {
                    scene_copy_position_if_present(resolved->old_entity, resolved->new_entity);
                    ecs_destroy(resolved->new_entity);
                }
                break;
        }
    }

    return scene_restore_preserved_names(scratch);
}

static void scene_destroy_old_non_preserved(const scene_transition_scratch_t* scratch)
{
    for (int i = 0; i < scratch->old_entity_count; ++i) {
        ecs_entity_t entity = scratch->old_entities[i];
        if (!ecs_alive_handle(entity)) continue;
        if (!scratch->old_alive[entity.idx]) continue;
        if (scene_is_explicitly_preserved(scratch, entity)) continue;
        ecs_destroy(entity);
    }
}

static void scene_destroy_old_all(const scene_transition_scratch_t* scratch)
{
    for (int i = 0; i < scratch->old_entity_count; ++i) {
        ecs_entity_t entity = scratch->old_entities[i];
        if (!ecs_alive_handle(entity)) continue;
        ecs_destroy(entity);
    }
}

static scene_load_err_t scene_stage_reload_world(const char* tmx_path,
                                                 const char* previous_path,
                                                 scene_transition_scratch_t* scratch)
{
    engine_phase_run(ENGINE_PHASE_SCENE_WILL_UNLOAD);
    scene_unbind_preserved_names(scratch);

    if (!engine_load_world(tmx_path)) {
        (void)scene_restore_preserved_names(scratch);
        return SCENE_LOAD_ERR_WORLD_LOAD_FAILED;
    }

    if (!world_get_map()) {
        if (previous_path && previous_path[0] != '\0') {
            (void)engine_load_world(previous_path);
        }
        (void)scene_restore_preserved_names(scratch);
        return SCENE_LOAD_ERR_WORLD_LOAD_FAILED;
    }
    return SCENE_LOAD_ERR_NONE;
}

static scene_load_err_t scene_stage_spawn(const char* tmx_path,
                                          const char* previous_path,
                                          scene_transition_scratch_t* scratch,
                                          pf_spawn_from_map_result_t* spawn_result)
{
    pf_post_spawn_jobs_report_t post_report = {0};
    const world_map_t* map = world_get_map();
    if (!map) {
        return SCENE_LOAD_ERR_WORLD_LOAD_FAILED;
    }

    pf_post_spawn_jobs_reset();

    if (!pf_spawn_from_map_tracked(map, tmx_path, scene_on_spawned_entity, scratch, spawn_result)) {
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR,
             "scene: spawn failed for '%s' (%zu failures)", tmx_path, spawn_result->failed_count);
        scene_destroy_spawned_entities(scratch);
        pf_post_spawn_jobs_reset();
        if (previous_path && previous_path[0] != '\0') {
            if (!engine_load_world(previous_path)) {
                (void)scene_restore_preserved_names(scratch);
                return SCENE_LOAD_ERR_REVERT_FAILED;
            }
        }
        (void)scene_restore_preserved_names(scratch);
        return SCENE_LOAD_ERR_SPAWN_FAILED;
    }

    pf_post_spawn_jobs_run(8, &post_report);
    if (post_report.failed > 0 || post_report.pending > 0) {
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR,
             "scene: post-spawn jobs failed for '%s' (queued=%zu done=%zu failed=%zu pending=%zu passes=%d)",
             tmx_path,
             post_report.queued,
             post_report.done,
             post_report.failed,
             post_report.pending,
             post_report.passes);
        scene_destroy_spawned_entities(scratch);
        pf_post_spawn_jobs_reset();
        if (previous_path && previous_path[0] != '\0') {
            if (!engine_load_world(previous_path)) {
                (void)scene_restore_preserved_names(scratch);
                return SCENE_LOAD_ERR_REVERT_FAILED;
            }
        }
        (void)scene_restore_preserved_names(scratch);
        return SCENE_LOAD_ERR_SPAWN_FAILED;
    }

    pf_post_spawn_jobs_reset();
    return SCENE_LOAD_ERR_NONE;
}

void engine_scenes_transition_options_init(scene_transition_options_t* options)
{
    if (!options) return;
    memset(options, 0, sizeof(*options));
    options->default_kind = SCENE_TRANSITION_REPLACE;
}

bool engine_scenes_transition_options_add(scene_transition_options_t* options,
                                          const char* entity_name,
                                          scene_transition_rule_kind_t kind)
{
    if (!options || !entity_name || entity_name[0] == '\0') return false;
    if (options->rule_count >= ENGINE_SCENES_MAX_RULES) return false;
    options->rules[options->rule_count++] = (scene_transition_rule_t){
        .entity_name = entity_name,
        .kind = kind
    };
    return true;
}

scene_load_err_t engine_scenes_transition_to(const char* tmx_path,
                                             const scene_transition_options_t* options)
{
    scene_transition_options_t default_options;
    scene_transition_scratch_t scratch;
    pf_spawn_from_map_result_t spawn_result = {0};
    char previous_path[256] = {0};
    scene_load_err_t err = SCENE_LOAD_ERR_NONE;

    if (!tmx_path || tmx_path[0] == '\0') {
        return SCENE_LOAD_ERR_BAD_ARGS;
    }

    if (!options) {
        engine_scenes_transition_options_init(&default_options);
        options = &default_options;
    }

    if (options->rule_count > ENGINE_SCENES_MAX_RULES) {
        return SCENE_LOAD_ERR_TOO_MANY_RULES;
    }
    if (scene_rule_names_duplicate(options)) {
        return SCENE_LOAD_ERR_DUPLICATE_RULE_NAME;
    }

    if (s_current_scene_path[0]) {
        strncpy(previous_path, s_current_scene_path, sizeof(previous_path) - 1);
        previous_path[sizeof(previous_path) - 1] = '\0';
    }
    scene_capture_old_entities(&scratch);

    err = scene_build_resolved(options, &scratch);
    if (err != SCENE_LOAD_ERR_NONE) {
        return err;
    }

    err = scene_stage_reload_world(tmx_path, previous_path, &scratch);
    if (err != SCENE_LOAD_ERR_NONE) {
        return err;
    }

    err = scene_stage_spawn(tmx_path, previous_path, &scratch, &spawn_result);
    if (err != SCENE_LOAD_ERR_NONE) {
        return err;
    }

    scene_resolve_new_entities(&scratch);

    err = scene_apply_rules(&scratch);
    if (err != SCENE_LOAD_ERR_NONE) {
        return err;
    }

    scene_destroy_old_non_preserved(&scratch);

    engine_scenes_set_current_path(tmx_path);
    engine_phase_run(ENGINE_PHASE_SCENE_DID_LOAD);

    LOGC(LOGCAT_MAIN, LOG_LVL_INFO,
         "scene: transitioned to '%s' (%zu spawned)", tmx_path, spawn_result.spawned_count);

    return SCENE_LOAD_ERR_NONE;
}

scene_load_err_t engine_scenes_reload_fresh(const char* tmx_path)
{
    scene_transition_scratch_t scratch;
    pf_spawn_from_map_result_t spawn_result = {0};
    scene_load_err_t err = SCENE_LOAD_ERR_NONE;

    if (!tmx_path || tmx_path[0] == '\0') {
        return SCENE_LOAD_ERR_BAD_ARGS;
    }

    scene_capture_old_entities(&scratch);

    engine_phase_run(ENGINE_PHASE_SCENE_WILL_UNLOAD);

    if (!engine_load_world(tmx_path)) {
        return SCENE_LOAD_ERR_WORLD_LOAD_FAILED;
    }
    if (!world_get_map()) {
        return SCENE_LOAD_ERR_WORLD_LOAD_FAILED;
    }

    scene_destroy_old_all(&scratch);

    err = scene_stage_spawn(tmx_path, NULL, &scratch, &spawn_result);
    if (err != SCENE_LOAD_ERR_NONE) {
        return err;
    }

    engine_scenes_set_current_path(tmx_path);
    engine_phase_run(ENGINE_PHASE_SCENE_DID_LOAD);

    LOGC(LOGCAT_MAIN, LOG_LVL_INFO,
         "scene: fresh reload '%s' (%zu spawned)", tmx_path, spawn_result.spawned_count);

    return SCENE_LOAD_ERR_NONE;
}

const char* engine_scenes_err_str(scene_load_err_t err)
{
    switch (err) {
        case SCENE_LOAD_ERR_NONE: return "none";
        case SCENE_LOAD_ERR_BAD_ARGS: return "bad_args";
        case SCENE_LOAD_ERR_TOO_MANY_RULES: return "too_many_rules";
        case SCENE_LOAD_ERR_DUPLICATE_RULE_NAME: return "duplicate_rule_name";
        case SCENE_LOAD_ERR_WORLD_LOAD_FAILED: return "world_load_failed";
        case SCENE_LOAD_ERR_SPAWN_FAILED: return "spawn_failed";
        case SCENE_LOAD_ERR_REVERT_FAILED: return "revert_failed";
        case SCENE_LOAD_ERR_NAME_REBIND_FAILED: return "name_rebind_failed";
    }
    return "unknown";
}
