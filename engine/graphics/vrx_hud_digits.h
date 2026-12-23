#ifndef VRX_GRAPHICS_VRX_HUD_DIGITS_H
#define VRX_GRAPHICS_VRX_HUD_DIGITS_H

/* The slanted digits of the race HUD (D-HUD-3), one bit per pixel, written
 * by tools/gen_hud_digits.py. */

#include <stdint.h>

enum {
    VRX_HUD_FONT_PLACE,
    VRX_HUD_FONT_CARS,
    VRX_HUD_FONT_LAP,
    VRX_HUD_FONT_TIME,
    VRX_HUD_FONT_SPEED,
    VRX_HUD_FONT_GEAR,
    VRX_HUD_FONT_COUNT
};

typedef struct vrx_hud_font {
    const char *chars; /* what it has, in this order */
    uint16_t first;    /* of its bytes in vrx_hud_digit_bits */
    uint8_t stride;    /* bytes per row; the highest bit is on the left */
    uint8_t width;     /* pixels, the slant included */
    uint8_t height;    /* rows */
    uint8_t advance;   /* to the next character */
    uint8_t mark_advance; /* the same after ':' and '.' */
    uint8_t outline;   /* pixels of dark edge to add around it */
} vrx_hud_font;

extern const uint8_t vrx_hud_digit_bits[];
extern const vrx_hud_font vrx_hud_fonts[VRX_HUD_FONT_COUNT];

#endif /* VRX_GRAPHICS_VRX_HUD_DIGITS_H */
