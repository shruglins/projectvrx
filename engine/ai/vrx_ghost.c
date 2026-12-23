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
    run->best = run->lap;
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
