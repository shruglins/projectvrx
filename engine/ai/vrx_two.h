#ifndef VRX_AI_VRX_TWO_H
#define VRX_AI_VRX_TWO_H

/* A race of two people against each other and opponents (D-TWO-1).
 * Person 0 is the race's player, person 1 drives car 1; both have the full
 * physics. The caller keeps the state. No heap, no I/O. */

#include <stdint.h>

#include "ai/vrx_race.h"

typedef struct vrx_two {
    vrx_race race;        /* car 0 = person 0, car 1 mirrors person 1 */
    vrx_sim_state second; /* person 1 */
} vrx_two;

/* The race ends this long after both have finished, or this long after the
 * first of them has. */
#define VRX_TWO_OVER_TICKS VRX_RACE_OVER_TICKS
#define VRX_TWO_WAIT_TICKS 1800u /* 30 s */

/* On the grid of the loaded circuit `circuit`, both at the back. A car the
 * circuit does not allow becomes the next one it does. */
void vrx_two_start(vrx_two *t, int circuit, int car1, int car2);
/* The same with `count` cars instead of six (the Saturn's four, D-SFT-4). */
void vrx_two_start_cars(vrx_two *t, int circuit, int car1, int car2,
                        int count);

void vrx_two_step(vrx_two *t, const vrx_sim_input input[2]);

const vrx_sim_state *vrx_two_sim(const vrx_two *t, int person);

/* Both shift gears by hand; after vrx_two_start. */
void vrx_two_set_manual(vrx_two *t, int on);
/* A person shifts up (step > 0) or down (step < 0) in the next step; not in
 * the countdown. */
void vrx_two_shift(vrx_two *t, int person, int step);

/* 1 once both have finished. */
int vrx_two_finished(const vrx_two *t);
/* 1 when it is time for the result. */
int vrx_two_over(const vrx_two *t);

/* The race as person 1 sees it, for the HUD and the sound, which show car 0:
 * the two people swapped. Only to look at, not to step. */
void vrx_two_swapped(const vrx_two *t, vrx_race *out);

#endif /* VRX_AI_VRX_TWO_H */
