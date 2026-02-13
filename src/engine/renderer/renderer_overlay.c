#include "engine/renderer/renderer_internal.h"
#include "engine/renderer/renderer.h"
#include "engine/utils/dynarray.h"

#if DEBUG_BUILD

typedef struct {
    renderer_overlay_layer_fn fn;
    void* data;
    int order;
} renderer_overlay_layer_t;

static DA(renderer_overlay_layer_t) g_overlay_layers = {0};

static void sort_overlay_layers(void)
{
    size_t n = g_overlay_layers.size;
    for (size_t i = 1; i < n; ++i) {
        renderer_overlay_layer_t key = g_overlay_layers.data[i];
        size_t j = i;
        while (j > 0 && g_overlay_layers.data[j - 1].order > key.order) {
            g_overlay_layers.data[j] = g_overlay_layers.data[j - 1];
            --j;
        }
        g_overlay_layers.data[j] = key;
    }
}

void renderer_overlay_registry_init(void)
{
    DA_CLEAR(&g_overlay_layers);
}

void renderer_overlay_register_layer(renderer_overlay_layer_fn fn, void* data, int order)
{
    if (!fn) return;
    renderer_overlay_layer_t entry = { .fn = fn, .data = data, .order = order };
    DA_APPEND(&g_overlay_layers, entry);
    sort_overlay_layers();
}

void renderer_draw_debug_overlays(const render_view_t* view)
{
    for (size_t i = 0; i < g_overlay_layers.size; ++i) {
        renderer_overlay_layer_t entry = g_overlay_layers.data[i];
        entry.fn(view, entry.data);
    }
}

#else

void renderer_overlay_registry_init(void) {}
void renderer_overlay_register_layer(renderer_overlay_layer_fn fn, void* data, int order)
{
    (void)fn;
    (void)data;
    (void)order;
}

void renderer_draw_debug_overlays(const render_view_t* view)
{
    (void)view;
}

#endif
