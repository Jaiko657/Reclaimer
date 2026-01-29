#if DEBUG_BUILD

#include "engine/debug/debug_str/debug_str_engine_register_all.h"

void debug_str_register_pos(void); // in debug_str_pos.c
void debug_str_register_vel(void); // in debug_str_vel.c
void debug_str_register_phys_body(void); // in debug_str_phys_body.c
void debug_str_register_spr(void); // in debug_str_spr.c
void debug_str_register_anim(void); // in debug_str_anim.c
void debug_str_register_col(void); // in debug_str_col.c
void debug_str_register_trigger(void); // in debug_str_trigger.c
void debug_str_register_billboard(void); // in debug_str_billboard.c
void debug_str_register_name(void); // in debug_str_name.c

void debug_str_engine_register_all(void)
{
    debug_str_register_pos();
    debug_str_register_vel();
    debug_str_register_phys_body();
    debug_str_register_spr();
    debug_str_register_anim();
    debug_str_register_col();
    debug_str_register_trigger();
    debug_str_register_billboard();
    debug_str_register_name();
}

#endif
