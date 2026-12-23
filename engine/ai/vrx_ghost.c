/* The ghost of a time trial. See vrx_ghost.h. */

#include "ai/vrx_ghost.h"

#include <string.h>

#include "core/vrx_sim.h"
#include "math/fx_vec3.h"

#define FNV_START 0x811C9DC5u
#define FNV_PRIME 16777619u

/* The road's centre line, so that a ghost never drives on another one. */
static uint32_t track_hash(const vrx_track *trk)
{
    const vrx_track_segment *segs = vrx_track_segments();
    uint32_t h = FNV_START;
    int i, k;

    for (i = 0; i < trk->header.segment_count; i++) {
        for (k = 0; k < 3; k++) {
            h = (h ^ (uint32_t)segs[i].center[k]) * FNV_PRIME;
        }
    }
    return (h ^ trk->checkpoints[0]) * FNV_PRIME;
}

void vrx_ghost_run_begin(vrx_ghost_run *run)
{
    const vrx_track *trk = vrx_track_get();

    run->recording = run->has_delta = run->has_result = run->improved = 0;
    run->progress = 0;
    run->delta = run->result = 0;
    run->lap.ticks = 0;
    run->lap.count = 0;
    run->lap.segments = trk != NULL ? trk->header.segment_count : 0;
    run->lap.track_hash = trk != NULL ? track_hash(trk) : 0;
    if (run->best.segments != run->lap.segments ||
        run->best.track_hash != run->lap.track_hash) {
        run->best.ticks = 0;
    }
}

/* A copy without the samples that are not used: a whole one takes too long
 * for a picture on the Saturn. */
static void copy(vrx_ghost *to, const vrx_ghost *from)
{
    to->ticks = from->ticks;
    to->track_hash = from->track_hash;
    to->segments = from->segments;
    to->count = from->count;
    memcpy(to->reached, from->reached,
           from->segments * sizeof from->reached[0]);
    memcpy(to->sample, from->sample, from->count * sizeof from->sample[0]);
}

static void add_sample(vrx_ghost *g, const vrx_vehicle_state *body)
{
    vrx_ghost_sample *s = &g->sample[g->count++];
    int i;

    for (i = 0; i < 3; i++) {
        s->position[i] = body->position[i];
        s->rotation[i] = body->rotation[i];
    }
    s->steering = (int16_t)body->steering_angle;
    for (i = 0; i < 4; i++) {
        fx32 x = body->suspension_length[i] >> 9;

        s->suspension[i] = (uint8_t)(x < 0 ? 0 : x > 255 ? 255 : x);
    }
}

/* The lap just completed; 1 when it is the best. */
static int lap_done(vrx_ghost_run *run, uint32_t ticks,
                    const vrx_vehicle_state *body)
{
    int better = run->best.ticks == 0 || ticks < run->best.ticks;

    run->has_result = 1;
    run->result = run->best.ticks != 0
                      ? (int32_t)ticks - (int32_t)run->best.ticks : 0;
    run->improved = 0;
    if (!run->recording || !better || ticks == 0) {
        return 0;
    }
    add_sample(&run->lap, body);
    while (++run->progress < run->lap.segments) {
        run->lap.reached[run->progress] = (uint16_t)ticks;
    }
    run->lap.ticks = ticks;
    copy(&run->best, &run->lap);
    run->lap.ticks = 0;
    run->improved = 1;
    return 1;
}

/* Forward steps only, and none across a crossing of the road (an eighth of
 * the lap at once). Returns 1 on a new segment. */
static int advance(vrx_ghost_run *run, int segment, uint32_t t)
{
    const vrx_track *trk = vrx_track_get();
    int n = run->lap.segments, along;

    if (trk == NULL || n == 0) {
        return 0;
    }
    along = (segment - trk->checkpoints[0] + n) % n;
    if (along <= run->progress || along - run->progress > n / 8) {
        return 0;
    }
    while (run->progress < along) {
        run->lap.reached[++run->progress] = (uint16_t)t;
    }
    return 1;
}

