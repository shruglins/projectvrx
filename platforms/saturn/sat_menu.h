#ifndef VRX_SAT_MENU_H
#define VRX_SAT_MENU_H

/* The pre-race menus on the Saturn (D-MENU-3): the items of vrx_menu_layout
 * as VDP1 quads (fills, frames, track lines, the cars), the text on the
 * VDP2 NBG0 bitmap with the HUD's font. The HUD takes NBG0 back at
 * sat_hud_init. */

#include "graphics/vrx_menu.h"

/* Take NBG0 for the menu text and clear it. Call before the first draw. */
void sat_menu_init(void);

/* Build and start the VDP1 list of the menu's picture; the text is written
 * again only when the screen or the selection changed. The caller shows the
 * picture (sat_video_show). Returns the quads drawn. */
int sat_menu_draw(vrx_menu *menu);

/* The same for items of another page, such as the podium. `changes` is a
 * number that is another one when the words are. */
int sat_menu_draw_items(const vrx_menu_draw *items, int count,
                        uint32_t changes);

/* Hide and clear the menu text. */
void sat_menu_done(void);

#endif /* VRX_SAT_MENU_H */
