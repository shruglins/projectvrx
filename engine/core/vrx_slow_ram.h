#ifndef VRX_CORE_VRX_SLOW_RAM_H
#define VRX_CORE_VRX_SLOW_RAM_H

/* VRX_SLOW_RAM before a large static table: it is read a few times per tick
 * at most, so a platform with a second, slower memory may keep it there
 * (D-SCN-4). A platform that has one names a header in VRX_SLOW_RAM_HEADER
 * that defines it; everywhere else it means nothing. Such a table starts as
 * zeros, like any other, and has no initialiser. */

#ifdef VRX_SLOW_RAM_HEADER
#include VRX_SLOW_RAM_HEADER
#else
#define VRX_SLOW_RAM
#endif

#endif /* VRX_CORE_VRX_SLOW_RAM_H */
