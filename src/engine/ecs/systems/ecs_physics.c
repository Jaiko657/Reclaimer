#include "engine/ecs/ecs_engine.h"
#include "engine/ecs/ecs_physics.h"
#include "engine/world/world_map.h"
#include "engine/world/world_query.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include <math.h>
#include <stdbool.h>

/*
    ecs_physics.c

    Overview
    --------
    This file keeps the original lightweight ECS collision/physics-lite behavior,
    but reorganizes it into explicit simulation stages and documents how each stage
    relates to Box2D's documented model.

    Important note
    --------------
    This is NOT a full Box2D-style rigid-body solver. Box2D simulates rigid bodies
    with contacts, forces, torques, impulses, and solver iterations [1].
    This file uses a simpler gameplay-oriented approach:

      1) ensure eligible entities have body state
      2) apply per-frame motion intent directly to position
      3) resolve tile collision axis-by-axis
      4) iteratively separate overlapping entity AABBs
      5) re-project separated entities out of tiles

    That means the relationship to Box2D is:
      - close match in body types and collision filtering [1][2]
      - similar step/sub-step motivation for repeated passes [1]
      - simplified position-based overlap correction instead of Box2D's full
        contact generation and rigid-body solver [1]

    IEEE References
    ---------------
    [1] Box2D, "Simulation," Box2D Documentation, ver. 3.1.0. [Online].
        Available: https://box2d.org/documentation/md_simulation.html
        [Accessed: Apr. 17, 2026].

    [2] Box2D, "b2Filter Struct Reference," Box2D Documentation, ver. 2.4.1.
        [Online]. Available: https://box2d.org/doc_version_2_4/structb2_filter.html
        [Accessed: Apr. 17, 2026].
*/

/*
    Per-frame flag used to record whether an entity actively tried to move.

    This is a project-specific gameplay heuristic. It does not come from Box2D.
    We use it later to bias separation so that entities with current movement intent
    absorb more of the overlap correction.
*/
static bool g_has_motion_intent[ECS_MAX_ENTITIES];

/*
    Helper describing a detected overlap between two AABBs.

    Box2D does not document this exact AABB MTV helper in the simulation page.
    In this project we use a simple axis-aligned overlap test and resolve along
    the axis of least penetration. This is our simplified narrow-phase response,
    whereas Box2D uses contacts and a rigid-body solver [1].
*/
typedef struct physics_pair_overlap_t {
    bool  hit;
    bool  resolve_x;
    float overlap;
    float sign;
} physics_pair_overlap_t;

/*
    Helper describing how much each body should move during positional correction.
*/
typedef struct physics_pair_split_t {
    float move_a;
    float move_b;
} physics_pair_split_t;

/*
    Stage 0: post-pair tile projection.

    After entity/entity separation, an entity may have been pushed into map geometry.
    This helper projects the rectangle back out of solid tiles using a world query.

    This is conceptually similar to a post-solve correction pass, but it is a local,
    project-specific tile step rather than a Box2D feature.
*/
static void physics_resolve_tile_penetration(int e)
{
    const ComponentMask req =
        (CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL) | CMP_MASK(CMP_PHYS_BODY));

    if ((ecs_mask[e] & req) != req) return;
    if (!cmp_phys_body[e].created) return;

    const float hx = cmp_col[e].hx;
    const float hy = cmp_col[e].hy;
    if (hx <= 0.0f || hy <= 0.0f) return;

    float cx = cmp_pos[e].x;
    float cy = cmp_pos[e].y;

    if (world_resolve_rect_mtv_px(&cx, &cy, hx, hy)) {
        cmp_pos[e].x = cx;
        cmp_pos[e].y = cy;
    }
}

/*
    Stage 1: ensure all eligible ECS entities have a physics-body record.

    This is the closest local equivalent to making sure bodies exist before the
    simulation step. Box2D explicitly notes that bodies must be created before the
    time step if you want collision results for them in that frame [1].
*/
static void physics_prepare_bodies(void)
{
    const ComponentMask req =
        (CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL) | CMP_MASK(CMP_PHYS_BODY));

    for (int e = 0; e < ECS_MAX_ENTITIES; ++e) {
        if (!ecs_alive_idx(e)) continue;
        if ((ecs_mask[e] & req) != req) continue;

        if (!cmp_phys_body[e].created) {
            ecs_phys_body_create_for_entity(e);
        }
    }
}

