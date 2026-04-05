#include "game/ecs/ecs_game.h"
#include "game/ecs/helpers/ecs_resource_helpers.h"
#include "engine/ecs/ecs_physics.h"
#include "engine/ecs/ecs_proximity.h"
#include "engine/prefab/loading/pf_loading.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/services/toast/toast.h"

static const float k_refine_fall_speed = 50.0f;

static bool resource_can_refine(resource_type_t t)
{
    return t == RESOURCE_TYPE_FERUS || t == RESOURCE_TYPE_NON_FERUS;
}

static void sys_refiner_deposit_impl(void)
{
    ecs_prox_iter_t it = ecs_prox_stay_begin();
    ecs_prox_view_t v;
    while (ecs_prox_stay_next(&it, &v)) {
        int ia = ent_index_checked(v.trigger_owner);
        int ib = ent_index_checked(v.matched_entity);
        if (ia < 0 || ib < 0) continue;

        if ((ecs_mask[ia] & CMP_MASK(CMP_REFINER)) == 0) continue;
        if ((ecs_mask[ib] & (CMP_MASK(CMP_RESOURCE) | CMP_MASK(CMP_LIFTABLE))) != (CMP_MASK(CMP_RESOURCE) | CMP_MASK(CMP_LIFTABLE))) continue;

        cmp_liftable_t* g = &cmp_liftable[ib];
        if (g->state == GRAV_GUN_STATE_HELD) continue;
        if (g->recycle_active) continue;
        if (!g->just_dropped) continue;

        resource_type_t rtype = cmp_resource_type_from_index(ib);
        if (!resource_can_refine(rtype)) {
            ui_toast(1.5f, "Cannot refine %s", resource_type_to_string(rtype));
            continue;
        }

        cmp_refiner_t* refiner = &cmp_refiner[ia];
        if (refiner->refining) {
            ui_toast(1.0f, "Refiner busy");
            continue;
        }

        float bin_x = cmp_pos[ia].x;
        float bin_y = cmp_pos[ia].y;
        float bin_hy = (ecs_mask[ia] & CMP_MASK(CMP_COL)) ? cmp_col[ia].hy : 0.0f;
        float res_hy = (ecs_mask[ib] & CMP_MASK(CMP_COL)) ? cmp_col[ib].hy : 0.0f;
        float top = bin_y - bin_hy + res_hy;
        float bottom = bin_y + bin_hy - res_hy;
        if (bottom < top) bottom = top;

        cmp_pos[ib].x = bin_x;
        cmp_pos[ib].y = top;

        if (ecs_mask[ib] & CMP_MASK(CMP_PHYS_BODY)) {
            ecs_phys_body_destroy_for_entity(ib);
            ecs_mask[ib] &= ~CMP_MASK(CMP_PHYS_BODY);
        }
        if (ecs_mask[ib] & CMP_MASK(CMP_VEL)) {
            cmp_vel[ib].x = 0.0f;
            cmp_vel[ib].y = 0.0f;
        }

        g->recycle_active = true;
        g->recycle_target_y = bottom;
        g->just_dropped = false;

        refiner->queued = rtype;
        refiner->warmup_remaining = refiner->warmup_duration;
        refiner->refining = true;

        ui_toast(1.5f, "Refining %s...", resource_type_to_string(rtype));
    }
}

static void sys_refiner_tick_impl(float dt)
{
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_REFINER)) == 0) continue;
        cmp_refiner_t* r = &cmp_refiner[i];
        if (!r->refining) continue;

        r->warmup_remaining -= dt;
        if (r->warmup_remaining > 0.0f) continue;

        r->refining = false;

        float out_x = r->output_x != 0.0f ? r->output_x : cmp_pos[i].x;
        float out_y = r->output_y != 0.0f ? r->output_y : cmp_pos[i].y;

        // Ingot prefabs are the same material prefabs but with refined=true
        const char* path = r->queued == RESOURCE_TYPE_FERUS
            ? "assets/prefabs/ingot_ferus.ent"
            : "assets/prefabs/ingot_nonferus.ent";

        ecs_entity_t spawned = pf_spawn_entity_from_path(path, NULL);
        int sidx = ent_index_checked(spawned);
        if (sidx >= 0) cmp_add_position(spawned, out_x, out_y);

        const char* ingot_name = r->queued == RESOURCE_TYPE_FERUS ? "Ferus ingot" : "Non-ferus ingot";
        ui_toast(2.0f, "%s ready!", ingot_name);
    }
}

// Fall animation for resource entities consumed by refiner (reuses liftable recycle fields)
static void sys_refiner_anim_impl(float dt)
{
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & (CMP_MASK(CMP_RESOURCE) | CMP_MASK(CMP_LIFTABLE) | CMP_MASK(CMP_POS)))
            != (CMP_MASK(CMP_RESOURCE) | CMP_MASK(CMP_LIFTABLE) | CMP_MASK(CMP_POS))) continue;
        cmp_liftable_t* g = &cmp_liftable[i];
        if (!g->recycle_active) continue;

        cmp_pos[i].y += k_refine_fall_speed * dt;
        if (cmp_pos[i].y >= g->recycle_target_y) {
            ecs_destroy(handle_from_index(i));
        }
    }
}

SYSTEMS_ADAPT_VOID(sys_refiner_deposit_adapt, sys_refiner_deposit_impl)
SYSTEMS_ADAPT_DT(sys_refiner_tick_adapt, sys_refiner_tick_impl)
SYSTEMS_ADAPT_DT(sys_refiner_anim_adapt, sys_refiner_anim_impl)
