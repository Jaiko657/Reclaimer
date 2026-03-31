#include "game/prefab/pf_components_game.h"
#include "game/ecs/ecs_game.h"
#include "engine/core/logger/logger.h"

#include <string.h>

static uint32_t parse_hear_door_sources(const char* src_list)
{
    if (!src_list || !src_list[0]) return AI_HEARING_SOURCE_ALL;
    if (strcmp(src_list, "all") == 0) return AI_HEARING_SOURCE_ALL;
    if (strcmp(src_list, "none") == 0) return 0u;

    uint32_t mask = 0u;
    const char* p = src_list;
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == ',') ++p;
        if (!*p) break;

        const char* start = p;
        while (*p && *p != ',') ++p;
        size_t len = (size_t)(p - start);

        if (len == 5 && strncmp(start, "drone", len) == 0) {
            mask |= AI_HEARING_SOURCE_DRONE;
        } else if (len == 5 && strncmp(start, "thief", len) == 0) {
            mask |= AI_HEARING_SOURCE_THIEF;
        } else if (len == 4 && strncmp(start, "mech", len) == 0) {
            mask |= AI_HEARING_SOURCE_MECH;
        } else if (len == 6 && strncmp(start, "player", len) == 0) {
            mask |= AI_HEARING_SOURCE_PLAYER;
        } else if (len == 7 && strncmp(start, "unknown", len) == 0) {
            mask |= AI_HEARING_SOURCE_UNKNOWN;
        } else {
            char token[32] = {0};
            size_t n = (len < sizeof(token) - 1u) ? len : (sizeof(token) - 1u);
            memcpy(token, start, n);
            LOGC(LOGCAT_PREFAB, LOG_LVL_WARN,
                 "AI_HEARING: unknown hear_door_sources token '%s'", token);
        }
    }

    return mask;
}

bool pf_component_ai_hearing_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_ai_hearing_t* out_ai_hearing)
{
    if (!out_ai_hearing) return false;

    float hearing_range = 200.0f;
    bool  hear_doors = false;
    float hear_doors_radius = 200.0f;
    uint32_t hear_door_source_mask = AI_HEARING_SOURCE_ALL;

    pf_parse_float(pf_combined_value(comp, ovr, "hearing_range"), &hearing_range);
    pf_parse_float(pf_combined_value(comp, ovr, "hear_doors_radius"), &hear_doors_radius);
    {
        const char* hd_str = pf_combined_value(comp, ovr, "hear_doors");
        if (hd_str) {
            hear_doors = (strcmp(hd_str, "true") == 0 || strcmp(hd_str, "1") == 0);
        }
    }
    hear_door_source_mask = parse_hear_door_sources(
        pf_combined_value(comp, ovr, "hear_door_sources"));

    *out_ai_hearing = (pf_component_ai_hearing_t){
        .hearing_range = hearing_range,
        .hear_doors = hear_doors,
        .hear_doors_radius = hear_doors_radius,
        .hear_door_source_mask = hear_door_source_mask,
    };
    return true;
}

static void pf_component_ai_hearing_apply(ecs_entity_t e, const void* component)
{
    const pf_component_ai_hearing_t* ai = (const pf_component_ai_hearing_t*)component;
    cmp_add_ai_hearing(e, ai->hearing_range, ai->hear_doors, ai->hear_doors_radius,
                       ai->hear_door_source_mask);
}

const pf_component_ops_t* pf_component_ai_hearing_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_ai_hearing_t),
        .build = (pf_build_fn)pf_component_ai_hearing_build,
        .apply = pf_component_ai_hearing_apply,
    };
    ops.id = CMP_AI_HEARING;
    return &ops;
}
