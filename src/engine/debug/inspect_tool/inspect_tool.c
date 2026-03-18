#include "engine/debug/inspect_tool/inspect_tool.h"

#if DEBUG_BUILD

#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/debug/debug_str/debug_str_registry.h"
#include "engine/core/logger/logger.h"
#include "engine/services/toast/toast.h"

#include <math.h>
#include <stdio.h>
#include <inttypes.h>

static bool s_enabled = false;

void inspect_tool_set_enabled(bool v)
{
    s_enabled = v;
}

bool inspect_tool_get_enabled(void)
{
    return s_enabled;
}

void inspect_tool_on_click(float world_x, float world_y)
{
    int best    = -1;
    float best_d2 = 0.0f;

    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        ComponentMask mask = ecs_mask[i];
        if ((mask & CMP_MASK(CMP_POS)) == 0) continue;

        float cx = cmp_pos[i].x;
        float cy = cmp_pos[i].y;
        float hx = 8.0f;
        float hy = 8.0f;

        if (mask & CMP_MASK(CMP_COL)) {
            if (cmp_col[i].hx > 0.0f) hx = cmp_col[i].hx;
            if (cmp_col[i].hy > 0.0f) hy = cmp_col[i].hy;
        } else if (mask & CMP_MASK(CMP_SPR)) {
            float w = fabsf(cmp_spr[i].src.w);
            float h = fabsf(cmp_spr[i].src.h);
            if (w > 0.0f) hx = w * 0.5f;
            if (h > 0.0f) hy = h * 0.5f;
        }

        if (world_x < cx - hx || world_x > cx + hx ||
            world_y < cy - hy || world_y > cy + hy) {
            continue;
        }

        float dx = world_x - cx;
        float dy = world_y - cy;
        float d2 = dx*dx + dy*dy;
        if (best < 0 || d2 < best_d2) {
            best    = i;
            best_d2 = d2;
        }
    }

    if (best >= 0) {
        ecs_entity_t h    = handle_from_index(best);
        ComponentMask mask = ecs_mask[best];
        LOGC(LOGCAT_ECS, LOG_LVL_INFO,
             "[inspect] entity=%u gen=%u mask=0x%016" PRIX64 " pos=(%.1f, %.1f) click_world=(%.1f, %.1f)",
             h.idx, h.gen, (uint64_t)mask, cmp_pos[best].x, cmp_pos[best].y, world_x, world_y);

        const int component_count = ecs_component_count();
        for (int comp = 0; comp < component_count; ++comp) {
            ComponentMask bit = CMP_MASK(comp);
            if ((mask & bit) == 0) continue;
            char info[256];
            if (debug_str_component((ecs_component_t)comp, h, info, sizeof(info))) {
                LOGC(LOGCAT_ECS, LOG_LVL_INFO, "  %s", info);
            } else {
                const char* name = ecs_component_name((ecs_component_t)comp);
                if (name) {
                    LOGC(LOGCAT_ECS, LOG_LVL_INFO, "  %s()", name);
                }
            }
        }
    } else {
        LOGC(LOGCAT_ECS, LOG_LVL_INFO,
             "[inspect] click_world=(%.1f, %.1f) hit none", world_x, world_y);
    }
}

static void handle_set_inspect_mode(const char* args)
{
    int v = 0;
    sscanf(args, "%d", &v);
    s_enabled = v != 0;
}

static void handle_get_inspect_mode(const char* args)
{
    (void)args;
    dbgcmd_replyf("inspect_mode: %s\n", s_enabled ? "true" : "false");
}

void debug_command_register_inspect_tool(void)
{
    dbgcmd_register_set("inspect_mode", handle_set_inspect_mode);
    dbgcmd_register_get("inspect_mode", handle_get_inspect_mode);
}

#endif
