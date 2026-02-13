#pragma once
#include <stdbool.h>

typedef struct render_view_t render_view_t;
typedef void (*renderer_ui_layer_fn)(const render_view_t* view, void* data);
typedef void (*renderer_overlay_layer_fn)(const render_view_t* view, void* data);

void renderer_ui_registry_init(void);
void renderer_ui_register_layer(renderer_ui_layer_fn fn, void* data, int order);
void renderer_overlay_registry_init(void);
void renderer_overlay_register_layer(renderer_overlay_layer_fn fn, void* data, int order);

// Creates the window and sets target fps.
bool renderer_init(int width, int height, const char* title, int target_fps);
bool renderer_bind_world_map(void);
void renderer_unload_tiled_map(void);
void renderer_shutdown(void);
bool renderer_screen_to_world(float screen_x, float screen_y, float* out_x, float* out_y);

#if DEBUG_BUILD
void renderer_set_ecs_colliders(bool v);
bool renderer_get_ecs_colliders(void);
void renderer_set_phys_colliders(bool v);
bool renderer_get_phys_colliders(void);
void renderer_set_static_colliders(bool v);
bool renderer_get_static_colliders(void);
void renderer_set_areas(bool v);
bool renderer_get_areas(void);
void renderer_set_triggers(bool v);
bool renderer_get_triggers(void);
void renderer_set_room_graph(bool v);
bool renderer_get_room_graph(void);
void renderer_set_nav_cost_grid(bool v);
bool renderer_get_nav_cost_grid(void);
void renderer_set_fps_overlay(bool v);
bool renderer_get_fps_overlay(void);

void debug_command_register_renderer(void);
#else
static inline void renderer_set_ecs_colliders(bool v)    { (void)v; }
static inline bool renderer_get_ecs_colliders(void)      { return false; }
static inline void renderer_set_phys_colliders(bool v)   { (void)v; }
static inline bool renderer_get_phys_colliders(void)     { return false; }
static inline void renderer_set_static_colliders(bool v) { (void)v; }
static inline bool renderer_get_static_colliders(void)   { return false; }
static inline void renderer_set_areas(bool v)            { (void)v; }
static inline bool renderer_get_areas(void)              { return false; }
static inline void renderer_set_triggers(bool v)         { (void)v; }
static inline bool renderer_get_triggers(void)           { return false; }
static inline void renderer_set_room_graph(bool v)       { (void)v; }
static inline bool renderer_get_room_graph(void)         { return false; }
static inline void renderer_set_nav_cost_grid(bool v)    { (void)v; }
static inline bool renderer_get_nav_cost_grid(void)      { return false; }
static inline void renderer_set_fps_overlay(bool v)      { (void)v; }
static inline bool renderer_get_fps_overlay(void)        { return false; }

static inline void debug_command_register_renderer(void) {}
#endif
