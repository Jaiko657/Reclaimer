#pragma once

#include <stdbool.h>

#include "engine/ecs/ecs.h"

#define ENGINE_SCENES_MAX_RULES 32

typedef enum {
    SCENE_TRANSITION_REPLACE = 0,
    SCENE_TRANSITION_PRESERVE,
    SCENE_TRANSITION_PRESERVE_MOVE
} scene_transition_rule_kind_t;

typedef struct {
    const char* entity_name;
    scene_transition_rule_kind_t kind;
} scene_transition_rule_t;

typedef struct {
    scene_transition_rule_kind_t default_kind;
    int rule_count;
    scene_transition_rule_t rules[ENGINE_SCENES_MAX_RULES];
} scene_transition_options_t;

typedef enum {
    SCENE_LOAD_ERR_NONE = 0,
    SCENE_LOAD_ERR_BAD_ARGS,
    SCENE_LOAD_ERR_TOO_MANY_RULES,
    SCENE_LOAD_ERR_DUPLICATE_RULE_NAME,
    SCENE_LOAD_ERR_WORLD_LOAD_FAILED,
    SCENE_LOAD_ERR_SPAWN_FAILED,
    SCENE_LOAD_ERR_REVERT_FAILED,
    SCENE_LOAD_ERR_NAME_REBIND_FAILED
} scene_load_err_t;

void engine_scenes_transition_options_init(scene_transition_options_t* options);
bool engine_scenes_transition_options_add(scene_transition_options_t* options,
                                          const char* entity_name,
                                          scene_transition_rule_kind_t kind);

scene_load_err_t engine_scenes_transition_to(const char* tmx_path,
                                             const scene_transition_options_t* options);
scene_load_err_t engine_scenes_reload_fresh(const char* tmx_path);
const char* engine_scenes_err_str(scene_load_err_t err);

// Returns the TMX path of the most recently loaded scene (set by bootstrap and transitions).
const char* engine_scenes_get_current_path(void);
void engine_scenes_set_current_path(const char* tmx_path);
