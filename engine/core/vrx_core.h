#ifndef VRX_CORE_H
#define VRX_CORE_H

/* Shared core entry points. S0: identity only - proves the core compiles
   without any platform dependency (no SDL, no console SDK). */

const char *vrx_core_name(void);
const char *vrx_core_version(void);

#endif /* VRX_CORE_H */
