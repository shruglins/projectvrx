#ifndef VRX_SAT_SKY_H
#define VRX_SAT_SKY_H

/* The sky picture behind the race (D-SKY-1): a 256-colour bitmap on the VDP2's
 * NBG1, behind VDP1, that turns with the camera and stands on the horizon.
 * It costs no VDP1 time and a few register writes per picture. Without it
 * (hidden, or not loaded) the plain sky of the back screen shows. */

#include <stdbool.h>
#include <stdint.h>

#include "graphics/vrx_quads.h"

/* What loading the picture did, for the runner. */
typedef struct sat_sky_load {
    uint32_t bytes;  /* of SAT_SKY_BYTES; fewer: no sky picture */
    uint32_t errors; /* video RAM words that did not read back as written */
    uint32_t ms;     /* all tries */
    int tries;
} sat_sky_load;

/* tools/gen_sky.py: a sector of colours, then 1024x256 pixels. */
#define SAT_SKY_BYTES (2048u + 1024u * 256u)

/* SKY.BIN of the disc to video RAM, once, at boot. Needs sat_time_init. */
void sat_sky_init(void);

/* The picture's colours for the weather that is set: as painted, or a closed
 * grey sky with little contrast (D-RAIN-4). */
void sat_sky_colors(void);

/* The part of the sky this view sees, or no sky. Both show together with the
 * next picture. */
void sat_sky_view(const vrx_view *view);
void sat_sky_hide(void);

const sat_sky_load *sat_sky_loaded(void);

#endif /* VRX_SAT_SKY_H */
