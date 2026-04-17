#include "game/ecs/ecs_game.h"
#include "game/ecs/helpers/ecs_player_helpers.h"
#include "game/ecs/systems/ecs_upgrade_station_debug.h"
#include "game/game_actions.h"
#include "engine/core/input/input.h"
#include "engine/core/logger/logger.h"
#include "engine/services/toast/toast.h"

#if DEBUG_BUILD
static bool g_upgrade_station_log_enabled = false;

void upgrade_station_log_set_enabled(bool enabled) { g_upgrade_station_log_enabled = enabled; }
bool upgrade_station_log_get_enabled(void)         { return g_upgrade_station_log_enabled; }
#endif

#define UPGRADE_COST          2
#define UPGRADE_RANGE         32.0f
#define ENERGY_STEP_PER_TIER  0.25f
#define COOLING_STEP_PER_TIER 0.05f

static const char* upgrade_currency_label(upgrade_kind_t kind)
{
    return kind == UPGRADE_KIND_ENERGY ? "Copper" : "Iron";
}

static resource_type_t upgrade_currency(upgrade_kind_t kind)
{
    return kind == UPGRADE_KIND_ENERGY ? RESOURCE_TYPE_NON_FERUS : RESOURCE_TYPE_FERUS;
}

void sys_upgrade_station_adapt(float dt, const input_t* in)
{
    (void)dt;
    if (!in || !input_pressed(in, ACT_INTERACT)) return;

    ecs_entity_t player = ecs_find_player();
    int player_idx = ent_index_checked(player);
    if (player_idx < 0) return;
    if ((ecs_mask[player_idx] & CMP_MASK(CMP_STORAGE)) == 0) return;

    float px = cmp_pos[player_idx].x;
    float py = cmp_pos[player_idx].y;

    int target_idx = -1;
    float best_dist_sq = (UPGRADE_RANGE * UPGRADE_RANGE) + 1.0f;
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if ((ecs_mask[i] & CMP_MASK(CMP_UPGRADE_STATION)) == 0) continue;
        float dx = cmp_pos[i].x - px;
        float dy = cmp_pos[i].y - py;
        float d2 = dx * dx + dy * dy;
        if (d2 > UPGRADE_RANGE * UPGRADE_RANGE) continue;
        if (d2 < best_dist_sq) {
            best_dist_sq = d2;
            target_idx = i;
        }
    }
    if (target_idx < 0) return;

    upgrade_kind_t kind = cmp_upgrade_station[target_idx].kind;
    resource_type_t cost_type = upgrade_currency(kind);
    if (cmp_storage[player_idx].counts[cost_type] < UPGRADE_COST) {
        ui_toast(1.5f, "Need %d %s", UPGRADE_COST, upgrade_currency_label(kind));
#if DEBUG_BUILD
        if (g_upgrade_station_log_enabled) {
            LOGC(LOGCAT_AI, LOG_LVL_DEBUG,
                 "upgrade_failed: kind=%s reason=insufficient_currency cost=%d cost_type=%s have=%d",
                 kind == UPGRADE_KIND_ENERGY ? "energy" : "cooling",
                 UPGRADE_COST, upgrade_currency_label(kind),
                 cmp_storage[player_idx].counts[cost_type]);
        }
#endif
        return;
    }

    int gun_idx = -1;
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if ((ecs_mask[i] & CMP_MASK(CMP_GRAV_GUN)) == 0) continue;
        gun_idx = i;
        break;
    }
    if (gun_idx < 0) {
        ui_toast(1.5f, "No gravity gun found");
#if DEBUG_BUILD
        if (g_upgrade_station_log_enabled) {
            LOGC(LOGCAT_AI, LOG_LVL_DEBUG,
                 "upgrade_failed: kind=%s reason=no_gravity_gun",
                 kind == UPGRADE_KIND_ENERGY ? "energy" : "cooling");
        }
#endif
        return;
    }

    cmp_storage[player_idx].counts[cost_type] -= UPGRADE_COST;

    if (kind == UPGRADE_KIND_ENERGY) {
        cmp_grav_gun[gun_idx].max_charge += ENERGY_STEP_PER_TIER;
        ui_toast(2.0f, "+Energy (max %.2f)", cmp_grav_gun[gun_idx].max_charge);
    } else {
        cmp_grav_gun[gun_idx].heat_cool_rate += COOLING_STEP_PER_TIER;
        ui_toast(2.0f, "+Cooling (rate %.2f)", cmp_grav_gun[gun_idx].heat_cool_rate);
    }

#if DEBUG_BUILD
    if (g_upgrade_station_log_enabled) {
        LOGC(LOGCAT_AI, LOG_LVL_DEBUG,
             "upgrade_applied: kind=%s cost=%d cost_type=%s max_charge=%.2f heat_cool_rate=%.2f",
             kind == UPGRADE_KIND_ENERGY ? "energy" : "cooling",
             UPGRADE_COST, upgrade_currency_label(kind),
             cmp_grav_gun[gun_idx].max_charge,
             cmp_grav_gun[gun_idx].heat_cool_rate);
    }
#endif
}
