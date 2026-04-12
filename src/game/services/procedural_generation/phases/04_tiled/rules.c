// Phase 04 / rules — fix-corners rewrite rules applied to the wall layer.
// Each rule is a condition on a 3x3 neighbourhood (N, S, E, W, NW, NE, SW, SE)
// and a replacement centre value. We iterate to a fixed point so later rules
// can feed on earlier replacements.

#include <stdlib.h>

#include "internal.h"

static int apply_rules_once(const int *src, int *dst, int w, int h) {
    const int OUT = -1;
    int len = w * h;
    int changed = 0;

    for (int i = 0; i < len; ++i) {
        int C = src[i];
        int col = i % w;
        int row = i / w;
        int N  = row > 0      ? src[i - w]     : OUT;
        int S  = row < h - 1  ? src[i + w]     : OUT;
        int E  = col < w - 1  ? src[i + 1]     : OUT;
        int W  = col > 0      ? src[i - 1]     : OUT;
        int NW = (row > 0 && col > 0)         ? src[i - w - 1] : OUT;
        int NE = (row > 0 && col < w - 1)     ? src[i - w + 1] : OUT;
        int SW = (row < h - 1 && col > 0)     ? src[i + w - 1] : OUT;
        int SE = (row < h - 1 && col < w - 1) ? src[i + w + 1] : OUT;
        (void)SW; (void)SE; /* computed for symmetry with NW/NE; no current rule uses them */

        int newv = C;

        if (C == 6 && N == 76 && S == 76 && E == 6) {
            newv = 224;
        } else if (C == 6 && N == 84 && S == 84 && W == 6) {
            newv = 232;
        } else if (C == 6 && E == 6 && S == 76 && W == 6) {
            newv = 4;
        } else if (C == 6 && E == 6 && S == 84 && W == 6) {
            newv = 8;
        } else if (C == 6 && W == 0 && S == 76 && E == 6) {
            newv = 3;
        } else if (C == 6 && W == 6 && S == 84 && E == 0) {
            newv = 9;
        } else if (C == 6 && N == 76 && W == 6 && E == 6) {
            newv = 374;
        } else if (C == 6 && N == 84 && W == 6 && E == 6) {
            newv = 378;
        } else if (C == 6 && N == 84 && (W == 6 || W == 342)) {
            newv = 379;
        } else if (C == 6 && N == 76 && (E == 6 || E == 336)) {
            newv = 373;
        } else if (C == 76 &&
                   (N == 76 || N == 3 || N == 4 || N == 224) &&
                   W == 6) {
            newv = 40;
        } else if (C == 84 &&
                   (N == 84 || N == 8 || N == 9 || N == 232) &&
                   E == 6) {
            newv = 46;
        } else if (C == 76 && N == 0 && (S == 6 || S == 224) && W == 6) {
            newv = 336;
        } else if (C == 76 && S == 76 && W == 6) {
            newv = 336;
        } else if (C == 84 && N == 0 && E == 6 && (S == 6 || S == 232)) {
            newv = 342;
        } else if (C == 84 && S == 84 && E == 6) {
            newv = 342;
        } else if (C == 84 && E == 373 && NE == 336) {
            newv = 0;
        } else if (C == 76 && W == 379 && NW == 342) {
            newv = 0;
        }

        if (newv != C) {
            dst[i] = newv;
            changed = 1;
        } else {
            dst[i] = C;
        }
    }

    return changed;
}

void tiled_fix_corners_pass(int *wall_layer, int w, int h) {
    int len = w * h;
    int *current = (int *)malloc((size_t)len * sizeof(int));
    int *next = (int *)malloc((size_t)len * sizeof(int));
    if (!current || !next) {
        free(current); free(next);
        return;
    }
    for (int i = 0; i < len; ++i) current[i] = wall_layer[i];
    for (;;) {
        int changed = apply_rules_once(current, next, w, h);
        if (!changed) break;
        int *tmp = current;
        current = next;
        next = tmp;
    }
    for (int i = 0; i < len; ++i) {
        wall_layer[i] = current[i];
    }
    free(current);
    free(next);
}
