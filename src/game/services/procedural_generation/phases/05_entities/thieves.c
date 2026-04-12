// Thief placement — one per deadend room, ordered by distance-from-start
// (farthest first) then by room id for stable tie-breaking

#include "internal.h"

#include <stdio.h>
#include <stdlib.h>

typedef struct { int room_id; int distance; } DeadendEntry;

static int cmp_deadend(const void *va, const void *vb) {
    const DeadendEntry *a = (const DeadendEntry *)va;
    const DeadendEntry *b = (const DeadendEntry *)vb;
    if (b->distance != a->distance) return b->distance - a->distance;
    return a->room_id - b->room_id;
}

void place_emit_thieves(const PlaceCtx *ctx, PlacementRng *rng,
                        const PlacementOpts *opts, Placement *out) {
    const Areas *areas = ctx->areas;
    if (!areas->room_meta) return;

    int cap = 16, count = 0;
    DeadendEntry *entries = (DeadendEntry *)malloc(sizeof(DeadendEntry) * (size_t)cap);
    if (!entries) return;
    for (int i = 0; i < areas->room_meta_count; ++i) {
        const RoomMeta *m = &areas->room_meta[i];
        if (m->area_type != AREA_TYPE_DEADEND) continue;
        if (count == cap) {
            cap *= 2;
            DeadendEntry *ne = (DeadendEntry *)realloc(entries, sizeof(DeadendEntry) * (size_t)cap);
            if (!ne) { free(entries); return; }
            entries = ne;
        }
        entries[count].room_id = i;
        entries[count].distance = m->distance_from_start;
        count++;
    }
    if (count == 0) { free(entries); return; }

    qsort(entries, (size_t)count, sizeof(DeadendEntry), cmp_deadend);

    int budget = opts->max_thieves < 0 ? count
        : (opts->max_thieves < count ? opts->max_thieves : count);

    int placed = 0;
    for (int i = 0; i < count && placed < budget; ++i) {
        PlaceTile spot;
        if (!place_pick_floor_tile_in_room(entries[i].room_id, ctx, rng, NULL, 0, 0, &spot)) continue;
        PlacedEntity *e = placement_push_entity(out);
        if (!e) break;
        snprintf(e->name, sizeof(e->name), "thief_room_%d", entries[i].room_id);
        snprintf(e->prefab, sizeof(e->prefab), "%s", PREFAB_THIEF);
        e->x = spot.x * 32.0 + 8.0;
        e->y = spot.y * 32.0 + 16.0;
        e->w = 16;
        e->h = 16;
        placed++;
    }
    free(entries);
    out->thief_count = placed;
}