int vrx_ghost_run_tick(vrx_ghost_run *run, const vrx_lap_state *lap,
                       vrx_lap_event event, const vrx_vehicle_state *body)
{
    uint32_t t = lap->current_ticks;
    int saved = 0;

    if (event == VRX_LAP_EVENT_COMPLETED) {
        saved = lap_done(run, lap->last_ticks, body);
    }
    if (event == VRX_LAP_EVENT_COMPLETED || event == VRX_LAP_EVENT_STARTED) {
        run->recording = 1;
        run->progress = 0;
        run->has_delta = 0;
        run->lap.count = 0;
        run->lap.reached[0] = 0;
    }
    if (lap->phase != VRX_LAP_RUNNING) {
        return saved;
    }
    if (t > VRX_GHOST_MAX_TICKS) {
        run->recording = 0; /* too long to keep */
        return saved;
    }
    if (run->recording && t % VRX_GHOST_EVERY == 0) {
        add_sample(&run->lap, body);
    }
    if (advance(run, lap->segment, t) && run->best.ticks != 0) {
        run->has_delta = 1;
        run->delta = (int32_t)t -
                     (int32_t)run->best.reached[run->progress];
    }
    return saved;
}

static fx32 between(fx32 a, fx32 b, int64_t num, int64_t den)
{
    return (fx32)(a + ((int64_t)b - a) * num / den);
}

int vrx_ghost_pose(const vrx_ghost *g, uint32_t tick, vrx_vehicle_state *body)
{
    const vrx_ghost_sample *a, *b;
    uint32_t i = tick / VRX_GHOST_EVERY;
    int64_t num = tick % VRX_GHOST_EVERY, den = VRX_GHOST_EVERY;
    fx_vec3 way;
    fx32 speed;
    int k;

    if (g->ticks == 0 || tick >= g->ticks || i + 1 >= g->count) {
        return 0;
    }
    if (i + 2 == g->count) { /* the last step, up to the line, is shorter */
        den = (int64_t)g->ticks - i * VRX_GHOST_EVERY;
    }
    a = &g->sample[i];
    b = a + 1;
    memset(body, 0, sizeof *body);
    for (k = 0; k < 3; k++) {
        int turn = (int16_t)(fx_turn)(b->rotation[k] - a->rotation[k]);

        body->position[k] = between(a->position[k], b->position[k], num, den);
        body->rotation[k] = (fx_turn)(a->rotation[k] + turn * num / den);
    }
    body->steering_angle = between(a->steering, b->steering, num, den);
    way.x = b->position[0] - a->position[0];
    way.y = 0;
    way.z = b->position[2] - a->position[2];
    speed = (fx32)((int64_t)fx_vec3_len(way) * VRX_SIM_HZ / den);
    for (k = 0; k < 4; k++) {
        body->suspension_length[k] = between(
            (fx32)a->suspension[k] << 9, (fx32)b->suspension[k] << 9, num,
            den);
        body->wheel_speed[k] = speed;
    }
    return 1;
}

/* ---- The save ---------------------------------------------------------- */

#define SAVE_VERSION 1u
#define SAVE_MAGIC   0x56525847u /* "VRXG" */
#define HEADER       20u
#define SAMPLE_BYTES 24u

static uint8_t *put16(uint8_t *p, uint32_t x)
{
    p[0] = (uint8_t)(x >> 8);
    p[1] = (uint8_t)x;
    return p + 2;
}

static uint8_t *put32(uint8_t *p, uint32_t x)
{
    return put16(put16(p, x >> 16), x);
}

static uint32_t get16(const uint8_t **p)
{
    uint32_t x = (uint32_t)(*p)[0] << 8 | (*p)[1];

    *p += 2;
    return x;
}

static uint32_t get32(const uint8_t **p)
{
    uint32_t high = get16(p);

    return high << 16 | get16(p);
}

static uint32_t checksum(const uint8_t *p, uint32_t size)
{
    uint32_t h = FNV_START;

    while (size-- > 0) {
        h = (h ^ *p++) * FNV_PRIME;
    }
    return h;
}

