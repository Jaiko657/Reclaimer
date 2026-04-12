// Bowyer-Watson Delaunay triangulation. Operates on the input point array
// and emits an edge list; point coordinates are read but not modified. Output
// is deterministic for a given point set, since the downstream MST step is
// stable with respect to edge ordering.

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"

bool tri_vec_push(TriangleVec *v, Triangle t) {
    if (v->count == v->capacity) {
        int new_cap = v->capacity ? v->capacity * 2 : 16;
        Triangle *p = (Triangle *)realloc(v->items, (size_t)new_cap * sizeof(Triangle));
        if (!p) return false;
        v->items = p;
        v->capacity = new_cap;
    }
    v->items[v->count++] = t;
    return true;
}

bool edge_vec_push(EdgeVec *v, Edge e) {
    if (v->count == v->capacity) {
        int new_cap = v->capacity ? v->capacity * 2 : 16;
        Edge *p = (Edge *)realloc(v->items, (size_t)new_cap * sizeof(Edge));
        if (!p) return false;
        v->items = p;
        v->capacity = new_cap;
    }
    v->items[v->count++] = e;
    return true;
}

// Circumcircle for a triangle. Degenerate (colinear) triangles fall back to
// the AABB midpoint; this keeps Bowyer–Watson stable on pathological inputs.
static Triangle make_circumcircle(const Point2D *p0, const Point2D *p1, const Point2D *p2,
                                  int i0, int i1, int i2) {
    double ax = p0->x, ay = p0->y;
    double bx = p1->x, by = p1->y;
    double cx = p2->x, cy = p2->y;

    double d = 2.0 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by));
    double ux, uy;
    if (fabs(d) < 1e-6) {
        double minX = fmin(ax, fmin(bx, cx));
        double maxX = fmax(ax, fmax(bx, cx));
        double minY = fmin(ay, fmin(by, cy));
        double maxY = fmax(ay, fmax(by, cy));
        ux = (minX + maxX) * 0.5;
        uy = (minY + maxY) * 0.5;
    } else {
        double ax2ay2 = ax * ax + ay * ay;
        double bx2by2 = bx * bx + by * by;
        double cx2cy2 = cx * cx + cy * cy;
        ux = (ax2ay2 * (by - cy) + bx2by2 * (cy - ay) + cx2cy2 * (ay - by)) / d;
        uy = (ax2ay2 * (cx - bx) + bx2by2 * (ax - cx) + cx2cy2 * (bx - ax)) / d;
    }
    double dx = ux - ax;
    double dy = uy - ay;
    double r2 = dx * dx + dy * dy;
    Triangle tri;
    tri.i0 = i0; tri.i1 = i1; tri.i2 = i2;
    tri.cx = ux; tri.cy = uy; tri.r2 = r2;
    return tri;
}

