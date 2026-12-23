/* A race of two people (D-TWO-1). See vrx_two.h. */

#include "ai/vrx_two.h"

#include "physics/vrx_car_params.h"
#include "world/vrx_circuits.h"

void vrx_two_start(vrx_two *t, int circuit, int car1, int car2)
{
    vrx_two_start_cars(t, circuit, car1, car2, VRX_RACE_MAX_CARS);
}

void vrx_two_start_cars(vrx_two *t, int circuit, int car1, int car2,
                        int count)
{
    uint8_t cars[VRX_RACE_MAX_CARS];

    vrx_circuit_race_cars(circuit, car1, VRX_RACE_MAX_CARS, cars);
    cars[1] = (uint8_t)vrx_circuit_car_for(circuit, car2,
                                           VRX_CAR_PARAMS_COUNT);
    vrx_race_start_two(&t->race, &t->second, count, VRX_RACE_LAPS_DEFAULT,
                       cars);
    vrx_race_set_reverse(&t->race, 1);
    vrx_sim_set_reverse(&t->second, 1);
}

void vrx_two_step(vrx_two *t, const vrx_sim_input input[2])
{
    vrx_race_step_two(&t->race, &input[0], &t->second, &input[1]);
}

const vrx_sim_state *vrx_two_sim(const vrx_two *t, int person)
{
    return person == 0 ? &t->race.player : &t->second;
}

void vrx_two_set_manual(vrx_two *t, int on)
{
    vrx_race_set_manual(&t->race, on);
    vrx_sim_set_manual(&t->second, on);
}

void vrx_two_shift(vrx_two *t, int person, int step)
{
    if (person == 0) {
        (void)vrx_race_shift(&t->race, step);
    } else if (t->race.phase != VRX_RACE_COUNTDOWN) {
        vrx_sim_shift(&t->second, step);
    }
}

int vrx_two_finished(const vrx_two *t)
{
    return t->race.finish_place[0] != 0 && t->race.finish_place[1] != 0;
}

int vrx_two_over(const vrx_two *t)
{
    const vrx_race *r = &t->race;
    uint32_t now = vrx_race_tick(r), a = r->finish_tick[0],
             b = r->finish_tick[1];

    if (vrx_two_finished(t)) {
        return now - (a > b ? a : b) >= VRX_TWO_OVER_TICKS;
    }
    return (r->finish_place[0] != 0 && now - a >= VRX_TWO_WAIT_TICKS) ||
           (r->finish_place[1] != 0 && now - b >= VRX_TWO_WAIT_TICKS);
}

#define SWAP(type, array) \
    do { \
        type kept = (array)[0]; \
        (array)[0] = (array)[1]; \
        (array)[1] = kept; \
    } while (0)

void vrx_two_swapped(const vrx_two *t, vrx_race *out)
{
    int i;

    *out = t->race;
    out->player = t->second;
    out->opponent[0].body = t->race.player.vehicle;
    out->opponent[0].track_hint = t->race.player.track_hint;
    out->opponent[0].surface = t->race.player.surface;
    out->opponent[0].barrier_contact = t->race.player.barrier_contact;
    out->opponent[0].brake_light =
        t->race.player.vehicle.brake > VRX_ZERO;
    SWAP(uint16_t, out->crossings);
    SWAP(uint8_t, out->finish_place);
    SWAP(uint32_t, out->finish_tick);
    SWAP(uint8_t, out->position);
    SWAP(vrx_lap_state, out->lap);
    SWAP(vrx_lap_event, out->last_event);
    SWAP(uint8_t, out->contact);
    for (i = 0; i < out->car_count; i++) {
        if (out->order[i] < 2) {
            out->order[i] ^= 1;
        }
    }
    if (out->phase == VRX_RACE_RUNNING || out->phase == VRX_RACE_FINISHED) {
        out->phase = out->finish_place[0] != 0 ? VRX_RACE_FINISHED
                                               : VRX_RACE_RUNNING;
    }
}
