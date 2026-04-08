#include "game/ecs/ecs_game.h"
#include "game/ecs/helpers/ecs_player_helpers.h"
#include "game/ecs/helpers/ecs_resource_helpers.h"
#include "game/ecs/helpers/ecs_storage_helpers.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/core/input/input.h"
#include "engine/services/toast/toast.h"
#include "game/game_actions.h"

static const float INGOT_PICKUP_RADIUS = 24.0f;

static void sys_ingot_pickup_impl(const input_t* in)
{
    if (!in) return;
    if (!input_pressed(in, ACT_INTERACT)) return;

    ecs_entity_t player = ecs_find_player();
    int player_idx = ent_index_checked(player);
    if (player_idx < 0 || (ecs_mask[player_idx] & CMP_MASK(CMP_POS)) == 0) return;

    const float px = cmp_pos[player_idx].x;
    const float py = cmp_pos[player_idx].y;
    const float r2 = INGOT_PICKUP_RADIUS * INGOT_PICKUP_RADIUS;

    int best_idx = -1;
    float best_d2 = r2;

    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        const uint64_t need = CMP_MASK(CMP_RESOURCE) | CMP_MASK(CMP_POS);
        if ((ecs_mask[i] & need) != need) continue;
        if (!cmp_resource_get_refined(handle_from_index(i))) continue;

        float dx = cmp_pos[i].x - px;
        float dy = cmp_pos[i].y - py;
        float d2 = dx * dx + dy * dy;
        if (d2 < best_d2) {
            best_d2 = d2;
            best_idx = i;
        }
    }

    if (best_idx < 0) return;

    resource_type_t rtype = cmp_resource_type_from_index(best_idx);
    ecs_storage_add_resource(player, rtype, 1);
    ecs_destroy(handle_from_index(best_idx));
    ui_toast(1.0f, "%s stored", resource_type_to_string(rtype));
}

SYSTEMS_ADAPT_INPUT(sys_ingot_pickup_adapt, sys_ingot_pickup_impl)
