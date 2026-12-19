/* Lap timing (S3c, D-S3-39/D-S3-40). See vrx_lap.h. */

#include "world/vrx_lap.h"

#include <string.h>

#include "world/vrx_track.h"

void vrx_lap_init(vrx_lap_state *lap)
{
    memset(lap, 0, sizeof *lap);
    lap->segment = -1;
}

void vrx_lap_restart(vrx_lap_state *lap)
{
    uint32_t last = lap->last_ticks;
    uint32_t best = lap->best_ticks;

    vrx_lap_init(lap);
    lap->last_ticks = last;
    lap->best_ticks = best;
}

/* Ground-plane distance between two points <= limit? int64 Q32, so it is
 * exact for any in-range track position. */
static int within(const fx32 a[3], const fx32 b[3], fx32 limit)
{
    int64_t dx = (int64_t)a[0] - b[0];
    int64_t dz = (int64_t)a[2] - b[2];
    return dx * dx + dz * dz <= (int64_t)limit * limit;
}

static void begin_lap(vrx_lap_state *lap, const vrx_track *trk, uint32_t tick)
{
    lap->phase = VRX_LAP_RUNNING;
    lap->start_tick = tick;
    lap->current_ticks = 0;
    lap->next_checkpoint = trk->header.checkpoint_count > 1 ? 1 : 0;
}

/* Did a forward step of `step` segments from `from` pass index `gate`? */
static int passed(int from, int step, int gate, int count)
{
    int ahead = gate - from;
    if (ahead <= 0) {
        ahead += count;
    }
    return ahead <= step;
}

vrx_lap_event vrx_lap_update(vrx_lap_state *lap, const fx32 position[3],
                             uint32_t tick)
{
    const vrx_track *trk = vrx_track_get();
    const vrx_track_segment *segs = vrx_track_segments();
    vrx_track_hit hit;
    vrx_lap_event event = VRX_LAP_EVENT_NONE;
    int count, from, step, next;
    fx32 lateral, reach;

    if (trk == NULL || segs == NULL || position == NULL ||
        trk->header.checkpoint_count == 0) {
        return VRX_LAP_EVENT_NONE;
    }
    count = trk->header.segment_count;
    if (lap->segment >= count) {
        lap->segment = -1; /* track was re-initialised */
    }
    if (!vrx_track_detect(position, lap->segment, &hit)) {
        return VRX_LAP_EVENT_NONE;
    }

    if (lap->phase == VRX_LAP_UNSEEN) {
        const fx32 *line = segs[trk->checkpoints[0]].center;
        lap->segment = (int16_t)hit.segment;
        if (within(position, line, VRX_LAP_START_ZONE)) {
            lap->phase = VRX_LAP_ARMED;
            memcpy(lap->armed_position, position, sizeof lap->armed_position);
        } else {
            lap->phase = VRX_LAP_WAITING;
        }
        return VRX_LAP_EVENT_NONE;
    }

    from = lap->segment;
    lap->segment = (int16_t)hit.segment;

    if (lap->phase == VRX_LAP_ARMED) {
        if (within(position, lap->armed_position, VRX_LAP_START_MOVE)) {
            return VRX_LAP_EVENT_NONE;
        }
        begin_lap(lap, trk, tick);
        return VRX_LAP_EVENT_STARTED;
    }

    /* Signed shortest step around the loop. Only small forward steps on or
     * near the road can cross a gate. */
    step = (int)hit.segment - from;
    if (step > count / 2) {
        step -= count;
    } else if (step < -(count / 2)) {
        step += count;
    }
    lateral = hit.lateral_offset < VRX_ZERO
                  ? fx32_sub(VRX_ZERO, hit.lateral_offset)
                  : hit.lateral_offset;
    reach = fx32_add(segs[hit.segment].width >> 1, VRX_LAP_GATE_MARGIN);

    if (step > 0 && step <= VRX_LAP_MAX_STEP && lateral <= reach) {
        next = lap->next_checkpoint;
        if (lap->phase == VRX_LAP_RUNNING && next != 0 &&
            passed(from, step, trk->checkpoints[next], count)) {
            lap->next_checkpoint =
                (uint16_t)((next + 1) % trk->header.checkpoint_count);
            event = VRX_LAP_EVENT_CHECKPOINT;
        } else if (passed(from, step, trk->checkpoints[0], count)) {
            if (lap->phase == VRX_LAP_RUNNING && next == 0) {
                lap->last_ticks = tick - lap->start_tick;
                if (lap->best_ticks == 0 ||
                    lap->last_ticks < lap->best_ticks) {
                    lap->best_ticks = lap->last_ticks;
                }
                lap->laps_completed++;
                event = VRX_LAP_EVENT_COMPLETED;
            } else {
                event = VRX_LAP_EVENT_STARTED;
            }
            begin_lap(lap, trk, tick);
        }
    }

    if (lap->phase == VRX_LAP_RUNNING) {
        lap->current_ticks = tick - lap->start_tick;
    }
    return event;
}
