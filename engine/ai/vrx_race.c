/* Race of up to six cars (S5-1, D-S5-18). See vrx_race.h. */

#include "ai/vrx_race.h"

#include <string.h>

#include "ai/vrx_line.h"
#include "core/vrx_determinism.h"
#include "core/vrx_prof.h"
#include "math/fx_trig.h"
#include "world/vrx_track.h"
#include "physics/vrx_contact.h"

void vrx_race_init(vrx_race *r, int car_count)
{
    vrx_race_init_cars(r, car_count, NULL);
}

void vrx_race_init_cars(vrx_race *r, int car_count, const uint8_t *cars)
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
    vrx_sim_reset_car(&r->player, cars != NULL ? cars[0] : 0);
    for (i = 0; i < VRX_RACE_MAX_OPPONENTS; i++) {
        vrx_opponent_reset_car(&r->opponent[i],
                               cars != NULL ? cars[i + 1] : 0);
    }
    for (i = 0; i < VRX_RACE_MAX_CARS; i++) {
        vrx_lap_init(&r->lap[i]);
        r->order[i] = (uint8_t)i;
        r->position[i] = (uint8_t)(i + 1);
    }
    r->laps = VRX_RACE_LAPS_DEFAULT;
}

static void update_positions(vrx_race *r);

static int wrap(int i, int n)
{
    i %= n;
    return i < 0 ? i + n : i;
}

/* Grid slot k: the segment `back` metres behind the line, `side` metres
 * across it (+ = right). */
static void grid_slot(int k, fx32 pos[2], fx_turn *yaw)
{
    const vrx_track *trk = vrx_track_get();
    const vrx_track_segment *sg;
    int n = trk->header.segment_count, row = k / 2, col = k % 2, seg;
    fx32 back = VRX_RACE_GRID_FIRST + row * VRX_RACE_GRID_ROW +
                col * VRX_RACE_GRID_STAGGER;
    fx32 r[2], len = vrx_line_segment_length();

    seg = wrap(trk->checkpoints[0] - (int)(fx32_div(back, len) >> 16), n);
    sg = &vrx_track_segments()[seg];
    vrx_line_right(seg, r);
    /* Pole on the right: the racing line's side on circuit v1's start
     * straight. */
    pos[0] = fx32_add(sg->center[0],
                      fx32_mul(r[0], col ? -VRX_RACE_GRID_SIDE
                                         : VRX_RACE_GRID_SIDE));
    pos[1] = fx32_add(sg->center[2],
                      fx32_mul(r[1], col ? -VRX_RACE_GRID_SIDE
                                         : VRX_RACE_GRID_SIDE));
    *yaw = fx_atan2(sg->tangent[0], sg->tangent[2]);
}

/* A person's car, just reset, standing in grid slot `slot`. */
static void place_sim(vrx_sim_state *s, int slot)
{
    vrx_track_hit hit;
    fx32 pos[2];
    fx_turn yaw;

    grid_slot(slot, pos, &yaw);
    s->vehicle.position[0] = pos[0];
    s->vehicle.position[2] = pos[1];
    s->vehicle.rotation[0] = yaw;
    if (vrx_track_detect(s->vehicle.position, -1, &hit)) {
        s->track_hint = (int16_t)hit.segment;
        s->surface = hit.surface_type;
    }
    if (vrx_track_has_relief()) {
        /* S5-7: start at ride height above the ground of the grid slot
         * (the reset height is above y = 0). */
        vrx_track_ground g;

        if (vrx_track_ground_at(s->vehicle.position, s->track_hint, &g)) {
            s->vehicle.position[1] =
                fx32_add(s->vehicle.position[1], g.height);
        }
    }
}

void vrx_race_start(vrx_race *r, int car_count, int player_slot, int laps)
{
    vrx_race_start_cars(r, car_count, player_slot, laps, NULL);
}

