#ifndef VRX_AI_VRX_RACE_H
#define VRX_AI_VRX_RACE_H

/* A race of up to six cars (S5, D-S5-1, D-S5-18). Car 0 is the player: the
 * existing vrx_sim_state, full physics, driven by the caller's input. Cars
 * 1..VRX_RACE_MAX_CARS-1 are opponents (vrx_opponent.h). Each car has its
 * own lap state.
 *
 * One race tick, always in this order: player step, opponents 1..n-1,
 * car-to-car contact for pairs (i, j), i < j ascending (vrx_contact.h),
 * lap updates 0..n-1. With car_count 1 the player's state and lap evolve
 * bit-identically to stepping them by hand (the S4 game).
 *
 * fx32 and integer ticks only, no heap, no I/O, no SDL or console headers
 * (spec principle 1). Reads the track singleton, never writes it. */

#include <stdint.h>

#include "ai/vrx_opponent.h"
#include "core/vrx_sim.h"
#include "physics/vrx_car_tune.h"
#include "world/vrx_lap.h"

#define VRX_RACE_MAX_CARS 6
#define VRX_RACE_MAX_OPPONENTS (VRX_RACE_MAX_CARS - 1)

/* Starting grid and race (S5-5, D-S5-18). */
#define VRX_RACE_COUNTDOWN_TICKS 180u /* 3 s held on the grid */
#define VRX_RACE_LAPS_DEFAULT    3
#define VRX_RACE_GRID_FIRST ((fx32)(6 * 65536)) /* m behind the line */
#define VRX_RACE_GRID_ROW   ((fx32)(8 * 65536)) /* m between rows */
#define VRX_RACE_GRID_STAGGER ((fx32)(4 * 65536)) /* m, second column */
#define VRX_RACE_GRID_SIDE  ((fx32)(3 * 65536)) /* m either side */

typedef enum vrx_race_phase {
    VRX_RACE_FREE = 0,  /* vrx_race_init: no grid, no positions kept */
    VRX_RACE_COUNTDOWN, /* on the grid, everyone held */
    VRX_RACE_RUNNING,
    VRX_RACE_FINISHED   /* the player has finished; the others go on */
} vrx_race_phase;

typedef struct vrx_race {
    uint8_t car_count;                         /* 1..VRX_RACE_MAX_CARS */
    uint8_t phase;                             /* vrx_race_phase */
    uint8_t laps;                              /* race length; 0 = no end */
    uint8_t finished_count;
    uint32_t go_tick;                          /* tick the countdown ends */
    uint16_t crossings[VRX_RACE_MAX_CARS]; /* start/finish line, forward */
    uint8_t finish_place[VRX_RACE_MAX_CARS]; /* 1.., 0 = not finished */
    uint32_t finish_tick[VRX_RACE_MAX_CARS];
    uint8_t order[VRX_RACE_MAX_CARS];   /* car numbers, leader first */
    uint8_t position[VRX_RACE_MAX_CARS]; /* 1-based place of each car */
    vrx_sim_state player;                      /* car 0 */
    vrx_opponent opponent[VRX_RACE_MAX_OPPONENTS]; /* car k = opponent[k-1] */
    vrx_lap_state lap[VRX_RACE_MAX_CARS];
    vrx_lap_event last_event[VRX_RACE_MAX_CARS]; /* of the last tick */
    uint8_t contact[VRX_RACE_MAX_CARS]; /* 1 = touched another car */
} vrx_race;

/* Player reset at the origin (vrx_sim_reset), opponents reset and held at
 * the origin, lap states cleared. car_count is clamped to 1..MAX. */
void vrx_race_init(vrx_race *r, int car_count);

/* A race from the starting grid (D-S5-18): init, cars in grid slots 0..
 * (pole first; the player in `player_slot`, opponents in the other slots
 * in car order), opponent skill by slot, then VRX_RACE_COUNTDOWN_TICKS
 * held. `laps` < 1 gives VRX_RACE_LAPS_DEFAULT. Needs a track. */
void vrx_race_start(vrx_race *r, int car_count, int player_slot, int laps);

