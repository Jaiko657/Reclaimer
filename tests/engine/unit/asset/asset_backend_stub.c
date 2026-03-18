#include "engine/core/asset/asset_backend.h"
#include "asset_backend_stub.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

struct gfx_texture {
    uint32_t id;
    int width;
    int height;
};

static int g_load_count;
static int g_unload_count;
static int g_reload_count;
static int g_reload_begin_count;
static int g_reload_end_count;
static uint32_t g_next_id;
static bool g_next_load_fail;
static bool g_texture_size_fail;
static bool g_force_dimensions;
static int g_forced_width;
static int g_forced_height;

void asset_backend_stub_reset(void)
{
    g_load_count = 0;
    g_unload_count = 0;
    g_reload_count = 0;
    g_reload_begin_count = 0;
    g_reload_end_count = 0;
    g_next_id = 1;
    g_next_load_fail = false;
    g_texture_size_fail = false;
    g_force_dimensions = false;
    g_forced_width = 0;
    g_forced_height = 0;
}

void asset_backend_stub_fail_next_load(void)
{
    g_next_load_fail = true;
}

int asset_backend_stub_load_count(void)
{
    return g_load_count;
}

int asset_backend_stub_unload_count(void)
{
    return g_unload_count;
}

int asset_backend_stub_reload_count(void)
{
    return g_reload_count;
}

int asset_backend_stub_reload_begin_count(void)
{
    return g_reload_begin_count;
}

int asset_backend_stub_reload_end_count(void)
{
    return g_reload_end_count;
}

void asset_backend_stub_fail_texture_size(bool should_fail)
{
    g_texture_size_fail = should_fail;
}

void asset_backend_stub_force_texture_dimensions(int width, int height)
{
    g_force_dimensions = true;
    g_forced_width = width;
    g_forced_height = height;
}

void asset_backend_stub_clear_forced_texture_dimensions(void)
{
    g_force_dimensions = false;
    g_forced_width = 0;
    g_forced_height = 0;
}

gfx_texture* asset_backend_load_texture(const char* path)
{
    if (g_next_load_fail) {
        g_next_load_fail = false;
        return NULL;
    }
    gfx_texture* tex = (gfx_texture*)malloc(sizeof(*tex));
    if (!tex) return NULL;
    tex->id = g_next_id++;
    if (g_force_dimensions) {
        tex->width = g_forced_width;
        tex->height = g_forced_height;
    } else {
        tex->width = path ? (int)strlen(path) : 0;
        tex->height = tex->width;
    }
    g_load_count++;
    (void)path;
    return tex;
}

void asset_backend_unload_texture(gfx_texture* tex)
{
    if (!tex) return;
    g_unload_count++;
    free(tex);
}

bool asset_backend_texture_size(const gfx_texture* tex, int* out_w, int* out_h)
{
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (!tex) return false;
    if (g_texture_size_fail) return false;
    if (out_w) *out_w = tex->width;
    if (out_h) *out_h = tex->height;
    return true;
}

void asset_backend_debug_info(const gfx_texture* tex, AssetBackendDebugInfo* out)
{
    if (!out) return;
    out->id = tex ? tex->id : 0;
    out->width = tex ? tex->width : 0;
    out->height = tex ? tex->height : 0;
}

void asset_backend_reload_all_begin(void)
{
    g_reload_begin_count++;
}

void asset_backend_reload_texture(gfx_texture* tex, const char* path)
{
    (void)path;
    if (!tex) return;
    g_reload_count++;
    tex->width = tex->height = tex->width + 1;
}

void asset_backend_reload_all_end(void)
{
    g_reload_end_count++;
}
