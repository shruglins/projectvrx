#ifndef VRX_SAT_DIV_H
#define VRX_SAT_DIV_H

/* fx32 arithmetic on the SH-2's own hardware, plugged into
 * engine/math/fx32.h by VRX_FX32_DIV_HEADER: division on the divider (S4-2),
 * about 2.8 us instead of 22 (D-S4-2), and points through a matrix with
 * mac.l (D-SFD-1).
 *
 * The divider is one shared unit per CPU: interrupt handlers must not use
 * fx32_div, or anything else that divides through it. */

#include <stdint.h>

#define SAT_DIVU_DVSR   (*(volatile int32_t *)0xFFFFFF00)
#define SAT_DIVU_DVDNTH (*(volatile int32_t *)0xFFFFFF10)
#define SAT_DIVU_DVDNTL (*(volatile int32_t *)0xFFFFFF14)

static inline int32_t vrx_fx32_divide(int32_t n, int32_t d, int32_t *rem)
{
    int32_t q;

    SAT_DIVU_DVSR = d;
    SAT_DIVU_DVDNTH = n >> 16;
    SAT_DIVU_DVDNTL = (int32_t)((uint32_t)n << 16); /* starts the division */
    q = SAT_DIVU_DVDNTL;                            /* waits for the result */
    *rem = SAT_DIVU_DVDNTH;
    return q;
}

/* The division takes 39 cycles, in which the CPU can go on. */
static inline int32_t vrx_fx32_divide_start(int32_t n, int32_t d)
{
    SAT_DIVU_DVSR = d;
    SAT_DIVU_DVDNTH = n >> 16;
    SAT_DIVU_DVDNTL = (int32_t)((uint32_t)n << 16);
    return 0;
}

static inline int32_t vrx_fx32_divide_end(int32_t started)
{
    (void)started;
    return SAT_DIVU_DVDNTL; /* waits if it is not done yet */
}

static inline void vrx_fx32_transform(const int32_t m[12], const int32_t p[3],
                                      int32_t out[3])
{
    int i;

    for (i = 0; i < 3; i++) {
        uint32_t high, low;

        __asm__("clrmac\n\t"
                "mac.l @%0+, @%1+\n\t"
                "mac.l @%0+, @%1+\n\t"
                "mac.l @%0+, @%1+\n\t"
                "add #-12, %1\n\t"
                "sts mach, %2\n\t"
                "sts macl, %3\n\t"
                "xtrct %2, %3" /* the middle 32 bits */
                : "+r"(m), "+r"(p), "=&r"(high), "=&r"(low)
                : "m"(*(const int32_t(*)[3])m), "m"(*(const int32_t(*)[3])p)
                : "mach", "macl");
        out[i] = (int32_t)low + *m++;
    }
}

#endif /* VRX_SAT_DIV_H */
