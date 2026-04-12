// Phase 01 / graph — step 3 (MST selection) and step 4 (extra loop edges).

#include <stdlib.h>

#include "internal.h"
#include "../../lib/rng.h"

bool dungeon_step3_mst(Dungeon *d) {
    if (!d->edges || d->edge_count == 0 || d->point_count == 0) return true;
    EdgeVec mst;
    build_mst(d->points, d->point_count, d->edges, d->edge_count, &mst);
    d->mst_edges = mst.items;
    d->mst_edge_count = mst.count;
    return true;
}

bool dungeon_step4_extra_edges(Dungeon *d, const DungeonConfig *cfg, uint32_t *rng_state) {
    if (!d->edges || d->edge_count == 0) return true;

    // selected_edges starts as the MST; we then probabilistically re-add a
    // fraction of non-MST Delaunay edges to create loops.
    d->selected_edge_count = d->mst_edge_count;
    d->selected_edges = (Edge *)malloc((size_t)(d->edge_count) * sizeof(Edge));
    if (!d->selected_edges) return false;
    for (int i = 0; i < d->mst_edge_count; ++i) {
        d->selected_edges[i] = d->mst_edges[i];
    }

    // Linear scan for MST membership — edge counts are small (room_count ish)
    for (int i = 0; i < d->edge_count; ++i) {
        Edge e = d->edges[i];
        int a = e.u < e.v ? e.u : e.v;
        int b = e.u < e.v ? e.v : e.u;
        bool in_mst = false;
        for (int j = 0; j < d->mst_edge_count; ++j) {
            Edge me = d->mst_edges[j];
            int ma = me.u < me.v ? me.u : me.v;
            int mb = me.u < me.v ? me.v : me.u;
            if (ma == a && mb == b) {
                in_mst = true;
                break;
            }
        }
        if (in_mst) continue;
        double v = 0.0;
        *rng_state = rng_next(*rng_state, &v);
        if (v < cfg->extra_edge_prob) {
            d->selected_edges[d->selected_edge_count++] = e;
        }
    }
    return true;
}