void delaunay_triangulate(const Point2D *points, int n_points,
                          TriangleVec *out_tris, EdgeVec *out_edges) {
    out_tris->items = NULL; out_tris->count = out_tris->capacity = 0;
    out_edges->items = NULL; out_edges->count = out_edges->capacity = 0;
    if (n_points < 3) return;

    // Bounding box of the input points — used to size the super-triangle.
    double minX = points[0].x, minY = points[0].y;
    double maxX = points[0].x, maxY = points[0].y;
    for (int i = 1; i < n_points; ++i) {
        if (points[i].x < minX) minX = points[i].x;
        if (points[i].x > maxX) maxX = points[i].x;
        if (points[i].y < minY) minY = points[i].y;
        if (points[i].y > maxY) maxY = points[i].y;
    }
    double dx = maxX - minX;
    double dy = maxY - minY;
    double deltaMax = (dx > dy ? dx : dy);
    if (deltaMax == 0.0) deltaMax = 1.0;
    double midx = (minX + maxX) * 0.5;
    double midy = (minY + maxY) * 0.5;

    // Super-triangle that comfortably contains every input point.
    Point2D p0 = { midx - 20.0 * deltaMax, midy - deltaMax };
    Point2D p1 = { midx, midy + 20.0 * deltaMax };
    Point2D p2 = { midx + 20.0 * deltaMax, midy - deltaMax };

    int total_pts = n_points + 3;
    Point2D *pts = (Point2D *)malloc((size_t)total_pts * sizeof(Point2D));
    if (!pts) return;
    memcpy(pts, points, (size_t)n_points * sizeof(Point2D));
    pts[n_points + 0] = p0;
    pts[n_points + 1] = p1;
    pts[n_points + 2] = p2;
    int i0 = n_points;
    int i1 = n_points + 1;
    int i2 = n_points + 2;

    Triangle super = make_circumcircle(&p0, &p1, &p2, i0, i1, i2);
    tri_vec_push(out_tris, super);

    for (int pi = 0; pi < n_points; ++pi) {
        Point2D p = pts[pi];

        // 1. Collect every triangle whose circumcircle contains p.
        int bad_cap = 16;
        int bad_count = 0;
        Triangle *bad = (Triangle *)malloc((size_t)bad_cap * sizeof(Triangle));
        if (!bad) break;

        for (int ti = 0; ti < out_tris->count; ++ti) {
            Triangle t = out_tris->items[ti];
            double dxp = p.x - t.cx;
            double dyp = p.y - t.cy;
            if (dxp * dxp + dyp * dyp <= t.r2) {
                if (bad_count == bad_cap) {
                    bad_cap *= 2;
                    Triangle *tmp = (Triangle *)realloc(bad, (size_t)bad_cap * sizeof(Triangle));
                    if (!tmp) { free(bad); bad = NULL; break; }
                    bad = tmp;
                }
                bad[bad_count++] = t;
            }
        }
        if (!bad) break;

        // 2. Edges of the polygonal hole = edges that appear in exactly one
        //    bad triangle.
        typedef struct { int a, b; } EdgeTmp;
        int poly_cap = 32;
        int poly_count = 0;
        EdgeTmp *poly = (EdgeTmp *)malloc((size_t)poly_cap * sizeof(EdgeTmp));
        if (!poly) { free(bad); break; }

        for (int bi = 0; bi < bad_count; ++bi) {
            Triangle t = bad[bi];
            EdgeTmp edges[3] = {
                { t.i0, t.i1 },
                { t.i1, t.i2 },
                { t.i2, t.i0 }
            };
            for (int ei = 0; ei < 3; ++ei) {
                EdgeTmp e = edges[ei];
                bool shared = false;
                for (int bj = 0; bj < bad_count && !shared; ++bj) {
                    if (bj == bi) continue;
                    Triangle ot = bad[bj];
                    EdgeTmp oe[3] = {
                        { ot.i0, ot.i1 },
                        { ot.i1, ot.i2 },
                        { ot.i2, ot.i0 }
                    };
                    for (int oi = 0; oi < 3; ++oi) {
                        int a0 = e.a, b0 = e.b;
                        int a1 = oe[oi].a, b1 = oe[oi].b;
                        if ((a0 == a1 && b0 == b1) || (a0 == b1 && b0 == a1)) {
                            shared = true;
                            break;
                        }
                    }
                }
                if (!shared) {
                    if (poly_count == poly_cap) {
                        poly_cap *= 2;
                        EdgeTmp *tmp = (EdgeTmp *)realloc(poly, (size_t)poly_cap * sizeof(EdgeTmp));
                        if (!tmp) { shared = true; break; }
                        poly = tmp;
                    }
                    poly[poly_count++] = e;
                }
            }
        }

        // 3. Remove bad triangles from the working set.
        int write = 0;
        for (int ti = 0; ti < out_tris->count; ++ti) {
            Triangle t = out_tris->items[ti];
            bool is_bad = false;
            for (int bi = 0; bi < bad_count; ++bi) {
                Triangle bt = bad[bi];
                if (bt.i0 == t.i0 && bt.i1 == t.i1 && bt.i2 == t.i2) {
                    is_bad = true;
                    break;
                }
            }
            if (!is_bad) {
                out_tris->items[write++] = t;
            }
        }
        out_tris->count = write;

        // 4. Re-triangulate the hole by fanning around p.
        for (int i = 0; i < poly_count; ++i) {
            int a = poly[i].a;
            int b = poly[i].b;
            Triangle nt = make_circumcircle(&pts[a], &pts[b], &p, a, b, pi);
            tri_vec_push(out_tris, nt);
        }

        free(poly);
        free(bad);
    }

    // Strip any triangle that still references a super-triangle vertex.
    int w = 0;
    for (int i = 0; i < out_tris->count; ++i) {
        Triangle t = out_tris->items[i];
        if (t.i0 >= n_points || t.i1 >= n_points || t.i2 >= n_points) {
            continue;
        }
        out_tris->items[w++] = t;
    }
    out_tris->count = w;

    // Deduplicate edges across the remaining triangles. We keep insertion
    // order rather than sorting — the MST step is order-stable.
    int edge_set_cap = out_tris->count * 3;
    int edge_set_count = 0;
    int *edge_keys = (int *)malloc((size_t)edge_set_cap * 2 * sizeof(int));
    if (!edge_keys) {
        free(pts);
        return;
    }

    for (int i = 0; i < out_tris->count; ++i) {
        Triangle t = out_tris->items[i];
        int pairs[3][2] = {
            { t.i0, t.i1 },
            { t.i1, t.i2 },
            { t.i2, t.i0 }
        };
        for (int p = 0; p < 3; ++p) {
            int a = pairs[p][0];
            int b = pairs[p][1];
            int aa = a < b ? a : b;
            int bb = a < b ? b : a;
            int k;
            for (k = 0; k < edge_set_count; ++k) {
                if (edge_keys[2*k] == aa && edge_keys[2*k+1] == bb) break;
            }
            if (k == edge_set_count) {
                if (edge_set_count == edge_set_cap) {
                    int new_cap = edge_set_cap * 2;
                    int *tmp = (int *)realloc(edge_keys, (size_t)new_cap * 2 * sizeof(int));
                    if (!tmp) { free(edge_keys); free(pts); return; }
                    edge_keys = tmp;
                    edge_set_cap = new_cap;
                }
                edge_keys[2*edge_set_count] = aa;
                edge_keys[2*edge_set_count+1] = bb;
                Edge e = { aa, bb };
                edge_vec_push(out_edges, e);
                edge_set_count++;
            }
        }
    }

    free(edge_keys);
    free(pts);
}