void vrx_race_start_cars(vrx_race *r, int car_count, int player_slot,
                         int laps, const uint8_t *cars)
{
    fx32 pos[2];
    fx_turn yaw;
    int i, slot = 0;

    vrx_race_init_cars(r, car_count, cars);
    if (vrx_track_get() == NULL || vrx_line_count() == 0) {
        return;
    }
    if (player_slot < 0 || player_slot >= r->car_count) {
        player_slot = r->car_count - 1;
    }
    r->laps = (uint8_t)(laps < 1 ? VRX_RACE_LAPS_DEFAULT
                        : laps > 99 ? 99 : laps);
    place_sim(&r->player, player_slot);
    for (i = 1; i < r->car_count; i++) {
        vrx_opponent *o = &r->opponent[i - 1];

        slot += slot == player_slot;
        grid_slot(slot, pos, &yaw);
        vrx_opponent_place(o, pos[0], pos[1], yaw);
        /* Faster cars start further back (D-S5-16): 0.94 .. 0.98. */
        o->skill = (fx32)(VRX_ONE - 3932 + slot * 655);
        o->held = 1;
        slot++;
    }
    r->phase = VRX_RACE_COUNTDOWN;
    r->go_tick = r->player.tick + VRX_RACE_COUNTDOWN_TICKS;
    update_positions(r);
}

void vrx_race_set_endless(vrx_race *r)
{
    r->laps = 0;
}

/* The second person's car as the others see it: car 1. */
static void show_second(vrx_race *r, const vrx_sim_state *second)
{
    vrx_opponent *o = &r->opponent[0];

    o->body = second->vehicle;
    o->track_hint = second->track_hint;
    o->surface = second->surface;
    o->barrier_contact = second->barrier_contact;
    o->brake_light = second->vehicle.brake > VRX_ZERO;
}

void vrx_race_start_two(vrx_race *r, vrx_sim_state *second, int car_count,
                        int laps, const uint8_t *cars)
{
    fx32 pos[2];
    fx_turn yaw;
    int i;

    car_count = car_count < 2 ? 2 : car_count;
    vrx_race_start_cars(r, car_count, car_count - 1, laps, cars);
    vrx_sim_reset_car(second, cars != NULL ? cars[1] : 0);
    if (r->phase != VRX_RACE_COUNTDOWN) {
        show_second(r, second);
        return; /* no track */
    }
    /* The two at the back, the opponents ahead of them. */
    for (i = 2; i < r->car_count; i++) {
        vrx_opponent *o = &r->opponent[i - 1];

        grid_slot(i - 2, pos, &yaw);
        vrx_opponent_place(o, pos[0], pos[1], yaw);
        o->skill = (fx32)(VRX_ONE - 3932 + (i - 2) * 655);
    }
    place_sim(second, r->car_count - 2);
    show_second(r, second);
    update_positions(r);
}

void vrx_race_tune_car(vrx_race *r, int car, const vrx_car_tune *tune)
{
    if (car == 0) {
        vrx_sim_set_tune(&r->player, tune);
    } else if (car > 0 && car < VRX_RACE_MAX_CARS) {
        vrx_opponent_tune(&r->opponent[car - 1], tune);
    }
}

void vrx_race_set_damage(vrx_race *r, int on, fx32 damage)
{
    vrx_sim_set_damage(&r->player, on, damage);
}

void vrx_race_set_reverse(vrx_race *r, int on)
{
    vrx_sim_set_reverse(&r->player, on);
}

void vrx_race_set_manual(vrx_race *r, int on)
{
    vrx_sim_set_manual(&r->player, on);
}

int vrx_race_shift(vrx_race *r, int step)
{
    if (r->phase == VRX_RACE_COUNTDOWN) {
        return 0;
    }
    vrx_sim_shift(&r->player, step);
    return r->player.shift != 0;
}

int vrx_race_damage_on(const vrx_race *r)
{
    return r->player.damage_on;
}

fx32 vrx_race_damage(const vrx_race *r)
{
    return r->player.damage;
}

