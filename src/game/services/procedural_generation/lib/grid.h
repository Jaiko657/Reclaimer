// Grid2D class (out-of-bounds reads return CELL_NONE; OOB writes are no-ops).
#ifndef LIB_GRID_H
#define LIB_GRID_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CELL_NONE = 0,
    CELL_ROOM = 1,
    CELL_HALL = 2,
} CellType;

typedef struct {
    int width;
    int height;
    uint8_t *cells; // width * height entries (values from CellType)
} Grid2D;

static inline bool grid_in_bounds(const Grid2D *g, int x, int y) {
    return x >= 0 && y >= 0 && x < g->width && y < g->height;
}

static inline CellType grid_get(const Grid2D *g, int x, int y) {
    if (!grid_in_bounds(g, x, y)) return CELL_NONE;
    size_t idx = (size_t)y * (size_t)g->width + (size_t)x;
    return (CellType)g->cells[idx];
}

static inline void grid_set(Grid2D *g, int x, int y, CellType value) {
    if (!grid_in_bounds(g, x, y)) return;
    size_t idx = (size_t)y * (size_t)g->width + (size_t)x;
    g->cells[idx] = (uint8_t)value;
}

#ifdef __cplusplus
}
#endif

#endif // LIB_GRID_H
