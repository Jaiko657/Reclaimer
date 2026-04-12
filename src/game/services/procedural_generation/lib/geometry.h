// Lightweight geometric primitives shared by the room-placement, Delaunay
// triangulation, and MST phases.
#ifndef LIB_GEOMETRY_H
#define LIB_GEOMETRY_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double x;
    double y;
} Point2D;

typedef struct {
    int x;
    int y;
    int w;
    int h;
} Room;

typedef struct {
    int u;
    int v;
} Edge;

// Triangle with cached circumcircle (cx, cy, r2). i0/i1/i2 index into a
// parallel Point2D array maintained by the triangulator.
typedef struct {
    int i0, i1, i2;
    double cx, cy, r2;
} Triangle;

// Tile coordinate used by pathfinding to record visited cells along a hallway.
typedef struct {
    int x;
    int y;
} CellPos;

// A carved hallway, stored as an ordered list of tile positions from start to
// end (inclusive on both ends).
typedef struct {
    CellPos *cells;
    int length;
} Path;

#ifdef __cplusplus
}
#endif

#endif // LIB_GEOMETRY_H
