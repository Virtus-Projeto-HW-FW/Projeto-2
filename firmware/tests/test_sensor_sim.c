#include "sensor_sim.h"
#include <assert.h>

static int in_range(float v, float min, float max) { return (v >= min) && (v <= max); }

static void check_ranges(const protocol_sensors_t *v)
{
    assert(in_range(v->current, SENSOR_SIM_CURRENT_MIN, SENSOR_SIM_CURRENT_MAX));
    assert(in_range(v->temperature, SENSOR_SIM_TEMPERATURE_MIN, SENSOR_SIM_TEMPERATURE_MAX));
    assert(in_range(v->photodetector1, SENSOR_SIM_PHOTODETECTOR_MIN, SENSOR_SIM_PHOTODETECTOR_MAX));
    assert(in_range(v->photodetector2, SENSOR_SIM_PHOTODETECTOR_MIN, SENSOR_SIM_PHOTODETECTOR_MAX));
}

int main(void)
{
    sensor_sim_t sim, other;
    protocol_sensors_t a, b, c;
    unsigned int i, changes = 0U;

    assert(sensor_sim_init(NULL, 1U) == STATUS_INVALID_ARGUMENT);
    assert(sensor_sim_update(NULL) == STATUS_INVALID_ARGUMENT);
    assert(sensor_sim_latest(&sim, NULL) == STATUS_INVALID_ARGUMENT);

    /* Valid measurements immediately after init; reading does not acquire. */
    assert(sensor_sim_init(&sim, 0U) == STATUS_OK && sim.rng_state != 0U);
    assert(sensor_sim_latest(&sim, &a) == STATUS_OK);
    assert(sensor_sim_latest(&sim, &b) == STATUS_OK);
    check_ranges(&a);
    assert(a.current == b.current && a.photodetector2 == b.photodetector2);

    /* Always within the simulation ranges, and actually varying. */
    for (i = 0U; i < 5000U; ++i) {
        assert(sensor_sim_update(&sim) == STATUS_OK);
        assert(sensor_sim_latest(&sim, &c) == STATUS_OK);
        check_ranges(&c);
        if ((c.current != b.current) && (c.temperature != b.temperature) &&
            (c.photodetector1 != b.photodetector1) && (c.photodetector2 != b.photodetector2)) {
            ++changes;
        }
        b = c;
    }
    assert(changes > 4900U);

    /* Same seed, same sequence (deterministic). */
    assert(sensor_sim_init(&sim, 12345U) == STATUS_OK);
    assert(sensor_sim_init(&other, 12345U) == STATUS_OK);
    assert(sensor_sim_update(&sim) == STATUS_OK && sensor_sim_update(&other) == STATUS_OK);
    assert(sim.latest.current == other.latest.current);
    return 0;
}
