
#include "decorations.h"
#include "internal.h"

#include <stdlib.h>
#include <string.h>

void decorations_free(Decorations *d) {
    if (!d) return;
    free(d->computers.data);
    free(d->teaching.data);
    free(d->boxes.data);
    free(d->bins.data);
    free(d->screens);
    memset(d, 0, sizeof(*d));
}

void place_decorations(const Dungeon *dungeon,
                       const Areas *areas,
                       const Placement *placement,
                       uint32_t seed,
                       Decorations *out) {
    if (!dungeon || !dungeon->tiled_walls || !areas || !out) return;

    DecoState s;
    deco_state_init(&s, dungeon, areas, placement, seed, out);

    deco_place_large_teaching(&s);
    deco_place_large_computers(&s);
    deco_place_standard_teaching(&s);
    deco_place_standard_computers(&s);
    deco_place_boxes(&s);
    deco_place_screens(&s);
    deco_place_side_computers(&s);
    deco_place_bins(&s);

    deco_state_free(&s);
}
