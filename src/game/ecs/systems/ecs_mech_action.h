#pragma once

/* Mech action system: handles mech attack actions after FSM state is determined.
   Runs at priority 64, after FSM (62) but before nav_plan (63).
*/
