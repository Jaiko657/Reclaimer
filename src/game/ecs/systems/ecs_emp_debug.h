#pragma once

#include <stdbool.h>

#if DEBUG_BUILD
void emp_log_set_enabled(bool enabled);
bool emp_log_get_enabled(void);
#else
static inline void emp_log_set_enabled(bool enabled) { (void)enabled; }
static inline bool emp_log_get_enabled(void) { return false; }
#endif