uint32_t vrx_ghost_save(const vrx_ghost *g, uint32_t key, uint8_t *out)
{
    uint8_t *p = put32(out, SAVE_MAGIC);
    int i, k;

    p = put32(p, SAVE_VERSION << 24 | (key & 0xFFFFFFu));
    p = put32(p, g->track_hash);
    p = put32(p, g->ticks);
    p = put16(p, g->segments);
    p = put16(p, g->count);
    for (i = 0; i < g->segments; i++) {
        p = put16(p, g->reached[i]);
    }
    for (i = 0; i < g->count; i++) {
        const vrx_ghost_sample *s = &g->sample[i];

        for (k = 0; k < 3; k++) {
            p = put32(p, (uint32_t)s->position[k]);
        }
        for (k = 0; k < 3; k++) {
            p = put16(p, s->rotation[k]);
        }
        p = put16(p, (uint16_t)s->steering);
        for (k = 0; k < 4; k++) {
            *p++ = s->suspension[k];
        }
    }
    p = put32(p, checksum(out, (uint32_t)(p - out)));
    return (uint32_t)(p - out);
}

int vrx_ghost_load(vrx_ghost *g, uint32_t key, const uint8_t *in,
                   uint32_t size)
{
    const uint8_t *p = in, *check;
    uint32_t hash, ticks, segments, count, i;
    int k;

    g->ticks = 0;
    if (size < HEADER + 4u || get32(&p) != SAVE_MAGIC ||
        get32(&p) != (SAVE_VERSION << 24 | (key & 0xFFFFFFu))) {
        return 0;
    }
    hash = get32(&p);
    ticks = get32(&p);
    segments = get16(&p);
    count = get16(&p);
    check = in + size - 4;
    if (ticks == 0 || ticks > VRX_GHOST_MAX_TICKS + 1u ||
        segments > VRX_TRACK_MAX_SEGMENTS ||
        count != (ticks + VRX_GHOST_EVERY - 1u) / VRX_GHOST_EVERY + 1u ||
        size != HEADER + 2u * segments + SAMPLE_BYTES * count + 4u ||
        get32(&check) != checksum(in, size - 4u)) {
        return 0;
    }
    g->track_hash = hash;
    g->segments = (uint16_t)segments;
    g->count = (uint16_t)count;
    for (i = 0; i < segments; i++) {
        g->reached[i] = (uint16_t)get16(&p);
    }
    for (i = 0; i < count; i++) {
        vrx_ghost_sample *s = &g->sample[i];

        for (k = 0; k < 3; k++) {
            s->position[k] = (fx32)get32(&p);
        }
        for (k = 0; k < 3; k++) {
            s->rotation[k] = (fx_turn)get16(&p);
        }
        s->steering = (int16_t)get16(&p);
        for (k = 0; k < 4; k++) {
            s->suspension[k] = *p++;
        }
    }
    g->ticks = ticks;
    return 1;
}

/* ---- The small save (D-SFT-3) -------------------------------------------
 *
 * Five poses a second. A position is what is left when the car would have
 * gone on as in the step before; the same rounded values go into the next
 * guess here and there, so errors do not add up. */

#define PACK_MAGIC  0x56525850u /* "VRXP" */
#define PACK_HEADER 60u
#define PACK_STEP   3 /* samples */
#define PACK_BYTES  6u
#define PACK_TICKS  ((uint32_t)(PACK_STEP * VRX_GHOST_EVERY))

/* Units of a position: 1/32 m, height 1/64 m. */
static const uint8_t g_unit[3] = { 11, 10, 11 };

typedef struct pack_state {
    int32_t at[3], step[3];
    int32_t yaw, turn; /* 1024 = one turn */
} pack_state;

static int32_t wrap(int32_t yaw)
{
    return ((yaw + 512) & 1023) - 512;
}

static int32_t limit(int32_t x)
{
    return x < -127 ? -127 : x > 127 ? 127 : x;
}

static void pack_start(pack_state *s, const vrx_ghost_sample *a)
{
    int k;

    for (k = 0; k < 3; k++) {
        s->at[k] = a->position[k] >> g_unit[k];
        s->step[k] = 0;
    }
    s->yaw = a->rotation[0] >> 6;
    s->turn = 0;
}

/* On by one step: rest[0..2] of the position, rest[3] of the yaw. */
static void pack_next(pack_state *s, const int8_t rest[4])
{
    int k;

    for (k = 0; k < 3; k++) {
        s->step[k] += rest[k];
        s->at[k] += s->step[k];
    }
    s->turn = wrap(s->turn + rest[3]);
    s->yaw = (s->yaw + s->turn) & 1023;
}

