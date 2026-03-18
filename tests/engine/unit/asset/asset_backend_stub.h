#pragma once
#include <stdbool.h>

void asset_backend_stub_reset(void);
int asset_backend_stub_load_count(void);
int asset_backend_stub_unload_count(void);
int asset_backend_stub_reload_count(void);
int asset_backend_stub_reload_begin_count(void);
int asset_backend_stub_reload_end_count(void);
void asset_backend_stub_fail_next_load(void);
void asset_backend_stub_fail_texture_size(bool should_fail);
void asset_backend_stub_force_texture_dimensions(int width, int height);
void asset_backend_stub_clear_forced_texture_dimensions(void);
