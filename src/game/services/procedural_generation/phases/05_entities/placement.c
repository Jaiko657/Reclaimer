// Phase-05 orchestrator — stitches together player / mech / security /

#include "internal.h"

#include <stdlib.h>
#include <string.h>

void placement_free(Placement *p) {
    if (!p) return;
    free(p->entities);
    free(p->mech_trim);
    free(p->mech_containers);
    free(p->walls_patch);
    memset(p, 0, sizeof(*p));
}

bool place_entities(Dungeon *d, const Areas *areas,
                    const PlacementOpts *opts, Placement *out) {
    memset(out, 0, sizeof(*out));
    out->enabled = opts && opts->enabled;
    if (!out->enabled) return true;

    if (!d || !d->tiled_walls || !d->tiled_background) return true;
    if (!areas || !areas->rooms || areas->room_count == 0) return true;
    if (!areas->room_meta) return true;

    PlaceCtx ctx;
    if (!place_ctx_build(&ctx, d, areas)) return false;

    PlacementRng rng;
    placement_rng_init(&rng, opts->seed);

    BlockedCells blocked;
    place_build_blocked_wall_cells(d, areas, &blocked);

    // Player first.
    place_emit_player(&ctx, &rng, out);

    // Mech alcove + security system chain.
    char mech_name[64] = {0};
    MechSpot mech;
    bool has_mech = place_choose_mech_spot(&ctx, &blocked, &mech);
    if (has_mech) {
        if (!place_emit_mech(d, &ctx, &mech, &blocked, out, mech_name, sizeof(mech_name))) {
            has_mech = false;
        }
    }

    char security_name[64] = {0};
    if (has_mech) {
        place_emit_security(&ctx, &mech, &blocked, mech_name, out, security_name, sizeof(security_name));
    }

    // Thieves go next, before drones.
    place_emit_thieves(&ctx, &rng, opts, out);

    // Drones require a security system to chain reports through.
    if (security_name[0] != '\0') {
        place_emit_drones(&ctx, &blocked, opts, &rng, security_name, out);
    }

    // Heat-exchanger objectives use the same back-wall search as drones; share
    // the blocked-cell set so they never claim a tile a drone node took.
    place_emit_heat_exchangers(&ctx, &blocked, opts, &rng, out);

    blocked_free(&blocked);
    place_ctx_free(&ctx);
    return true;
}
