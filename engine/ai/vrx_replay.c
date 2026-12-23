/* Replay of a race (D-CRR-13). See vrx_replay.h. */

#include "ai/vrx_replay.h"

#include <string.h>

#include "world/vrx_track.h"
#include "world/vrx_weather.h"

#define RUN_MAX 4095u /* ticks in one run */
/* Gear changes: two inputs `pack` never makes (steering 3), as words of their
 * own without ticks, before the run they happen in (D-TRN-3). */
#define SHIFT_UP   (12u << 12)
#define SHIFT_DOWN (13u << 12)

/* The input as four bits, or -1. */
static int pack(const vrx_sim_input *in)
{
    int steer = in->steering == 0                   ? 0
                : in->steering == -VRX_REPLAY_STEER ? 1
                : in->steering == VRX_REPLAY_STEER  ? 2
                                                    : -1;

    if (steer < 0 || (in->throttle != VRX_ZERO && in->throttle != VRX_ONE) ||
        (in->brake != VRX_ZERO && in->brake != VRX_ONE)) {
        return -1;
    }
    return steer << 2 | (in->brake != 0) << 1 | (in->throttle != 0);
}

void vrx_replay_begin(vrx_replay *r, const vrx_race *race, int circuit)
{
    memcpy(&r->start, race, sizeof r->start);
    r->circuit = (uint8_t)circuit;
    r->weather = (uint8_t)vrx_weather_get();
    r->reversed = (uint8_t)vrx_track_reversed();
    r->recording = 1;
    r->runs = 0;
    r->ticks = 0;
    r->run = r->left = r->packed = 0;
    r->shift = 0;
}

void vrx_replay_record_shift(vrx_replay *r, int step)
{
    if (!r->recording || step == 0) {
        return;
    }
    if (r->runs >= VRX_REPLAY_RUNS) {
        r->recording = 0;
        return;
    }
    r->data[r->runs++] = (uint16_t)(step > 0 ? SHIFT_UP : SHIFT_DOWN);
}

void vrx_replay_record(vrx_replay *r, const vrx_sim_input *input)
{
    int bits = pack(input);

    if (!r->recording) {
        return;
    }
    if (bits < 0) {
        r->recording = 0;
        return;
    }
    if (r->runs > 0 && r->data[r->runs - 1] >> 12 == bits &&
        (r->data[r->runs - 1] & RUN_MAX) < RUN_MAX) {
        r->data[r->runs - 1]++;
    } else if (r->runs < VRX_REPLAY_RUNS) {
        r->data[r->runs++] = (uint16_t)(bits << 12 | 1);
    } else {
        r->recording = 0;
        return;
    }
    r->ticks++;
}

void vrx_replay_rewind(vrx_replay *r, vrx_race *race)
{
    memcpy(race, &r->start, sizeof *race);
    r->recording = 0;
    r->run = r->left = r->packed = 0;
    r->shift = 0;
}

int vrx_replay_next(vrx_replay *r, vrx_sim_input *input)
{
    unsigned bits;

    r->shift = 0;
    while (r->left == 0) {
        if (r->run >= r->runs) {
            return 0;
        }
        r->packed = r->data[r->run++];
        r->left = r->packed & RUN_MAX;
        if (r->packed == SHIFT_UP) {
            r->shift = 1;
        } else if (r->packed == SHIFT_DOWN) {
            r->shift = -1;
        }
    }
    r->left--;
    bits = r->packed >> 12;
    input->throttle = bits & 1 ? VRX_ONE : VRX_ZERO;
    input->brake = bits & 2 ? VRX_ONE : VRX_ZERO;
    input->steering = bits >> 2 == 1   ? -VRX_REPLAY_STEER
                      : bits >> 2 == 2 ? VRX_REPLAY_STEER
                                       : VRX_ZERO;
    return 1;
}

int vrx_replay_shift(const vrx_replay *r)
{
    return r->shift;
}
