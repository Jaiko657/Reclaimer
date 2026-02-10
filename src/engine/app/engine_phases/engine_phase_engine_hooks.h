#pragma once

// Register engine-owned lifecycle hooks into engine phases.
// Call once during engine bootstrap before game hook registration.
void engine_phase_register_engine_hooks(void);
