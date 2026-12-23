#ifndef VRX_SAT_TEXT_H
#define VRX_SAT_TEXT_H

/* Rectangles and words as quads of the picture (D-SFT-2): the title screen,
 * the intro. In pixels of 352x240, in high-res too. Up to about 15 quads a
 * letter, so not for much text. */

#include "graphics/vrx_quads.h"

void sat_text_rect(vrx_quad_list *list, int x, int y, int w, int h,
                   int color);

/* Centred on column cx, 5x7 letters times `scale`, with a dark shadow. */
void sat_text_quads(vrx_quad_list *list, int cx, int y, int scale, int color,
                    const char *text);

int sat_text_width(const char *text, int scale);

#endif /* VRX_SAT_TEXT_H */