/*
    Stage 2: collect which entities actively attempted to move this frame.

    This is NOT a Box2D concept. Box2D documents that rigid bodies have position and
    velocity, and that kinematic bodies move according to their velocity [1], but the
    "motion intent" flag here is our own gameplay weighting signal.
*/
static void physics_collect_motion_intent(void)
{
    for (int e = 0; e < ECS_MAX_ENTITIES; ++e) {
        g_has_motion_intent[e] = false;

        if (!ecs_alive_idx(e)) continue;

        const ComponentMask req = (CMP_MASK(CMP_VEL) | CMP_MASK(CMP_PHYS_BODY));
        if ((ecs_mask[e] & req) != req) continue;
        if (!cmp_phys_body[e].created) continue;

        if (cmp_vel[e].x != 0.0f || cmp_vel[e].y != 0.0f) {
            g_has_motion_intent[e] = true;
        }
    }
}

/*
    Stage 3a: move one entity by its per-frame velocity intent.

    Relation to Box2D:
      - Box2D steps the world for one time step and supports sub-steps for accuracy [1].
      - Box2D also defines static, kinematic, and dynamic body types [1].
      - A kinematic body in Box2D moves according to its velocity [1].

    Simplification used here:
      - we directly convert velocity intent into a position delta for this frame
      - we do not run a full rigid-body solver
      - we zero velocity afterwards because in this project velocity is treated as
        frame intent rather than persistent physical state

    This means this stage is best thought of as "apply intended movement" rather than
    "perform a full Box2D-style integration step."
*/
static void physics_move_entity_with_tile_collision(int e, float dt)
{
    const ComponentMask req = (CMP_MASK(CMP_VEL) | CMP_MASK(CMP_PHYS_BODY));
    if ((ecs_mask[e] & req) != req) return;

    cmp_velocity_t*  v  = &cmp_vel[e];
    cmp_phys_body_t* pb = &cmp_phys_body[e];
    if (!pb->created) return;

    switch (pb->type) {
        case PHYS_DYNAMIC:
        case PHYS_KINEMATIC:
            break;
        default:
            return;
    }

    const float dx = v->x * dt;
    const float dy = v->y * dt;

    const ComponentMask tile_req =
        (CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL) | CMP_MASK(CMP_PHYS_BODY));
    const bool can_collide_tiles = ((ecs_mask[e] & tile_req) == tile_req) && pb->created;

    /*
        Tile response is resolved axis-by-axis:
          1) move in X and clamp against tiles
          2) move in Y and clamp against tiles

        This is a common game-style AABB/tile technique. It is not described as such in
        the Box2D simulation docs; Box2D instead handles contacts within its rigid-body
        simulation step [1].
    */
    if (dx != 0.0f) {
        float cx = cmp_pos[e].x + dx;
        float cy = cmp_pos[e].y;
        if (can_collide_tiles) {
            world_resolve_rect_axis_px(&cx, &cy, cmp_col[e].hx, cmp_col[e].hy, true);
        }
        cmp_pos[e].x = cx;
        cmp_pos[e].y = cy;
    }

    if (dy != 0.0f) {
        float cx = cmp_pos[e].x;
        float cy = cmp_pos[e].y + dy;
        if (can_collide_tiles) {
            world_resolve_rect_axis_px(&cx, &cy, cmp_col[e].hx, cmp_col[e].hy, false);
        }
        cmp_pos[e].x = cx;
        cmp_pos[e].y = cy;
    }

    /*
        Important project-specific choice:
        velocity is consumed as frame intent and then cleared.

        In Box2D, body velocity is part of the body's continuous simulated state [1].
        Here it behaves more like a command input for this frame.
    */
    v->x = 0.0f;
    v->y = 0.0f;
}