int vrx_race_countdown(const vrx_race *r)
{
    uint32_t left;

    if (r->phase != VRX_RACE_COUNTDOWN) {
        return 0;
    }
    left = r->go_tick - r->player.tick;
    return (int)((left + VRX_SIM_HZ - 1) / VRX_SIM_HZ);
}

/* Places: finishers in finishing order, then more line crossings, then
 * farther round the lap; ties to the lower car number. */
static void update_positions(vrx_race *r)
{
    const vrx_track *trk = vrx_track_get();
    int32_t key[VRX_RACE_MAX_CARS];
    int n, i, j;

    if (trk == NULL) {
        return;
    }
    n = trk->header.segment_count;
    for (i = 0; i < r->car_count; i++) {
        int along = wrap(vrx_race_segment(r, i) - trk->checkpoints[0], n);

        if (r->finish_place[i] != 0) {
            key[i] = INT32_MAX - r->finish_place[i];
        } else if (r->crossings[i] == 0) {
            key[i] = along - n; /* still behind the line */
        } else {
            key[i] = (int32_t)r->crossings[i] * n + along;
        }
    }
    for (i = 0; i < r->car_count; i++) {
        r->order[i] = (uint8_t)i;
    }
    for (i = 1; i < r->car_count; i++) { /* insertion sort, stable */
        uint8_t c = r->order[i];

        for (j = i; j > 0 && key[r->order[j - 1]] < key[c]; j--) {
            r->order[j] = r->order[j - 1];
        }
        r->order[j] = c;
    }
    for (i = 0; i < r->car_count; i++) {
        r->position[r->order[i]] = (uint8_t)(i + 1);
    }
}

static vrx_vehicle_state *race_body_rw(vrx_race *r, int car)
{
    return car == 0 ? &r->player.vehicle : &r->opponent[car - 1].body;
}

void vrx_race_step(vrx_race *r, const vrx_sim_input *player_input)
{
    vrx_race_step_telemetry(r, player_input, NULL);
}

/* One tick. `second` is the state of car 1 when a person drives it
 * (vrx_race_step_two), else NULL. */
