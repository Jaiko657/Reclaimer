#include "engine/debug/inspect_tool/inspect_entity_debug.h"

#if DEBUG_BUILD

#include "engine/core/logger/logger.h"
#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/debug/debug_str/debug_str_registry.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/core/ecs_registry.h"
#include "engine/ecs/ecs_engine.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

void inspect_entity_dump(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) {
        LOGC(LOGCAT_ECS, LOG_LVL_INFO,
             "[inspect] entity=%u gen=%u (dead handle)", e.idx, e.gen);
        return;
    }

    ComponentMask mask = ecs_mask[idx];
    float px = (mask & CMP_MASK(CMP_POS)) ? cmp_pos[idx].x : 0.0f;
    float py = (mask & CMP_MASK(CMP_POS)) ? cmp_pos[idx].y : 0.0f;

    LOGC(LOGCAT_ECS, LOG_LVL_INFO,
         "[inspect] entity=%u gen=%u mask=0x%016" PRIX64 " pos=(%.1f, %.1f)",
         e.idx, e.gen, (uint64_t)mask, px, py);

    const int component_count = ecs_component_count();
    for (int comp = 0; comp < component_count; ++comp) {
        ComponentMask bit = CMP_MASK(comp);
        if ((mask & bit) == 0) continue;
        char info[256];
        if (debug_str_component((ecs_component_t)comp, e, info, sizeof(info))) {
            LOGC(LOGCAT_ECS, LOG_LVL_INFO, "  %s", info);
        } else {
            const char* cname = ecs_component_name((ecs_component_t)comp);
            if (cname) LOGC(LOGCAT_ECS, LOG_LVL_INFO, "  %s()", cname);
        }
    }
}

static void handle_run_inspect_entity(const char* args)
{
    const char* p = skip_ws(args ? args : "");
    if (!*p) {
        dbgcmd_replyf("usage: run inspect_entity <name|idx gen>\n");
        return;
    }

    ecs_entity_t e = ecs_null();
    if (!get_handle(&p, &e)) {
        dbgcmd_replyf("inspect_entity: '%s' not found\n", p);
        return;
    }
    inspect_entity_dump(e);
}

void debug_command_register_inspect_entity(void)
{
    dbgcmd_register_run("inspect_entity", handle_run_inspect_entity);
}

#endif