static uint8_t *put_pose(uint8_t *p, const vrx_ghost_sample *s)
{
    int k;

    for (k = 0; k < 3; k++) {
        p = put32(p, (uint32_t)s->position[k]);
    }
    for (k = 0; k < 3; k++) {
        p = put16(p, s->rotation[k]);
    }
    return p;
}

static void get_pose(const uint8_t **p, vrx_ghost_sample *s)
{
    int k;

    for (k = 0; k < 3; k++) {
        s->position[k] = (fx32)get32(p);
    }
    for (k = 0; k < 3; k++) {
        s->rotation[k] = (fx_turn)get16(p);
    }
}

uint32_t vrx_ghost_pack(const vrx_ghost *g, uint32_t key, uint32_t serial,
                        uint8_t out[VRX_GHOST_PACK_MAX])
{
    uint32_t steps, i;
    uint8_t *p = out;
    pack_state s;
    int k;

    if (g->ticks == 0) {
        return 0;
    }
    steps = (g->ticks - 1u) / PACK_TICKS;
    if (PACK_HEADER + PACK_BYTES * steps + 4u > VRX_GHOST_PACK_MAX) {
        return 0;
    }
    p = put32(p, PACK_MAGIC);
    p = put32(p, SAVE_VERSION << 24 | (key & 0xFFFFFFu));
    p = put32(p, serial);
    p = put32(p, g->track_hash);
    p = put32(p, g->ticks);
    for (k = 0; k < 4; k++) {
        *p++ = g->sample[0].suspension[k];
    }
    p = put_pose(p, &g->sample[0]);
    p = put_pose(p, &g->sample[g->count - 1]);
    pack_start(&s, &g->sample[0]);
    for (i = 1; i <= steps; i++) {
        const vrx_ghost_sample *a = &g->sample[i * PACK_STEP];
        int8_t rest[4];

        for (k = 0; k < 3; k++) {
            rest[k] = (int8_t)limit((a->position[k] >> g_unit[k]) - s.at[k] -
                                    s.step[k]);
        }
        rest[3] = (int8_t)limit(wrap((a->rotation[0] >> 6) - s.yaw - s.turn));
        pack_next(&s, rest);
        for (k = 0; k < 4; k++) {
            *p++ = (uint8_t)rest[k];
        }
        for (k = 1; k < 3; k++) {
            *p++ = (uint8_t)limit((int16_t)a->rotation[k] >> 7);
        }
    }
    p = put32(p, checksum(out, (uint32_t)(p - out)));
    return (uint32_t)(p - out);
}

int vrx_ghost_packed(const uint8_t *in, uint32_t size, uint32_t *key,
                     uint32_t *serial)
{
    const uint8_t *p = in, *check = in + size - 4;
    uint32_t version;

    if (size < PACK_HEADER + 4u || size > VRX_GHOST_PACK_MAX ||
        get32(&p) != PACK_MAGIC) {
        return 0;
    }
    version = get32(&p);
    if (version >> 24 != SAVE_VERSION ||
        get32(&check) != checksum(in, size - 4u)) {
        return 0;
    }
    *key = version & 0xFFFFFFu;
    *serial = get32(&p);
    return 1;
}

/* A sample `num` of `den` of the way from a to b. */
static void mix(vrx_ghost_sample *to, const vrx_ghost_sample *a,
                const vrx_ghost_sample *b, int num, int den)
{
    int k;

    for (k = 0; k < 3; k++) {
        int turn = (int16_t)(fx_turn)(b->rotation[k] - a->rotation[k]);

        to->position[k] = between(a->position[k], b->position[k], num, den);
        to->rotation[k] = (fx_turn)(a->rotation[k] + turn * num / den);
    }
}

/* The two samples between b and c on a smooth line through a, b, c, d. */
static void smooth(vrx_ghost_sample *to, const vrx_ghost_sample *a,
                   const vrx_ghost_sample *b, const vrx_ghost_sample *c,
                   const vrx_ghost_sample *d)
{
    int k;

    mix(&to[0], b, c, 1, 3);
    mix(&to[1], b, c, 2, 3);
    for (k = 0; k < 3; k++) {
        int64_t pa = a->position[k], pb = b->position[k];
        int64_t pc = c->position[k], pd = d->position[k];

        to[0].position[k] = (fx32)((-4 * pa + 42 * pb + 18 * pc - 2 * pd) /
                                   54);
        to[1].position[k] = (fx32)((-2 * pa + 18 * pb + 42 * pc - 4 * pd) /
                                   54);
    }
}

