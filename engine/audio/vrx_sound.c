/* Sound logic (D-SND-5..7). See vrx_sound.h. All limits are first guesses
 * to tune by ear. */

#include "audio/vrx_sound.h"

#include <string.h>

#include "math/fx_trig.h"
#include "physics/vrx_car_params.h"
#include "physics/vrx_drivetrain.h"
#include "world/vrx_weather.h"

#define FX(x) ((fx32)((x) * 65536))
#define DB(x) ((int)((x) * 8 / 3)) /* 0.375 dB steps */

/* Samples of one engine, in the order gen_sfx.py writes them. */
enum { PART_IDLE, PART_LIMIT = 4, PART_SHIFT, PART_OPPONENT, PARTS };

#define LIMITER_ON     6500
#define LIMITER_OFF    6300
#define DUCK_TICKS     17u /* engine loops under the gear-change blip */
#define AIR_TICKS      6u
#define OPP_FULL       FX(4)  /* m: full level inside */
#define OPP_FAR        FX(80) /* m: silent beyond */

static int32_t iabs(int32_t v)
{
    return v < 0 ? -v : v;
}

static int clamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static uint8_t atten_of(int atten)
{
    return (uint8_t)clamp(atten, 0, VRX_SOUND_SILENT);
}

/* Longer side + 3/8 of the shorter: within 7 % of the length. */
static fx32 length2(fx32 x, fx32 z)
{
    int32_t a = iabs(x), b = iabs(z);

    return a > b ? a + (b >> 2) + (b >> 3) : b + (a >> 2) + (a >> 3);
}

uint16_t vrx_sound_scsp_pitch(uint32_t inc)
{
    int oct = 0;

    while (inc < 0x10000u) {
        inc <<= 1;
        oct--;
    }
    while (inc >= 0x20000u) {
        inc >>= 1;
        oct++;
    }
    return (uint16_t)(((unsigned)(oct & 15) << 11) | ((inc >> 6) & 0x3FFu));
}

/* ---- Voices ------------------------------------------------------------ */

/* A one-shot from its beginning. `softer` = extra attenuation. */
static void shot(vrx_sound *s, int voice, int sample, int softer)
{
    vrx_voice *v = &s->voice[voice];

    v->sample = (uint8_t)sample;
    v->start++;
    v->atten = atten_of(vrx_sound_samples[sample].atten + softer);
    v->pan = 0;
    v->inc = vrx_sound_samples[sample].inc;
}

/* A loop that keeps running: it starts again only when the sample changes. */
static void loop(vrx_sound *s, int voice, int sample, int softer, uint32_t inc)
{
    vrx_voice *v = &s->voice[voice];

    if (v->sample != sample) {
        v->sample = (uint8_t)sample;
        v->start++;
    }
    v->atten = softer >= VRX_SOUND_SILENT
                   ? VRX_SOUND_SILENT
                   : atten_of(vrx_sound_samples[sample].atten + softer);
    v->inc = inc;
}

/* A loop with its level moving towards `softer`: fast up, slower down. */
static void loop_smooth(vrx_sound *s, int voice, int sample, int softer,
                        uint32_t inc, uint32_t ticks)
{
    int was = s->voice[voice].atten;
    int want = softer >= VRX_SOUND_SILENT
                   ? VRX_SOUND_SILENT
                   : atten_of(vrx_sound_samples[sample].atten + softer);

    loop(s, voice, sample, 0, inc);
    if (was >= 160 && want < was) {
        was = 96; /* from silence: start quiet, not from 60 dB down */
    }
    if (want < was) {
        want = was - want > (int)ticks * 24 ? was - (int)ticks * 24 : want;
    } else {
        want = want - was > (int)ticks * 10 ? was + (int)ticks * 10 : want;
    }
    s->voice[voice].atten = want >= 160 ? VRX_SOUND_SILENT : (uint8_t)want;
}

void vrx_sound_init(vrx_sound *s)
{
    int i;

    memset(s, 0, sizeof *s);
    for (i = 0; i < VRX_VOICE_COUNT; i++) {
        s->voice[i].sample = VRX_SOUND_NONE;
        s->voice[i].atten = VRX_SOUND_SILENT;
        s->voice[i].inc = 0x8000u;
    }
}

void vrx_sound_silence(vrx_sound *s)
{
    int i;

    for (i = 0; i < VRX_VOICE_COUNT; i++) {
        s->voice[i].atten = VRX_SOUND_SILENT;
    }
    s->valid = 0;
}

