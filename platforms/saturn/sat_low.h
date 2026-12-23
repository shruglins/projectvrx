#ifndef SAT_LOW_H
#define SAT_LOW_H

/* The part of the program that runs from the low work RAM (D-LOW-1): menus,
 * career, saves, what builds a circuit, and the tables of every circuit. It
 * is slower there, so nothing that a race needs in every picture. The
 * Makefile lists the files (LOW_SRCS); VRX_SLOW_CODE marks single functions.
 *
 * It is the file LOW.BIN on the disc, read once at the start, before anything
 * in it is used. */

#include <stdbool.h>
#include <stdint.h>

/* False if it could not be read: the game cannot run then. After
 * sat_time_init and sat_slave_init. */
bool sat_low_load(void);

typedef struct sat_low_info {
    uint32_t bytes, ms;
    int tries;
} sat_low_info;

const sat_low_info *sat_low_loaded(void);

#endif /* SAT_LOW_H */
