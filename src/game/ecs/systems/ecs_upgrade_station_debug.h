#pragma once

#include <stdbool.h>

#if DEBUG_BUILD
void upgrade_station_log_set_enabled(bool enabled);
bool upgrade_station_log_get_enabled(void);
#else
static inline void upgrade_station_log_set_enabled(bool enabled) { (void)enabled; }
static inline bool upgrade_station_log_get_enabled(void) { return false; }
#endif
