//==== FROM ecs_storage.c ====
#include "game/ecs/helpers/ecs_storage_helpers.h"
#include "game/ecs/ecs_game.h"
#include "game/ecs/helpers/ecs_resource_helpers.h"
#include "game/ecs/helpers/ecs_item_helpers.h"
#include "engine/ecs/ecs_proximity.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/services/toast/toast.h"
static void sys_storage_deposit_impl(void)
{
    ecs_prox_iter_t it = ecs_prox_stay_begin();
    ecs_prox_view_t v;
    while (ecs_prox_stay_next(&it, &v)) {
        int ia = ent_index_checked(v.trigger_owner);
        int ib = ent_index_checked(v.matched_entity);
        if (ia < 0 || ib < 0) continue;

        if ((ecs_mask[ia] & CMP_MASK(CMP_STORAGE)) == 0) continue;
        if ((ecs_mask[ib] & CMP_MASK(CMP_LIFTABLE)) == 0) continue;

        bool has_item = (ecs_mask[ib] & CMP_MASK(CMP_ITEM)) != 0;
        bool has_resource = (ecs_mask[ib] & CMP_MASK(CMP_RESOURCE)) != 0;
        if (!has_item && !has_resource) continue;

        cmp_liftable_t* g = &cmp_liftable[ib];
        if (g->state == GRAV_GUN_STATE_HELD) continue;
        if (!g->just_dropped) continue;

        int capacity = 0;
        ecs_storage_get(v.trigger_owner, NULL, &capacity);
        int total = has_item
            ? ecs_storage_item_total(v.trigger_owner)
            : 0; // material bins don't use capacity limit

        if (has_item && total >= capacity) {
            ui_toast(1.0f, "TARDAS full (%d/%d)", total, capacity);
            continue;
        }

        if (has_item) {
            item_type_t itype = cmp_item_type_from_index(ib);
            ecs_storage_add_item(v.trigger_owner, itype, 1);
            int new_total = total + 1;
            ecs_destroy(v.matched_entity);
            ui_toast(1.0f, "%s stored (%d/%d)", item_type_to_string(itype), new_total, capacity);
        } else {
            resource_type_t rtype = cmp_resource_type_from_index(ib);
            ecs_storage_add_resource(v.trigger_owner, rtype, 1);
            ecs_destroy(v.matched_entity);
            ui_toast(1.0f, "%s stored", resource_type_to_string(rtype));
        }
    }

    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_LIFTABLE)) == 0) continue;
        cmp_liftable[i].just_dropped = false;
    }
}

SYSTEMS_ADAPT_VOID(sys_storage_deposit_adapt, sys_storage_deposit_impl)