/* When the poses pass each segment. */
static void find_reached(vrx_ghost *g, const vrx_track *trk)
{
    int n = g->segments, hint = -1, progress = 0, i;
    uint32_t before = 0;

    g->reached[0] = 0;
    for (i = 0; i < g->count; i++) {
        uint32_t t = i + 1 < g->count ? (uint32_t)i * VRX_GHOST_EVERY
                                      : g->ticks;
        vrx_track_hit hit;
        int along, steps, k;

        if (!vrx_track_detect(g->sample[i].position, hint, &hit)) {
            break;
        }
        hint = hit.segment;
        along = (hint - trk->checkpoints[0] + n) % n;
        steps = along - progress;
        if (steps > 0 && steps <= n / 8) {
            for (k = 1; k <= steps; k++) {
                g->reached[progress + k] =
                    (uint16_t)(before + (t - before) * (uint32_t)k /
                                            (uint32_t)steps);
            }
            progress = along;
            before = t;
        }
    }
    while (++progress < n) {
        g->reached[progress] = (uint16_t)g->ticks;
    }
}

int vrx_ghost_unpack(vrx_ghost *g, uint32_t key, const uint8_t *in,
                     uint32_t size)
{
    const vrx_track *trk = vrx_track_get();
    const uint8_t *p = in + 12;
    uint32_t found, serial, ticks, steps, i;
    vrx_ghost_sample *at = g->sample, *end;
    pack_state s;
    int k;

    g->ticks = 0;
    if (trk == NULL || !vrx_ghost_packed(in, size, &found, &serial) ||
        found != (key & 0xFFFFFFu) || get32(&p) != track_hash(trk)) {
        return 0;
    }
    ticks = get32(&p);
    steps = ticks == 0 ? 0 : (ticks - 1u) / PACK_TICKS;
    if (ticks == 0 || ticks > VRX_GHOST_MAX_TICKS ||
        size != PACK_HEADER + PACK_BYTES * steps + 4u) {
        return 0;
    }
    g->track_hash = track_hash(trk);
    g->segments = trk->header.segment_count;
    g->count = (uint16_t)((ticks + VRX_GHOST_EVERY - 1u) / VRX_GHOST_EVERY +
                          1u);
    end = &at[g->count - 1];
    for (i = 0; i < g->count; i++) {
        at[i].steering = 0;
        for (k = 0; k < 4; k++) {
            at[i].suspension[k] = p[k];
        }
    }
    p += 4;
    get_pose(&p, &at[0]);
    get_pose(&p, end);
    pack_start(&s, &at[0]);
    for (i = 1; i <= steps; i++) {
        vrx_ghost_sample *to = &at[i * PACK_STEP];
        int8_t rest[4];

        for (k = 0; k < 4; k++) {
            rest[k] = (int8_t)*p++;
        }
        pack_next(&s, rest);
        for (k = 0; k < 3; k++) {
            to->position[k] = (fx32)((uint32_t)s.at[k] << g_unit[k]);
        }
        to->rotation[0] = (fx_turn)(s.yaw << 6);
        for (k = 1; k < 3; k++) {
            to->rotation[k] = (fx_turn)((int8_t)*p++ * 128);
        }
    }
    for (i = 0; i < steps; i++) {
        vrx_ghost_sample *b = &at[i * PACK_STEP], *c = b + PACK_STEP;

        smooth(b + 1, i > 0 ? b - PACK_STEP : b, b, c,
               i + 2 <= steps ? c + PACK_STEP : c);
    }
    for (i = steps * PACK_STEP + 1; i + 1 < g->count; i++) {
        mix(&at[i], &at[steps * PACK_STEP], end,
            (int)(i * VRX_GHOST_EVERY - steps * PACK_TICKS),
            (int)(ticks - steps * PACK_TICKS));
    }
    find_reached(g, trk);
    g->ticks = ticks;
    return 1;
}
