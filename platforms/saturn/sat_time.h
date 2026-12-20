#ifndef VRX_SAT_TIME_H
#define VRX_SAT_TIME_H

/* Short timings with the SH-2 free-running timer at clock/32: 1.19 us per
 * count (1.12 in the 352 mode), wraps after 78 ms (73). Longer spans: add up shorter ones. */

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

/* 32 / 26.8741 MHz = 1.1907 us (NTSC, 320-pixel mode); the 352-pixel mode
 * runs the CPUs at 28.6364 MHz: 1.1175 us (D-S5-34). Good to about 350000
 * counts (0.4 s). */
static inline uint32_t sat_time_us(uint32_t counts)
{
#ifdef VRX_SCREEN_WIDE
    return counts * 11175u / 10000u;
#else
    return counts * 11907u / 10000u;
#endif
}

#endif /* VRX_SAT_TIME_H */
