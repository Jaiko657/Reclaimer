#pragma once

#include <stdbool.h>

#include "engine/renderer/renderer.h"

#if DEBUG_BUILD
void asset_debug_overlay_set(bool v);
bool asset_debug_overlay_get(void);
void asset_debug_overlay_draw(const render_view_t* view);
void asset_debug_overlay_layer(const render_view_t* view, void* data);
#else
static inline void asset_debug_overlay_set(bool v) { (void)v; }
static inline bool asset_debug_overlay_get(void) { return false; }
static inline void asset_debug_overlay_draw(const render_view_t* view) { (void)view; }
#endif
