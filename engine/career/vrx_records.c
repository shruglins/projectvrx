/* Saved records (D-REC-1..3). See vrx_records.h. */

#include "career/vrx_records.h"

#include <string.h>

#include "physics/vrx_car_params.h"

static const char g_letters[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
#define LETTERS ((int)sizeof g_letters - 1)

static int letter_index(char c)
{
    int i;

    for (i = 0; i < LETTERS; i++) {
        if (g_letters[i] == c) {
            return i;
        }
    }
    return 0; /* a blank */
}

char vrx_records_letter(char letter, int step)
{
    return g_letters[(letter_index(letter) + LETTERS + step) % LETTERS];
}

/* All VRX_RECORD_NAME characters, blanks after the end of `from`. */
static void set_name(char to[VRX_RECORD_NAME + 1], const char *from)
{
    int i, ended = 0;

    for (i = 0; i < VRX_RECORD_NAME; i++) {
        ended |= from[i] == '\0';
        to[i] = ended ? ' ' : g_letters[letter_index(from[i])];
    }
    to[VRX_RECORD_NAME] = '\0';
}

void vrx_records_init(vrx_records *r)
{
    memset(r, 0, sizeof *r);
    set_name(r->last_name, "YOU");
}

int vrx_records_submit(vrx_records *r, int mode, int course, int list,
                       int car, uint32_t ticks)
{
    vrx_record *e;
    int i, k;

    if (mode < 0 || mode >= VRX_RECORD_MODES || course < 0 ||
        course >= VRX_RECORD_COURSES || list < 0 ||
        list >= VRX_RECORD_LISTS || car < 0 || car >= VRX_CAR_PARAMS_COUNT ||
        ticks == 0) {
        return 0;
    }
    e = r->entry[mode][course][list];
    for (i = 0; i < VRX_RECORD_PLACES; i++) {
        if (e[i].ticks == 0 || ticks < e[i].ticks) {
            for (k = VRX_RECORD_PLACES - 1; k > i; k--) {
                e[k] = e[k - 1];
            }
            e[i].ticks = ticks;
            e[i].car = (uint8_t)car;
            memcpy(e[i].name, r->last_name, sizeof e[i].name);
            return i + 1;
        }
    }
    return 0;
}

int vrx_records_submit_lap(vrx_records *r, int mode, int course, int car,
                           uint32_t ticks)
{
    return vrx_records_submit(r, mode, course, VRX_RECORD_LAP, car, ticks);
}

int vrx_records_submit_race(vrx_records *r, int mode, int course,
                            const vrx_race *race, vrx_records_new *out)
{
    int car = race->player.vehicle.car;

    memset(out, 0, sizeof *out);
    out->mode = (uint8_t)mode;
    out->course = (uint8_t)course;
    out->place[VRX_RECORD_LAP] = (uint8_t)vrx_records_submit_lap(
        r, mode, course, car, race->lap[0].best_ticks);
    if (race->finish_place[0] != 0 && race->laps == VRX_RACE_LAPS_DEFAULT) {
        out->place[VRX_RECORD_RACE] = (uint8_t)vrx_records_submit(
            r, mode, course, VRX_RECORD_RACE, car,
            race->finish_tick[0] - race->go_tick);
    }
    return out->place[VRX_RECORD_LAP] || out->place[VRX_RECORD_RACE];
}

void vrx_records_rename(vrx_records *r, const vrx_records_new *made,
                        const char *name)
{
    int list;

    set_name(r->last_name, name);
    if (made->mode >= VRX_RECORD_MODES || made->course >= VRX_RECORD_COURSES) {
        return;
    }
    for (list = 0; list < VRX_RECORD_LISTS; list++) {
        int place = made->place[list];

        if (place >= 1 && place <= VRX_RECORD_PLACES) {
            memcpy(r->entry[made->mode][made->course][list][place - 1].name,
                   r->last_name, sizeof r->last_name);
        }
    }
}

int vrx_records_any(const vrx_records *r, int course)
{
    int mode, list, any = 0;

    if (course < 0 || course >= VRX_RECORD_COURSES) {
        return 0;
    }
    for (mode = 0; mode < VRX_RECORD_MODES; mode++) {
        for (list = 0; list < VRX_RECORD_LISTS; list++) {
            any |= r->entry[mode][course][list][0].ticks != 0;
        }
    }
    return any;
}

/* ---- The save ----------------------------------------------------------
 * "VRXR", version, circuits, last name, the entries (ticks big endian, name,
 * car), and an FNV-1a checksum. Loading goes through vrx_records_submit, so
 * whatever is in the file the lists are in order. */

#define SAVE_VERSION 1

static const uint8_t g_magic[4] = { 'V', 'R', 'X', 'R' };

static void put32(uint8_t *p, uint32_t x)
{
    p[0] = (uint8_t)(x >> 24);
    p[1] = (uint8_t)(x >> 16);
    p[2] = (uint8_t)(x >> 8);
    p[3] = (uint8_t)x;
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 |
           (uint32_t)p[2] << 8 | p[3];
}

static uint32_t checksum(const uint8_t *p, size_t n)
{
    uint32_t h = 0x811C9DC5u;
    size_t i;

    for (i = 0; i < n; i++) {
        h = (h ^ p[i]) * 16777619u;
    }
    return h;
}

void vrx_records_save(const vrx_records *r,
                      uint8_t out[VRX_RECORDS_SAVE_BYTES])
{
    uint8_t *p = out;
    int mode, course, list, i;

    memcpy(p, g_magic, sizeof g_magic);
    p[4] = SAVE_VERSION;
    p[5] = VRX_CIRCUIT_COUNT;
    memcpy(p + 6, r->last_name, VRX_RECORD_NAME);
    p += VRX_RECORDS_SAVE_HEAD;
    for (mode = 0; mode < VRX_RECORD_MODES; mode++) {
        for (course = 0; course < VRX_RECORD_COURSES; course++) {
            for (list = 0; list < VRX_RECORD_LISTS; list++) {
                for (i = 0; i < VRX_RECORD_PLACES; i++) {
                    const vrx_record *e = &r->entry[mode][course][list][i];

                    put32(p, e->ticks);
                    memcpy(p + 4, e->name, VRX_RECORD_NAME);
                    p[4 + VRX_RECORD_NAME] = e->car;
                    p += VRX_RECORDS_SAVE_ENTRY;
                }
            }
        }
    }
    put32(p, checksum(out, VRX_RECORDS_SAVE_BYTES - 4));
}

int vrx_records_load(vrx_records *r, const uint8_t *in, size_t size)
{
    const uint8_t *p = in + VRX_RECORDS_SAVE_HEAD;
    vrx_records_new made;
    char name[VRX_RECORD_NAME + 1] = "";
    int circuits, mode, course, list, i;

    if (size < VRX_RECORDS_SAVE_HEAD + 4 ||
        memcmp(in, g_magic, sizeof g_magic) != 0 || in[4] != SAVE_VERSION) {
        return 0;
    }
    circuits = in[5];
    if (circuits < 1 || circuits > VRX_CIRCUIT_COUNT ||
        size != VRX_RECORDS_SAVE_HEAD +
                    (size_t)VRX_RECORD_MODES * 2u * (size_t)circuits *
                        VRX_RECORD_LISTS * VRX_RECORD_PLACES *
                        VRX_RECORDS_SAVE_ENTRY + 4 ||
        checksum(in, size - 4) != get32(in + size - 4)) {
        return 0;
    }
    vrx_records_init(r);
    for (mode = 0; mode < VRX_RECORD_MODES; mode++) {
        for (course = 0; course < 2 * circuits; course++) {
            int to = course < circuits
                         ? course
                         : course - circuits + VRX_CIRCUIT_COUNT;

            for (list = 0; list < VRX_RECORD_LISTS; list++) {
                for (i = 0; i < VRX_RECORD_PLACES; i++) {
                    memset(&made, 0, sizeof made);
                    made.mode = (uint8_t)mode;
                    made.course = (uint8_t)to;
                    made.place[list] = (uint8_t)vrx_records_submit(
                        r, mode, to, list, p[4 + VRX_RECORD_NAME], get32(p));
                    memcpy(name, p + 4, VRX_RECORD_NAME);
                    vrx_records_rename(r, &made, name);
                    p += VRX_RECORDS_SAVE_ENTRY;
                }
            }
        }
    }
    memcpy(name, in + 6, VRX_RECORD_NAME);
    set_name(r->last_name, name);
    return 1;
}
