#include "game/ecs/ecs_game.h"
#include "game/navigation/location_point.h"

#if DEBUG_BUILD
static bool g_ai_debug_log;
static bool g_direction_test_log;
void ai_debug_set_logging(bool v) { g_ai_debug_log = v; }
bool ai_debug_get_logging(void)   { return g_ai_debug_log; }
void direction_test_set_logging(bool v) { g_direction_test_log = v; }
bool direction_test_get_logging(void)   { return g_direction_test_log; }
#endif

ecs_component_t CMP_AI_STATE;
cmp_ai_state_t cmp_ai_state[ECS_MAX_ENTITIES];

static void ecs_ai_state_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_ai_state[idx] = (cmp_ai_state_t){0};
}

void ecs_component_ai_state_register(void)
{
    CMP_AI_STATE = ecs_component_register("AI_STATE");
    ecs_register_component_destroy_hook(CMP_AI_STATE, ecs_ai_state_on_destroy);
}

void cmp_add_ai_state(ecs_entity_t e, float spot_delay_sec,
                      float suspicious_timeout, float investigate_timeout, float search_timeout)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    cmp_ai_state[idx] = (cmp_ai_state_t){
        .state = AI_STATE_IDLE,
        .prev_state = AI_STATE_IDLE,
        .state_timer = 0.0f,
        .home_room = -1,
        .home_initialized = false,
        .search_goal_active = false,
        .search_point_index = 0,
        .patrol_goal_room = -1,
        .patrol_goal_active = false,
        .patrol_prev_room = -1,
        .rng_state = (uint32_t)(0xA511E9B3u ^ (uint32_t)idx * 747796405u),
        .spot_delay_sec = spot_delay_sec,
        .suspicious_timeout = suspicious_timeout,
        .investigate_timeout = investigate_timeout,
        .search_timeout = search_timeout,
    };
    ecs_mask[idx] |= CMP_MASK(CMP_AI_STATE);
    cmp_add_perception_inbox(e);
    cmp_add_ai_facts(e);
    cmp_add_empable(e);
}

/* Sets the navigation target on the facts component (perception layer owns this). */
void cmp_ai_state_set_target(ecs_entity_t e, location_point_t point)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    if ((ecs_mask[idx] & CMP_MASK(CMP_AI_FACTS)) == 0) return;

    cmp_ai_facts_t* facts = &cmp_ai_facts[idx];
    facts->target       = point;
    facts->target_valid = location_point_strategic_valid(&point);

    if ((ecs_mask[idx] & CMP_MASK(CMP_AI_STATE)) != 0) {
        cmp_ai_state[idx].search_goal_active = false;
        cmp_ai_state[idx].search_point_index = 0;
    }
}
