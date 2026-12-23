#ifndef VRX_GRAPHICS_VRX_HUD_PANEL_H
#define VRX_GRAPHICS_VRX_HUD_PANEL_H

/* The race HUD as every platform shows it (D-HUD-3): slanted numbers with a
 * dark edge and no boxes. Drawn into two bands of 4-bit pixels, 320 across,
 * for a screen of 240 rows (the PC shows it twice as large). Only what
 * changed is drawn again. Platform-free, integers only, no heap. */

#include <stdint.h>

#include "graphics/vrx_hud_values.h"

/* Colours of the bands, and of what a platform draws beside them. */
enum {
    VRX_HUD_CLEAR = 0,
    VRX_HUD_INK, /* the dark edge */
    VRX_HUD_GOLD_1, /* light to dark, top to bottom of a number */
    VRX_HUD_GOLD_2,
    VRX_HUD_GOLD_3,
    VRX_HUD_GOLD_4,
    VRX_HUD_WHITE,
    VRX_HUD_GREY,
    VRX_HUD_CYAN,
    VRX_HUD_GREEN,
    VRX_HUD_RED,
    VRX_HUD_RED_OFF,
    VRX_HUD_OFF,
    VRX_HUD_COLORS
};
extern const uint8_t vrx_hud_colors[VRX_HUD_COLORS][3]; /* R, G, B */

/* The bands: place, lap and times at the top; speed, revs and gear at the
 * bottom. Four pixels per word, the left one in the highest bits. */
enum { VRX_HUD_BAND_TOP, VRX_HUD_BAND_BOTTOM, VRX_HUD_BANDS };
#define VRX_HUD_BAND_W     320
#define VRX_HUD_BAND_WORDS (VRX_HUD_BAND_W / 4)
#define VRX_HUD_BAND_ROWS  58
#define VRX_HUD_TOP_Y      9 /* screen row of the top band's first */
/* The bottom band's first row, counted up from the end of the screen. */
#define VRX_HUD_BOTTOM_UP  67
/* Place, lap and damage are left of this column, the times right of it. */
#define VRX_HUD_SPLIT      180

typedef uint16_t vrx_hud_band[VRX_HUD_BAND_ROWS][VRX_HUD_BAND_WORDS];
extern vrx_hud_band vrx_hud_bands[VRX_HUD_BANDS];

/* Called with every rectangle of a band that changed, in words and rows. */
typedef void (*vrx_hud_changed)(int band, int word, int row, int words,
                                int rows);

/* Empty bands, then the parts that never change. changed may be NULL. */
void vrx_hud_panel_init(vrx_hud_changed changed);

void vrx_hud_panel_drive(const vrx_hud_values *hud);
/* These two show nothing with NULL; the race also when it has no grid. */
void vrx_hud_panel_times(const vrx_hud_values *hud);
void vrx_hud_panel_race(const vrx_hud_race *race);

/* Columns x0..x1-1 of one row of 4-bit pixels. */
void vrx_hud_span(uint16_t *words, int x0, int x1, int color);

#endif /* VRX_GRAPHICS_VRX_HUD_PANEL_H */
