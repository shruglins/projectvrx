#ifndef VRX_CAREER_VRX_RECORDS_H
#define VRX_CAREER_VRX_RECORDS_H

/* Saved records (owner task 2026-12-23, D-REC-1..3): the best laps and the
 * best race times of every course, each with a name and the car. Rules and
 * state only: no heap, no I/O. The backend owns the table, which is about
 * 3 KB, and keeps the save. */

#include <stddef.h>
#include <stdint.h>

#include "ai/vrx_race.h"
#include "world/vrx_circuits.h"

/* A course is a circuit driven one way: circuit, or circuit +
 * VRX_CIRCUIT_COUNT when it is reversed. */
#define VRX_RECORD_COURSES (2 * VRX_CIRCUIT_COUNT)
#define VRX_RECORD_PLACES  5
#define VRX_RECORD_NAME    5 /* letters */

/* Career cars have upgrades, so their times stand apart (D-REC-2). */
typedef enum vrx_record_mode {
    VRX_RECORD_ARCADE = 0,
    VRX_RECORD_CAREER,
    VRX_RECORD_MODES
} vrx_record_mode;

typedef enum vrx_record_list {
    VRX_RECORD_LAP = 0,
    VRX_RECORD_RACE, /* VRX_RACE_LAPS_DEFAULT laps, from GO */
    VRX_RECORD_LISTS
} vrx_record_list;

typedef struct vrx_record {
    uint32_t ticks; /* 0 = free */
    char name[VRX_RECORD_NAME + 1]; /* always VRX_RECORD_NAME characters */
    uint8_t car;    /* vrx_car_params number */
} vrx_record;

typedef struct vrx_records {
    vrx_record entry[VRX_RECORD_MODES][VRX_RECORD_COURSES][VRX_RECORD_LISTS]
                    [VRX_RECORD_PLACES]; /* best first */
    char last_name[VRX_RECORD_NAME + 1]; /* for the next record */
} vrx_records;

/* What a race brought: places from 1, 0 = not on that list. */
typedef struct vrx_records_new {
    uint8_t mode, course;
    uint8_t place[VRX_RECORD_LISTS];
} vrx_records_new;

void vrx_records_init(vrx_records *r); /* empty */

/* Put a time on a list, under the last name used. Returns its place from 1,
 * or 0 when it is not good enough (or not valid). Of equal times the older
 * one stays ahead. */
int vrx_records_submit(vrx_records *r, int mode, int course, int list,
                       int car, uint32_t ticks);

/* A lap of any kind of driving, such as a time trial. */
int vrx_records_submit_lap(vrx_records *r, int mode, int course, int car,
                           uint32_t ticks);

/* The player's best lap and, once finished over the default number of laps,
 * race time. Also right for a race that is given up: laps already driven
 * count. Returns 1 when anything is new; *out says what. */
int vrx_records_submit_race(vrx_records *r, int mode, int course,
                            const vrx_race *race, vrx_records_new *out);

/* Name the new entries, and remember the name for the next ones. */
void vrx_records_rename(vrx_records *r, const vrx_records_new *made,
                        const char *name);

/* The letter `step` (+1 or -1) from `letter` in the ones a name can have. */
char vrx_records_letter(char letter, int step);

/* Is there any time of this course? */
int vrx_records_any(const vrx_records *r, int course);

/* The save, the same on every machine, with a version and a checksum. It
 * holds how many circuits there were: a save from a game with fewer still
 * loads. Load returns 0 and leaves *r alone when the bytes are no good. */
#define VRX_RECORDS_SAVE_ENTRY (4 + VRX_RECORD_NAME + 1)
#define VRX_RECORDS_SAVE_HEAD  (4 + 2 + VRX_RECORD_NAME)
#define VRX_RECORDS_SAVE_BYTES                                             \
    (VRX_RECORDS_SAVE_HEAD +                                               \
     VRX_RECORD_MODES * VRX_RECORD_COURSES * VRX_RECORD_LISTS *            \
         VRX_RECORD_PLACES * VRX_RECORDS_SAVE_ENTRY + 4)
void vrx_records_save(const vrx_records *r,
                      uint8_t out[VRX_RECORDS_SAVE_BYTES]);
int vrx_records_load(vrx_records *r, const uint8_t *in, size_t size);

#endif /* VRX_CAREER_VRX_RECORDS_H */