// Prim's MST over an explicit edge set (the Delaunay result). The point
// positions are used purely to compute edge lengths.
void build_mst(const Point2D *pts, int n_pts, const Edge *edges, int edge_count,
               EdgeVec *out_mst) {
    out_mst->items = NULL;
    out_mst->count = out_mst->capacity = 0;
    if (n_pts <= 0) return;
    bool *in_tree = (bool *)calloc((size_t)n_pts, sizeof(bool));
    if (!in_tree) return;
    in_tree[0] = true;

    while (out_mst->count < n_pts - 1) {
        int best_idx = -1;
        double best_d2 = HUGE_VAL;
        for (int i = 0; i < edge_count; ++i) {
            Edge e = edges[i];
            bool uIn = in_tree[e.u];
            bool vIn = in_tree[e.v];
            // Skip edges inside the tree and edges fully outside it.
            if ((uIn && vIn) || (!uIn && !vIn)) continue;
            Point2D u = pts[e.u];
            Point2D v = pts[e.v];
            double dx = u.x - v.x;
            double dy = u.y - v.y;
            double d2 = dx * dx + dy * dy;
            if (d2 < best_d2) {
                best_d2 = d2;
                best_idx = i;
            }
        }
        if (best_idx < 0) break;
        Edge best = edges[best_idx];
        edge_vec_push(out_mst, best);
        in_tree[best.u] = true;
        in_tree[best.v] = true;
    }

    free(in_tree);
}

bool room_intersect(const Room *a, const Room *b) {
    return !(
        room_x_min(a) >= room_x_max(b) ||
        room_x_max(a) <= room_x_min(b) ||
        room_y_min(a) >= room_y_max(b) ||
        room_y_max(a) <= room_y_min(b)
    );
}
