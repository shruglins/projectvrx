/* Race of up to six cars (S5-1, D-S5-18). See vrx_race.h. */

#include "ai/vrx_race.h"

#include <string.h>

#include "ai/vrx_line.h"
#include "physics/vrx_contact.h"

void vrx_race_init(vrx_race *r, int car_count)
{
    int i;

    memset(r, 0, sizeof *r);
    if (car_count < 1) {
        car_count = 1;
    } else if (car_count > VRX_RACE_MAX_CARS) {
        car_count = VRX_RACE_MAX_CARS;
    }
    r->car_count = (uint8_t)car_count;
    vrx_line_init(); /* lines of the current track (D-S5-15) */
    vrx_sim_reset(&r->player);
    for (i = 0; i < VRX_RACE_MAX_OPPONENTS; i++) {
        vrx_opponent_reset(&r->opponent[i]);
    }
    for (i = 0; i < VRX_RACE_MAX_CARS; i++) {
        vrx_lap_init(&r->lap[i]);
    }
}

static vrx_vehicle_state *race_body_rw(vrx_race *r, int car)
{
    return car == 0 ? &r->player.vehicle : &r->opponent[car - 1].body;
}

void vrx_race_step(vrx_race *r, const vrx_sim_input *player_input)
{
    vrx_car_track cars[VRX_RACE_MAX_CARS];
    uint32_t tick;
    int i;

    vrx_sim_step(&r->player, player_input);
    /* Where everyone is, once, before the opponents move. */
    for (i = 0; i < r->car_count; i++) {
        vrx_car_track_get(vrx_race_body(r, i), vrx_race_segment(r, i),
                          &cars[i]);
    }
    for (i = 1; i < r->car_count; i++) {
        vrx_opponent_step(&r->opponent[i - 1], cars, r->car_count, i);
    }
    /* Car-to-car contact, one pass, fixed pair order (D-S5-17). */
    memset(r->contact, 0, sizeof r->contact);
    for (i = 0; i < r->car_count; i++) {
        int j;

        for (j = i + 1; j < r->car_count; j++) {
            if (vrx_contact_solve(race_body_rw(r, i), race_body_rw(r, j))) {
                r->contact[i] = r->contact[j] = 1;
            }
        }
    }
    tick = r->player.tick;
    for (i = 0; i < r->car_count; i++) {
        r->last_event[i] =
            vrx_lap_update(&r->lap[i], vrx_race_body(r, i)->position, tick);
    }
}

uint32_t vrx_race_tick(const vrx_race *r)
{
    return r->player.tick;
}

const vrx_vehicle_state *vrx_race_body(const vrx_race *r, int car)
{
    if (car == 0) {
        return &r->player.vehicle;
    }
    if (car > 0 && car < r->car_count) {
        return &r->opponent[car - 1].body;
    }
    return NULL;
}

int vrx_race_segment(const vrx_race *r, int car)
{
    if (car == 0) {
        return r->player.track_hint;
    }
    if (car > 0 && car < r->car_count) {
        return r->opponent[car - 1].track_hint;
    }
    return 0;
}
