#include "engine/services/effects/effects_internal.h"
#include "engine/ecs/core/ecs_core.h"

#include <math.h>

typedef struct {
    bool active;
    ecs_entity_t entity;
    float duration_sec;
    float age_sec;
    float amplitude_px;
    float frequency_hz;
} fx_entity_shake_t;

static fx_entity_shake_t g_entity_shakes[FX_MAX_ENTITY_SHAKES];
static const float k_two_pi = 6.28318530718f;

static void fx_entity_shake_remove_at(size_t idx)
{
    if (idx >= FX_MAX_ENTITY_SHAKES) return;
    g_entity_shakes[idx] = (fx_entity_shake_t){0};
}

bool fx_entity_shake_start(ecs_entity_t entity, float duration_sec, float amplitude_px, float frequency_hz)
{
    if (!ecs_alive_handle(entity)) return false;
    if (duration_sec <= 0.0f || amplitude_px <= 0.0f || frequency_hz <= 0.0f) return false;

    for (size_t i = 0; i < FX_MAX_ENTITY_SHAKES; ++i) {
        fx_entity_shake_t* fx = &g_entity_shakes[i];
        if (fx->active && fx->entity.idx == entity.idx && fx->entity.gen == entity.gen) {
            fx->duration_sec = duration_sec;
            fx->age_sec = 0.0f;
            fx->amplitude_px = amplitude_px;
            fx->frequency_hz = frequency_hz;
            return true;
        }
    }

    for (size_t i = 0; i < FX_MAX_ENTITY_SHAKES; ++i) {
        fx_entity_shake_t* fx = &g_entity_shakes[i];
        if (fx->active) continue;
        *fx = (fx_entity_shake_t){
            .active = true,
            .entity = entity,
            .duration_sec = duration_sec,
            .age_sec = 0.0f,
            .amplitude_px = amplitude_px,
            .frequency_hz = frequency_hz,
        };
        return true;
    }

    return false;
}

void fx_entity_shakes_tick(float dt)
{
    if (dt < 0.0f) dt = 0.0f;

    for (size_t i = 0; i < FX_MAX_ENTITY_SHAKES; ++i) {
        fx_entity_shake_t* fx = &g_entity_shakes[i];
        if (!fx->active) continue;
        if (!ecs_alive_handle(fx->entity) || fx->duration_sec <= 0.0f) {
            fx_entity_shake_remove_at(i);
            continue;
        }

        fx->age_sec += dt;
        if (fx->age_sec >= fx->duration_sec) {
            fx_entity_shake_remove_at(i);
        }
    }
}

bool fx_entity_shake_offset(ecs_entity_t entity, float* out_dx, float* out_dy)
{
    if (out_dx) *out_dx = 0.0f;
    if (out_dy) *out_dy = 0.0f;
    if (!ecs_alive_handle(entity)) return false;

    for (size_t i = 0; i < FX_MAX_ENTITY_SHAKES; ++i) {
        const fx_entity_shake_t* fx = &g_entity_shakes[i];
        if (!fx->active) continue;
        if (fx->entity.idx != entity.idx || fx->entity.gen != entity.gen) continue;
        if (fx->duration_sec <= 0.0f) return false;

        float t = fx->age_sec / fx->duration_sec;
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
        float envelope = 1.0f - t;
        float omega_t = k_two_pi * fx->frequency_hz * fx->age_sec;
        if (out_dx) *out_dx = sinf(omega_t) * fx->amplitude_px * envelope;
        if (out_dy) *out_dy = cosf(omega_t * 1.37f) * fx->amplitude_px * 0.35f * envelope;
        return true;
    }

    return false;
}