/*
    Stage 3b: apply intended motion to all movable entities.
*/
static void physics_apply_motion_and_tile_collision(float dt)
{
    for (int e = 0; e < ECS_MAX_ENTITIES; ++e) {
        if (!ecs_alive_idx(e)) continue;
        physics_move_entity_with_tile_collision(e, dt);
    }
}

/*
    Stage 4a: Box2D-style collision filtering test.

    This is the closest match to Box2D in the whole file.
    Box2D's filter data includes categoryBits and maskBits, where the mask states the
    categories a shape accepts for collision [2].

    We also keep the project rule that two static bodies do not need resolution.
    Box2D documents that static bodies do not collide with other static or kinematic
    bodies [1]; our rule here is narrower and only skips static/static pairs.
*/
static bool physics_should_collide(int a, int b)
{
    const cmp_phys_body_t* pa = &cmp_phys_body[a];
    const cmp_phys_body_t* pb = &cmp_phys_body[b];

    if (pa->type == PHYS_STATIC && pb->type == PHYS_STATIC) {
        return false;
    }

    if (pa->category_bits || pa->mask_bits || pb->category_bits || pb->mask_bits) {
        const unsigned int catA = pa->category_bits ? pa->category_bits : 0xFFFFFFFFu;
        const unsigned int mskA = pa->mask_bits     ? pa->mask_bits     : 0xFFFFFFFFu;
        const unsigned int catB = pb->category_bits ? pb->category_bits : 0xFFFFFFFFu;
        const unsigned int mskB = pb->mask_bits     ? pb->mask_bits     : 0xFFFFFFFFu;

        if (((catA & mskB) == 0u) || ((catB & mskA) == 0u)) {
            return false;
        }
    }

    return true;
}

/*
    Stage 4b: compute overlap between two entity AABBs.

    This project uses a simple axis-aligned overlap test. If overlapping, we choose the
    axis of least penetration and compute the sign needed to separate the bodies.

    This is a project-specific simplification relative to Box2D. The Box2D simulation
    docs describe a rigid-body engine with contacts and a solver, not this exact AABB
    MTV helper [1].
*/
static physics_pair_overlap_t physics_compute_pair_overlap(int a, int b)
{
    physics_pair_overlap_t out = {0};

    const float ax  = cmp_pos[a].x;
    const float ay  = cmp_pos[a].y;
    const float bx  = cmp_pos[b].x;
    const float by  = cmp_pos[b].y;
    const float ahx = cmp_col[a].hx;
    const float ahy = cmp_col[a].hy;
    const float bhx = cmp_col[b].hx;
    const float bhy = cmp_col[b].hy;

    const float dx = bx - ax;
    const float dy = by - ay;
    const float px = (ahx + bhx) - fabsf(dx);
    const float py = (ahy + bhy) - fabsf(dy);

    if (px <= 0.0f || py <= 0.0f) {
        return out;
    }

    out.hit = true;
    out.resolve_x = (px < py);
    out.overlap = out.resolve_x ? px : py;
    out.sign = out.resolve_x
        ? (dx >= 0.0f ? 1.0f : -1.0f)
        : (dy >= 0.0f ? 1.0f : -1.0f);

    return out;
}

/*
    Stage 4c: split positional correction between two bodies.

    Relation to Box2D:
      - Box2D documents that static and kinematic bodies behave as if they have
        infinite mass and internally store zero mass and inverse mass [1].
      - Dynamic bodies have finite non-zero mass [1].

    Our simplified interpretation:
      - inv_mass determines how much of the positional correction each body absorbs
      - static bodies contribute zero movement
      - motion intent doubles the weight as a gameplay heuristic

    The motion-intent weighting is NOT from Box2D.
*/
static physics_pair_split_t physics_compute_pair_split(int a, int b, float overlap)
{
    physics_pair_split_t out = {0};

    const cmp_phys_body_t* pa = &cmp_phys_body[a];
    const cmp_phys_body_t* pb = &cmp_phys_body[b];

    float wA = pa->inv_mass;
    float wB = pb->inv_mass;

    if (g_has_motion_intent[a]) wA *= 2.0f;
    if (g_has_motion_intent[b]) wB *= 2.0f;

    if (pa->type == PHYS_STATIC) wA = 0.0f;
    if (pb->type == PHYS_STATIC) wB = 0.0f;

    const float sum = wA + wB;
    if (sum > 0.0f) {
        out.move_a = overlap * (wA / sum);
        out.move_b = overlap * (wB / sum);
    } else {
        /*
            Fallback for degenerate cases where both sides contribute zero weight.
            This fallback is a local project rule.
        */
        out.move_a = overlap * 0.5f;
        out.move_b = overlap * 0.5f;
    }

    return out;
}