/* ---- Engines ----------------------------------------------------------- */

/* First sample of a car's engine (D-SND-7). */
static int engine_of(const vrx_vehicle_state *v)
{
    return v->car == VRX_CAR_PARAMS_BUGGY ? VRX_SFX_ENG_BUGGY_IDLE
                                          : VRX_SFX_ENG_SALOON_IDLE;
}

/* The owner's lower engines (D-SND-5); the same line is in gen_sfx.py. */
static uint32_t sound_rpm(int rpm)
{
    return (uint32_t)((clamp(rpm, 0, 10000) * 146) >> 8) + 250u;
}

/* sin(i / 16 of a quarter turn) in attenuation: equal-power crossfade. */
static const uint8_t g_fade[17] = { 255, 54, 38, 29, 22, 17, 14, 11, 8,
                                    6,   4,  3,  2,  1,  0,  0,  0 };

static void engine_player(vrx_sound *s, const vrx_vehicle_state *v,
                          uint32_t ticks)
{
    /* Where each loop hands over to the next, in sound rpm. */
    static const uint16_t corner[3][2] = { { 950, 1250 },
                                           { 1700, 2050 },
                                           { 2700, 3100 } };
    int first = engine_of(v);
    int rpm = v->engine_rpm >> 16, gear = v->gear >> 16;
    uint32_t sr = sound_rpm(rpm);
    int up[5], softer, i;
    int want = v->throttle > FX(0.1) ? 0 : DB(5);

    if (gear > s->gear && v->throttle > FX(0.1)) {
        shot(s, VRX_VOICE_SHIFT, first + PART_SHIFT, 0);
        s->duck = DUCK_TICKS;
    }
    s->gear = (uint8_t)gear;

    s->limiter = (uint8_t)(rpm >= (s->limiter ? LIMITER_OFF : LIMITER_ON));

    want -= s->throttle_atten;
    s->throttle_atten =
        (uint8_t)(s->throttle_atten + clamp(want, -4 * (int)ticks,
                                            2 * (int)ticks));
    softer = s->throttle_atten;
    if (s->duck > 0) {
        softer += s->duck > 6 ? DB(14) : DB(2) * s->duck;
        s->duck = (uint16_t)(s->duck > ticks ? s->duck - ticks : 0);
    }

    up[0] = 16;
    up[4] = 0;
    for (i = 0; i < 3; i++) {
        up[i + 1] = clamp(((int)sr - corner[i][0]) * 16 /
                              (corner[i][1] - corner[i][0]),
                          0, 16);
    }
    for (i = 0; i < 4; i++) {
        int a = up[i] == 0 || up[i + 1] == 16 || s->limiter
                    ? VRX_SOUND_SILENT
                    : softer + g_fade[up[i]] + g_fade[16 - up[i + 1]];

        loop(s, VRX_VOICE_ENGINE + i, first + i, a,
             (sr * vrx_sound_samples[first + i].rpm_k) >> 12);
    }
    loop(s, VRX_VOICE_LIMITER, first + PART_LIMIT,
         s->limiter ? softer : VRX_SOUND_SILENT,
         vrx_sound_samples[first + PART_LIMIT].inc);
}

/* 16 steps (6 dB) for each doubling of the distance past OPP_FULL. */
static int distance_atten(fx32 d)
{
    int a = 0;

    while (d >= 2 * OPP_FULL) {
        d >>= 1;
        a += 16;
    }
    return d > OPP_FULL ? a + (int)((d - OPP_FULL) >> 14) : a; /* 4 m = 16 */
}

