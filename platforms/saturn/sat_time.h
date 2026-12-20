#ifndef VRX_SAT_TIME_H
#define VRX_SAT_TIME_H

/* Short timings with the SH-2 free-running timer at clock/32: 1.19 us per
 * count, wraps after 78 ms. Longer spans: add up shorter ones. */

#include <yaul.h>

#include <stdint.h>

static inline void sat_time_init(void)
{
    cpu_frt_init(CPU_FRT_CLOCK_DIV_32);
}

static inline uint16_t sat_time_now(void)
{
    return cpu_frt_count_get();
}

/* Counts since `start`; correct across one wrap. */
static inline uint32_t sat_time_since(uint16_t start)
{
    return (uint16_t)(sat_time_now() - start);
}

/* 32 / 26.8741 MHz = 1.1907 us (NTSC, 320-pixel mode). Good to about
 * 350000 counts (0.4 s). */
static inline uint32_t sat_time_us(uint32_t counts)
{
    return counts * 11907u / 10000u;
}

#endif /* VRX_SAT_TIME_H */
