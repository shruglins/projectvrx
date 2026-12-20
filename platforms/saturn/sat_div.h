#ifndef VRX_SAT_DIV_H
#define VRX_SAT_DIV_H

/* fx32 division on the SH-2 hardware divider (S4-2), about 2.8 us instead of
 * 22 (D-S4-2). Plugged into engine/math/fx32.h by VRX_FX32_DIV_HEADER.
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

#endif /* VRX_SAT_DIV_H */