static void engine_opponent(vrx_sound *s, int slot, const vrx_race *race,
                            int car, fx32 d)
{
    const vrx_vehicle_state *me = vrx_race_body(race, 0);
    const vrx_vehicle_state *it = vrx_race_body(race, car);
    const vrx_car_params *p = vrx_car_params_get(it->car);
    int sample = engine_of(it) + PART_OPPONENT;
    int voice = VRX_VOICE_OPPONENT + slot;
    fx32 x = it->position[0] - me->position[0];
    fx32 z = it->position[2] - me->position[2];
    fx32 speed = length2(it->velocity[0], it->velocity[2]);
    fx32 ux, uz, closing, right, rpm;
    uint32_t inc;
    int gear = s->opp_gear[car], i;

    /* Opponents have no engine: the player's gearbox at their speed. */
    rpm = vrx_drivetrain_kinematic_rpm_car(p, speed,
                                           vrx_drivetrain_ratio_car(p, gear));
    for (i = 0; i < VRX_DRIVETRAIN_GEARS; i++) {
        int next = vrx_drivetrain_shift(gear, rpm);

        if (next == gear) {
            break;
        }
        gear = next;
        rpm = vrx_drivetrain_kinematic_rpm_car(
            p, speed, vrx_drivetrain_ratio_car(p, gear));
    }
    s->opp_gear[car] = (uint8_t)gear;
    inc = (sound_rpm(rpm >> 16) * vrx_sound_samples[sample].rpm_k) >> 12;

    /* Doppler: the speed along the line between the cars moves the pitch by
     * closing / 128 (D-SND-3). Within 3 m of each other the direction
     * swings, so the distance is not taken shorter than that. */
    d = d < FX(3) ? FX(3) : d;
    ux = fx32_div(x, d);
    uz = fx32_div(z, d);
    closing = -(fx32_mul(ux, it->velocity[0] - me->velocity[0]) +
                fx32_mul(uz, it->velocity[2] - me->velocity[2]));
    closing = clamp(closing, -FX(40), FX(40));
    inc += (uint32_t)(((int32_t)(inc >> 4) * (closing >> 7)) >> 12);

    loop(s, voice, sample,
         d > OPP_FAR ? VRX_SOUND_SILENT : distance_atten(d), inc);
    right = fx32_mul(ux, fx_cos(me->rotation[0])) -
            fx32_mul(uz, fx_sin(me->rotation[0]));
    s->voice[voice].pan = (int8_t)clamp(right >> 14, -4, 4);
}

static void engine_opponents(vrx_sound *s, const vrx_race *race)
{
    const vrx_vehicle_state *me = vrx_race_body(race, 0);
    int near[VRX_VOICE_OPPONENTS] = { 0, 0 };
    fx32 dist[VRX_RACE_MAX_CARS] = { 0 };
    int i, k;

    for (i = 1; i < race->car_count; i++) {
        const vrx_vehicle_state *it = vrx_race_body(race, i);

        dist[i] = length2(it->position[0] - me->position[0],
                          it->position[2] - me->position[2]);
        if (near[0] == 0 || dist[i] < dist[near[0]]) {
            near[1] = near[0];
            near[0] = i;
        } else if (near[1] == 0 || dist[i] < dist[near[1]]) {
            near[1] = i;
        }
    }
    /* A car keeps its voice while it is one of the two. */
    if ((near[0] != 0 && near[0] == s->opp_car[1]) ||
        (near[1] != 0 && near[1] == s->opp_car[0])) {
        i = near[0];
        near[0] = near[1];
        near[1] = i;
    }
    for (k = 0; k < VRX_VOICE_OPPONENTS; k++) {
        s->opp_car[k] = (int8_t)near[k];
        if (near[k] != 0) {
            engine_opponent(s, k, race, near[k], dist[near[k]]);
        } else {
            s->voice[VRX_VOICE_OPPONENT + k].atten = VRX_SOUND_SILENT;
        }
    }
}

/* ---- Road and body ----------------------------------------------------- */