/* vrx_race_init / vrx_race_start with each car's physics numbers
 * (buggy-1, D-BUG-2): cars[k] is car number k's entry in vrx_car_params
 * (0 = the player, k = opponent[k-1]); VRX_RACE_MAX_CARS entries; NULL =
 * all 0 (the plain functions). The race hash does not include them. */
void vrx_race_init_cars(vrx_race *r, int car_count, const uint8_t *cars);
void vrx_race_start_cars(vrx_race *r, int car_count, int player_slot,
                         int laps, const uint8_t *cars);

/* No end: laps until the caller stops (time trial, D-GHO-1). After a race
 * start. */
void vrx_race_set_endless(vrx_race *r);

/* Career mode (D-CRR-2, D-CRR-3), after a race start; the race hash does
 * not include them. Car `car` gets these upgrades (0 = the player). */
void vrx_race_tune_car(vrx_race *r, int car, const vrx_car_tune *tune);

/* Car damage of the player: `on` 0 = none, whatever is hit; otherwise the
 * car starts with `damage` (0..VRX_ONE) and hitting cars and barriers adds
 * to it. Damage costs top speed and acceleration. */
void vrx_race_set_damage(vrx_race *r, int on, fx32 damage);
int vrx_race_damage_on(const vrx_race *r);
fx32 vrx_race_damage(const vrx_race *r);

/* The player's car gets a reverse gear (vrx_sim_set_reverse), for races a
 * person drives. Never during the countdown. After a race start. */
void vrx_race_set_reverse(vrx_race *r, int on);

/* Manual transmission of the player's car (vrx_sim_set_manual). After a race
 * start; the car stands in first gear on the grid. */
void vrx_race_set_manual(vrx_race *r, int on);

/* The player shifts up (step > 0) or down (step < 0) in the next step; not
 * during the countdown. Returns 1 when it was passed on to the car. */
int vrx_race_shift(vrx_race *r, int step);

/* One race tick (order above). During the countdown the player's input is
 * replaced by full brake and the opponents are held. Positions are updated
 * last. */
void vrx_race_step(vrx_race *r, const vrx_sim_input *player_input);

/* The same, copying the player's per-wheel values into *out
 * (vrx_sim_step_telemetry; NULL = none). */
void vrx_race_step_telemetry(vrx_race *r, const vrx_sim_input *player_input,
                             vrx_sim_telemetry *out);

/* Two people (D-TWO-1): car 1 is driven by a person too, with the full
 * physics of car 0. Its state is *second, the caller's, so an ordinary race
 * is no larger; opponent[0] only mirrors it for the others to see. The two
 * start at the back of the grid. Step such a race with vrx_race_step_two
 * only. See vrx_two.h for the rest. */
void vrx_race_start_two(vrx_race *r, vrx_sim_state *second, int car_count,
                        int laps, const uint8_t *cars);
void vrx_race_step_two(vrx_race *r, const vrx_sim_input *player_input,
                       vrx_sim_state *second,
                       const vrx_sim_input *second_input);

/* Whole seconds left in the countdown, rounded up; 0 once running. */
int vrx_race_countdown(const vrx_race *r);

/* 1 once the player has been finished for VRX_RACE_OVER_TICKS: the game goes
 * on to the result by itself (D-CRR-10). */
#define VRX_RACE_OVER_TICKS 300u /* 5 s */
int vrx_race_over(const vrx_race *r);

/* FNV-1a over every car's state, crossings and places (determinism
 * checks; the player part is vrx_state_hash). */
uint32_t vrx_race_hash(const vrx_race *r);

/* Sim tick of the race (the player's). */
uint32_t vrx_race_tick(const vrx_race *r);

/* Body of car 0..car_count-1; NULL outside that range. */
const vrx_vehicle_state *vrx_race_body(const vrx_race *r, int car);

/* 1 = car's brake lights are on (D-BRK-1): the player's while the brake is
 * applied, an opponent's while it slows down, everyone's on the grid. */
int vrx_race_braking(const vrx_race *r, int car);

/* Nearest segment of a car (its track hint). */
int vrx_race_segment(const vrx_race *r, int car);

#endif /* VRX_AI_VRX_RACE_H */
