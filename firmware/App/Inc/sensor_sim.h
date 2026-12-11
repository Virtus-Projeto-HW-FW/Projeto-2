/**
 * @file sensor_sim.h
 * @brief Simulated sensor acquisition (placeholder for the physical sensors).
 * @author Project team
 * @date 2026-12-11
 * @version 1.0
 *
 * @note Project-specific and hardware independent. Values are
 *       pseudo-random and bounded by the SENSOR_SIM_*_MIN/MAX ranges below.
 *       Those ranges only bound the simulation: they are NOT operating
 *       limits of the equipment. Units are not defined by the protocol
 *       contract; the simulation nominally uses mA, degC and mW.
 *       Replace this module (keeping the latest-measurements structure) when
 *       real acquisition is implemented.
 */
#ifndef SENSOR_SIM_H
#define SENSOR_SIM_H

#include "protocol.h"

#define SENSOR_SIM_CURRENT_MIN 0.0F
#define SENSOR_SIM_CURRENT_MAX 500.0F
#define SENSOR_SIM_TEMPERATURE_MIN 20.0F
#define SENSOR_SIM_TEMPERATURE_MAX 30.0F
#define SENSOR_SIM_PHOTODETECTOR_MIN 0.0F
#define SENSOR_SIM_PHOTODETECTOR_MAX 10.0F

/** @brief Generator state and the latest measurements, kept in RAM. */
typedef struct {
    uint32_t rng_state;          /**< xorshift32 state; never zero. */
    protocol_sensors_t latest;   /**< Last generated measurements. */
} sensor_sim_t;

/**
 * @brief Seed the generator and produce the first measurements, so that
 *        @ref sensor_sim_latest is valid as soon as this returns.
 * @param sim Instance.
 * @param seed Any value; 0 selects a built-in default.
 * @return Operation status.
 */
status_t sensor_sim_init(sensor_sim_t *sim, uint32_t seed);

/** @brief Generate a new set of measurements and store it as the latest. */
status_t sensor_sim_update(sensor_sim_t *sim);

/**
 * @brief Copy the latest stored measurements. Does not acquire.
 * @param sim Instance.
 * @param sensors Output.
 * @return Operation status.
 */
status_t sensor_sim_latest(const sensor_sim_t *sim, protocol_sensors_t *sensors);

#endif
