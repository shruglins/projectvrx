/* Low work RAM. See sat_lwram.h. */

#include "sat_lwram.h"

#include <yaul.h>

#include <stdint.h>

/* From the linker: the ends of the two sections. */
extern uint32_t __start_sat_lwram[], __stop_sat_lwram[];
extern uint32_t __start_sat_lwram_uncached[], __stop_sat_lwram_uncached[];

static void clear(volatile uint32_t *from, volatile uint32_t *to)
{
    while (from < to) {
        *from++ = 0;
    }
}

void sat_lwram_init(void)
{
    clear(__start_sat_lwram, __stop_sat_lwram);
    clear(__start_sat_lwram_uncached, __stop_sat_lwram_uncached);
}
