/* Low work RAM. See sat_lwram.h. */

#include "sat_lwram.h"

#include <yaul.h>

#include <stdint.h>

/* From the linker (sat_low.x). */
extern uint32_t sat_low_zero_start[], sat_low_uncached_end[];

static void clear(volatile uint32_t *from, volatile uint32_t *to)
{
    while (from < to) {
        *from++ = 0;
    }
}

void sat_lwram_init(void)
{
    /* The uncached part follows the cached one; all of it past the cache. */
    clear((uint32_t *)(0x20000000u | (uint32_t)sat_low_zero_start),
          sat_low_uncached_end);
}