/*
    Stage 4d: resolve one overlapping pair by positional correction.

    This is where our system diverges most from Box2D.
    Box2D would handle overlap/contact response through its world step and solver [1].
    Here we simply push the two entities apart along the chosen axis.
*/
static void physics_resolve_pair(int a, int b)
{
    if (!physics_should_collide(a, b)) return;

    const physics_pair_overlap_t overlap = physics_compute_pair_overlap(a, b);
    if (!overlap.hit) return;

    const physics_pair_split_t split =
        physics_compute_pair_split(a, b, overlap.overlap);

    if (overlap.resolve_x) {
        cmp_pos[a].x -= overlap.sign * split.move_a;
        cmp_pos[b].x += overlap.sign * split.move_b;
    } else {
        cmp_pos[a].y -= overlap.sign * split.move_a;
        cmp_pos[b].y += overlap.sign * split.move_b;
    }
}

/*
    Stage 4e: iterative entity/entity solve plus tile re-projection.

    Relation to Box2D:
      - Box2D steps the world with a time step and sub-step count [1]
      - Box2D states that sub-stepping increases accuracy by dividing time into
        smaller increments and allowing contacts to respond with finer detail [1]

    Our simplified analogue:
      - repeat overlap correction several times because resolving one pair can create
        or worsen penetration elsewhere
      - after each pass, re-project against tiles to keep entities out of the map

    This is not the same mechanism as Box2D sub-stepping, but it follows the same
    practical idea that multiple passes improve stability/accuracy [1].
*/
static void physics_solve_entity_overlaps(void)
{
    const ComponentMask req =
        (CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL) | CMP_MASK(CMP_PHYS_BODY));

    for (int iter = 0; iter < 4; ++iter) {
        for (int a = 0; a < ECS_MAX_ENTITIES; ++a) {
            if (!ecs_alive_idx(a)) continue;
            if ((ecs_mask[a] & req) != req) continue;
            if (!cmp_phys_body[a].created) continue;

            for (int b = a + 1; b < ECS_MAX_ENTITIES; ++b) {
                if (!ecs_alive_idx(b)) continue;
                if ((ecs_mask[b] & req) != req) continue;
                if (!cmp_phys_body[b].created) continue;

                physics_resolve_pair(a, b);
            }
        }

        for (int e = 0; e < ECS_MAX_ENTITIES; ++e) {
            if (!ecs_alive_idx(e)) continue;
            physics_resolve_tile_penetration(e);
        }
    }
}

/*
    Top-level physics-lite system step.

    Mapping to Box2D's documented simulation view [1]:

      - Box2D world step:            b2World_Step(world, timeStep, subSteps)
      - This project step:           sys_physics_integrate_impl(dt)

    Internal stage mapping:
      1) physics_prepare_bodies()
         -> local body-registration/setup stage before simulation [1]

      2) physics_collect_motion_intent()
         -> project-specific gameplay bookkeeping (no direct Box2D equivalent)

      3) physics_apply_motion_and_tile_collision(dt)
         -> simplified movement stage using per-frame velocity intent;
            Box2D instead advances rigid bodies inside the world step [1]

      4) physics_solve_entity_overlaps()
         -> simplified iterative positional correction; analogous in spirit to using
            multiple sub-steps/iterations for better stability, but not the same
            algorithm as Box2D's contact solver [1]
*/
void sys_physics_integrate_impl(float dt)
{
    if (!world_has_map()) return;

    physics_prepare_bodies();
    physics_collect_motion_intent();
    physics_apply_motion_and_tile_collision(dt);
    physics_solve_entity_overlaps();
}

SYSTEMS_ADAPT_DT(sys_physics_adapt, sys_physics_integrate_impl)