static void surfaces(vrx_sound *s, const vrx_sim_state *sim, uint32_t ticks)
{
    const vrx_vehicle_state *v = &sim->vehicle;
    fx32 sn = fx_sin(v->rotation[0]), cs = fx_cos(v->rotation[0]);
    fx32 along = fx32_mul(v->velocity[0], sn) + fx32_mul(v->velocity[2], cs);
    fx32 slip = iabs(fx32_mul(v->velocity[0], cs) -
                     fx32_mul(v->velocity[2], sn));
    fx32 speed = iabs(along) > slip ? iabs(along) : slip;
    int skid, roll = VRX_SOUND_NONE, softer, i;

    /* Sideways slide, or wheels turning at another speed than the road. */
    for (i = 0; i < 4; i++) {
        fx32 spin = iabs(v->wheel_speed[i] - along) - FX(0.5);

        slip = spin > slip ? spin : slip;
    }
    switch (sim->surface) {
    case VRX_SURFACE_GRASS:
        skid = VRX_SFX_SKID_MUD;
        roll = VRX_SFX_ROLL_GRASS;
        break;
    case VRX_SURFACE_GRAVEL:
        skid = VRX_SFX_SKID_GRAVEL;
        roll = VRX_SFX_ROLL_DIRT;
        break;
    case VRX_SURFACE_DIRT:
        skid = VRX_SFX_SKID_MUD;
        roll = VRX_SFX_ROLL_DIRT;
        break;
    case VRX_SURFACE_MUD:
        skid = VRX_SFX_SKID_MUD;
        roll = VRX_SFX_MUD_SPLASH;
        break;
    default:
        skid = VRX_SFX_SKID_ASPHALT;
        break;
    }

    /* 1 m/s of slip: 15 dB down; 5 m/s and more: full. */
    softer = slip < FX(1) || speed < FX(1.5) || s->airborne
                 ? VRX_SOUND_SILENT
                 : clamp((int)((FX(5) - slip) >> 16) * 10 +
                             (int)(((FX(5) - slip) & 0xFFFF) * 10 >> 16),
                         0, DB(15));
    loop_smooth(s, VRX_VOICE_SKID, skid, softer,
                vrx_sound_samples[skid].inc, ticks);

    if (roll == VRX_SOUND_NONE) {
        roll = s->voice[VRX_VOICE_ROLL].sample; /* fade out what plays */
        softer = VRX_SOUND_SILENT;
    } else {
        /* Fuller up to 20 m/s, and faster grains with speed. */
        softer = speed < FX(1.5) || s->airborne
                     ? VRX_SOUND_SILENT
                     : clamp((int)((FX(20) - speed) >> 15), 0, 40);
    }
    if (roll != VRX_SOUND_NONE) {
        uint32_t inc = vrx_sound_samples[roll].inc;

        inc = inc - (inc >> 2) +
              (inc >> 6) * (uint32_t)clamp(speed >> 16, 0, 40);
        loop_smooth(s, VRX_VOICE_ROLL, roll, softer, inc, ticks);
    }
}

static void body(vrx_sound *s, const vrx_race *race, uint32_t ticks)
{
    const vrx_vehicle_state *v = &race->player.vehicle;
    const vrx_car_params *p = vrx_car_params_get(v->car);
    fx32 jump = length2(v->velocity[0] - s->velocity[0],
                        v->velocity[2] - s->velocity[2]);
    fx32 shortest = v->suspension_length[0];
    int i, airborne, car = race->contact[0];

    /* A hit is a jump in speed that tyres and brakes cannot make. */
    s->hit_wait = (uint16_t)(s->hit_wait > ticks ? s->hit_wait - ticks : 0);
    if (jump > FX(1.0) + (fx32)ticks * FX(0.25) && s->hit_wait == 0) {
        int heavy = jump > FX(4);

        for (i = 1; i < race->car_count && !car; i++) {
            const vrx_vehicle_state *it = vrx_race_body(race, i);

            car = !race->player.barrier_contact &&
                  length2(it->position[0] - v->position[0],
                          it->position[2] - v->position[2]) < FX(6);
        }
        shot(s, VRX_VOICE_HIT,
             car ? (heavy ? VRX_SFX_HIT_CAR_HEAVY : VRX_SFX_HIT_CAR_LIGHT)
                 : (heavy ? VRX_SFX_HIT_WALL_HEAVY : VRX_SFX_HIT_WALL_LIGHT),
             heavy ? 0 : clamp((int)((FX(4) - jump) >> 14), 0, 16));
        s->hit_wait = 15;
    }

    for (i = 1; i < 4; i++) {
        shortest = v->suspension_length[i] < shortest
                       ? v->suspension_length[i]
                       : shortest;
    }
    airborne = shortest >= p->sus_free - 64;
    if (airborne) {
        s->air_ticks = (uint16_t)clamp((int)(s->air_ticks + ticks), 0, 1000);
    } else {
        if (s->air_ticks >= AIR_TICKS && s->velocity[1] < -FX(1)) {
            shot(s, VRX_VOICE_BODY,
                 s->velocity[1] < -FX(3) ? VRX_SFX_LAND_HARD
                                         : VRX_SFX_LAND_SOFT, 0);
        }
        s->air_ticks = 0;
    }
    s->airborne = (uint8_t)(s->air_ticks >= AIR_TICKS);

    s->bottom_wait =
        (uint16_t)(s->bottom_wait > ticks ? s->bottom_wait - ticks : 0);
    /* A cushioned stop (the buggy) is felt before the metal. */
    if (shortest <= p->sus_min + 64 + p->bumpstop_zone / 4) {
        if (s->bottom_wait == 0) {
            shot(s, VRX_VOICE_BODY, VRX_SFX_BOTTOM_OUT, 0);
        }
        s->bottom_wait = 20; /* again only after leaving the stop */
    }
}

/* ---- Race and menu ----------------------------------------------------- */