static void race_step(vrx_race *r, const vrx_sim_input *player_input,
                      vrx_sim_telemetry *out, vrx_sim_state *second,
                      const vrx_sim_input *second_input)
{
    static const vrx_sim_input hold = { VRX_ZERO, VRX_ONE, VRX_ZERO };
    vrx_car_track cars[VRX_RACE_MAX_CARS];
    uint32_t tick;
    int i, prof;

    if (r->phase == VRX_RACE_COUNTDOWN) {
        player_input = second_input = &hold;
    }
    prof = vrx_prof_enter(VRX_PROF_PLAYER);
    vrx_sim_step_telemetry(&r->player, player_input, out);
    if (player_input == &hold) {
        r->player.reverse_wait = 0; /* held, not asking for reverse */
    }
    if (second != NULL) {
        vrx_sim_step(second, second_input);
        if (second_input == &hold) {
            second->reverse_wait = 0;
        }
        show_second(r, second);
    }
    /* Where everyone is, once, before the opponents move. */
    vrx_prof_enter(VRX_PROF_SNAPSHOT);
    for (i = 0; i < r->car_count; i++) {
        vrx_car_track_get(vrx_race_body(r, i), vrx_race_segment(r, i),
                          &cars[i]);
    }
    vrx_prof_enter(VRX_PROF_DRIVE);
    for (i = second != NULL ? 2 : 1; i < r->car_count; i++) {
        vrx_opponent_step(&r->opponent[i - 1], cars, r->car_count, i);
    }
    /* Car-to-car contact, one pass, fixed pair order (D-S5-17). */
    vrx_prof_enter(VRX_PROF_CONTACT);
    memset(r->contact, 0, sizeof r->contact);
    for (i = 0; i < r->car_count; i++) {
        int j;

        for (j = i + 1; j < r->car_count; j++) {
            fx32 vx = r->player.vehicle.velocity[0];
            fx32 vz = r->player.vehicle.velocity[2];

            if (vrx_contact_solve(race_body_rw(r, i), race_body_rw(r, j))) {
                r->contact[i] = r->contact[j] = 1;
                if (i == 0) { /* damage to the player's car (D-CRR-3) */
                    vrx_sim_hit(&r->player,
                                fx32_sub(r->player.vehicle.velocity[0], vx),
                                fx32_sub(r->player.vehicle.velocity[2], vz),
                                VRX_SIM_HIT_CAR);
                }
            }
        }
    }
    if (second != NULL && r->contact[1]) {
        second->vehicle = r->opponent[0].body;
    }
    vrx_prof_enter(VRX_PROF_LAPS);
    tick = r->player.tick;
    for (i = 0; i < r->car_count; i++) {
        r->last_event[i] =
            vrx_lap_update(&r->lap[i], vrx_race_body(r, i)->position, tick);
    }
    if (r->phase == VRX_RACE_FREE) {
        vrx_prof_leave(prof);
        return;
    }

    /* Race clock: go after the countdown. */
    if (r->phase == VRX_RACE_COUNTDOWN && tick >= r->go_tick) {
        r->phase = VRX_RACE_RUNNING;
        for (i = 1; i < r->car_count; i++) {
            r->opponent[i - 1].held = 0;
        }
    }
    for (i = 0; i < r->car_count; i++) {
        vrx_lap_event e = r->last_event[i];

        if (e == VRX_LAP_EVENT_STARTED && r->crossings[i] == 0) {
            r->crossings[i] = 1; /* lap 1 begins at the line */
        } else if (e == VRX_LAP_EVENT_COMPLETED) {
            r->crossings[i]++;
            if (r->laps != 0 && r->crossings[i] > r->laps &&
                r->finish_place[i] == 0) {
                r->finish_place[i] = ++r->finished_count;
                r->finish_tick[i] = tick;
                if (i == 0) {
                    r->phase = VRX_RACE_FINISHED;
                }
            }
        }
    }
    update_positions(r);
    vrx_prof_leave(prof);
}

void vrx_race_step_telemetry(vrx_race *r, const vrx_sim_input *player_input,
                             vrx_sim_telemetry *out)
{
    race_step(r, player_input, out, NULL, NULL);
}

void vrx_race_step_two(vrx_race *r, const vrx_sim_input *player_input,
                       vrx_sim_state *second,
                       const vrx_sim_input *second_input)
{
    race_step(r, player_input, NULL, second, second_input);
}

int vrx_race_over(const vrx_race *r)
{
    return r->phase == VRX_RACE_FINISHED &&
           r->player.tick - r->finish_tick[0] >= VRX_RACE_OVER_TICKS;
}

uint32_t vrx_race_hash(const vrx_race *r)
{
    uint32_t h = vrx_state_hash(&r->player);
    int i, k;

#define MIX(x) (h = (h ^ (uint32_t)(x)) * 16777619u)
    MIX(r->phase);
    for (i = 1; i < r->car_count; i++) {
        const vrx_vehicle_state *v = &r->opponent[i - 1].body;

        for (k = 0; k < 3; k++) {
            MIX(v->position[k]);
            MIX(v->velocity[k]);
        }
        MIX(v->rotation[0]);
        MIX(v->angular_velocity[1]);
        MIX(r->opponent[i - 1].line);
        MIX(r->opponent[i - 1].blend);
    }
    for (i = 0; i < r->car_count; i++) {
        MIX(r->crossings[i]);
        MIX(r->position[i]);
        MIX(r->finish_place[i]);
    }
#undef MIX
    return h;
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

int vrx_race_braking(const vrx_race *r, int car)
{
    if (car == 0) {
        return r->player.vehicle.brake > VRX_ZERO;
    }
    if (car > 0 && car < r->car_count) {
        return r->opponent[car - 1].held || r->opponent[car - 1].brake_light;
    }
    return 0;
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
