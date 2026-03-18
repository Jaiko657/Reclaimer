#include "engine/debug/debug_str/debug_str_registry.h"
#include "game/ecs/ecs_game.h"
#include "game/services/navigation/location_point.h"

#if DEBUG_BUILD

#include "engine/ecs/core/ecs_core.h"

#include <stdio.h>

static int debug_room_from_location(const location_point_t* loc)
{
    if (!loc || !location_point_strategic_valid(loc)) return -1;
    return (int)location_area_room_for_graph(&loc->area);
}

static bool debug_str_ai_facts(ecs_entity_t e, char* out, size_t cap)
{
    int idx = ent_index_checked(e);
    if (idx < 0 || !out || cap == 0) return false;

    const cmp_ai_facts_t* facts = &cmp_ai_facts[idx];
    return snprintf(out,
                    cap,
                    "AI_FACTS(sight[now=%d tgt=%d last=%d t=%.1f], hear[now=%d cur=%d last=%d t=%.1f], report[now=%d cur=%d last=%d t=%.1f])",
                    facts->sight.visible_now ? 1 : 0,
                    debug_room_from_location(&facts->sight.visible_target_loc),
                    debug_room_from_location(&facts->sight.last_seen_loc),
                    facts->sight.time_since_last_seen_sec,
                    facts->hearing.heard_now ? 1 : 0,
                    debug_room_from_location(&facts->hearing.heard_loc),
                    debug_room_from_location(&facts->hearing.last_heard_loc),
                    facts->hearing.time_since_last_heard_sec,
                    facts->report.reported_now ? 1 : 0,
                    debug_room_from_location(&facts->report.report_loc),
                    debug_room_from_location(&facts->report.last_report_loc),
                    facts->report.time_since_last_report_sec) > 0;
}

void debug_str_register_ai_facts(void)
{
    debug_str_register(CMP_AI_FACTS, debug_str_ai_facts);
}

#endif
