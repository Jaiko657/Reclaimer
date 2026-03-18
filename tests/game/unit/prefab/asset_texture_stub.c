#include "engine/core/asset/asset.h"

tex_handle_t asset_acquire_texture(const char* path)
{
    (void)path;
    return (tex_handle_t){.idx = 1, .gen = 1};
}

void asset_release_texture(tex_handle_t h)
{
    (void)h;
}

bool asset_texture_valid(tex_handle_t h)
{
    return h.idx != 0;
}