static void race_events(vrx_sound *s, const vrx_race *race, int first)
{
    int countdown = vrx_race_countdown(race);
    uint32_t best = race->lap[0].best_ticks;

    if (race->phase == VRX_RACE_COUNTDOWN) {
        if (first || countdown != s->countdown) {
            shot(s, VRX_VOICE_RACE, VRX_SFX_COUNT_BEEP, 0);
        }
    } else if (!first && race->phase != s->phase) {
        if (race->phase == VRX_RACE_RUNNING) {
            shot(s, VRX_VOICE_RACE, VRX_SFX_COUNT_GO, 0);
        } else if (race->phase == VRX_RACE_FINISHED) {
            shot(s, VRX_VOICE_RACE, VRX_SFX_FINISH_JINGLE, 0);
        }
    } else if (!first && best != s->best_ticks && s->best_ticks != 0 &&
               race->phase != VRX_RACE_FINISHED) {
        shot(s, VRX_VOICE_RACE, VRX_SFX_BEST_LAP, 0);
    }
    s->countdown = (uint8_t)countdown;
    s->phase = race->phase;
    s->best_ticks = best;
}

/* All around, the same everywhere: it only says that it rains (D-RAIN-7). */
static void rain(vrx_sound *s)
{
    int weather = vrx_weather_get();

    if (weather != VRX_WEATHER_DRY) {
        loop(s, VRX_VOICE_RAIN, VRX_SFX_RAIN,
             weather == VRX_WEATHER_HEAVY ? 0 : DB(5),
             vrx_sound_samples[VRX_SFX_RAIN].inc);
    } else {
        s->voice[VRX_VOICE_RAIN].atten = VRX_SOUND_SILENT;
    }
}

void vrx_sound_race(vrx_sound *s, const vrx_race *race)
{
    const vrx_vehicle_state *v = &race->player.vehicle;
    int first = !s->valid || race->player.tick < s->tick;
    uint32_t ticks = first ? 1 : race->player.tick - s->tick;
    int i;

    if (first) {
        /* A new race: nothing to compare with, and no old one-shots. */
        for (i = 0; i < VRX_VOICE_MENU; i++) {
            s->voice[i].atten = VRX_SOUND_SILENT;
        }
        for (i = 0; i < VRX_RACE_MAX_CARS; i++) {
            s->opp_gear[i] = 1;
        }
        s->opp_car[0] = s->opp_car[1] = 0;
        s->air_ticks = s->duck = s->hit_wait = s->bottom_wait = 0;
        s->airborne = s->limiter = 0;
        s->throttle_atten = DB(5);
        s->gear = (uint8_t)(v->gear >> 16);
        memcpy(s->velocity, v->velocity, sizeof s->velocity);
    } else if (ticks == 0) {
        return;
    }
    race_events(s, race, first);
    engine_player(s, v, ticks);
    engine_opponents(s, race);
    body(s, race, ticks);
    surfaces(s, &race->player, ticks);
    rain(s);
    memcpy(s->velocity, v->velocity, sizeof s->velocity);
    s->tick = race->player.tick;
    s->valid = 1;
}

void vrx_sound_menu(vrx_sound *s, const vrx_menu *menu, int screen_before,
                    int cursor_before, const vrx_menu_input *input)
{
    if (menu->screen != screen_before) {
        shot(s, VRX_VOICE_MENU,
             input->back && !input->confirm ? VRX_SFX_MENU_BACK
                                            : VRX_SFX_MENU_SELECT, 0);
    } else if (menu->cursor != cursor_before) {
        shot(s, VRX_VOICE_MENU, VRX_SFX_MENU_MOVE, 0);
    } else if (menu->accepted) { /* bought, or a setting changed */
        shot(s, VRX_VOICE_MENU, VRX_SFX_MENU_SELECT, 0);
    } else if (input->confirm ||
               (menu->screen == VRX_MENU_MAIN && (input->up || input->down))) {
        /* What cannot be picked or paid for: trying buzzes. */
        shot(s, VRX_VOICE_MENU, VRX_SFX_MENU_LOCKED, 0);
    }
}

void vrx_sound_pause(vrx_sound *s, const vrx_pause *pause, int cursor_before,
                     int picked)
{
    if (picked != VRX_PAUSE_NONE) {
        shot(s, VRX_VOICE_MENU, VRX_SFX_MENU_SELECT, 0);
    } else if (pause->cursor != cursor_before) {
        shot(s, VRX_VOICE_MENU, VRX_SFX_MENU_MOVE, 0);
    }
}
