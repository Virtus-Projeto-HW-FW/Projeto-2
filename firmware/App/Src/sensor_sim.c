/**
 * @file sensor_sim.c
 * @brief Simulated sensor acquisition. See sensor_sim.h.
 * @author Project team
 * @date 2026-12-11
 * @version 1.0
 */
#include "sensor_sim.h"

#define SENSOR_SIM_DEFAULT_SEED 0x2F6E2B1U

/** @brief xorshift32 step; maps the top 24 bits to a float in [0, 1). */
static float next_unit(sensor_sim_t *sim)
{
    uint32_t x = sim->rng_state;
    x ^= x << 13U;
    x ^= x >> 17U;
    x ^= x << 5U;
    sim->rng_state = x;
    return (float)(x >> 8U) * (1.0F / 16777216.0F);
}

static float next_in_range(sensor_sim_t *sim, float min, float max)
{
    return min + ((max - min) * next_unit(sim));
}

status_t sensor_sim_update(sensor_sim_t *sim)
{
    if (sim == NULL) {
        return STATUS_INVALID_ARGUMENT;
    }
    sim->latest.current = next_in_range(sim, SENSOR_SIM_CURRENT_MIN, SENSOR_SIM_CURRENT_MAX);
    sim->latest.temperature = next_in_range(sim, SENSOR_SIM_TEMPERATURE_MIN, SENSOR_SIM_TEMPERATURE_MAX);
    sim->latest.photodetector1 = next_in_range(sim, SENSOR_SIM_PHOTODETECTOR_MIN, SENSOR_SIM_PHOTODETECTOR_MAX);
    sim->latest.photodetector2 = next_in_range(sim, SENSOR_SIM_PHOTODETECTOR_MIN, SENSOR_SIM_PHOTODETECTOR_MAX);
    return STATUS_OK;
}

status_t sensor_sim_init(sensor_sim_t *sim, uint32_t seed)
{
    if (sim == NULL) {
        return STATUS_INVALID_ARGUMENT;
    }
    sim->rng_state = (seed != 0U) ? seed : SENSOR_SIM_DEFAULT_SEED;
    return sensor_sim_update(sim);
}

status_t sensor_sim_latest(const sensor_sim_t *sim, protocol_sensors_t *sensors)
{
    if ((sim == NULL) || (sensors == NULL)) {
        return STATUS_INVALID_ARGUMENT;
    }
    *sensors = sim->latest;
    return STATUS_OK;
}
