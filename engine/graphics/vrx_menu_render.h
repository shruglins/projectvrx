#ifndef VRX_GRAPHICS_VRX_MENU_RENDER_H
#define VRX_GRAPHICS_VRX_MENU_RENDER_H

/* The pre-race menus in the PC framebuffer (D-MENU-3): the items of
 * vrx_menu_layout drawn with the overlay primitives, each car view with
 * one small render of vrx_render_frame. SDL-free, so the tests and the
 * preview tool draw it too. Clears the opponent list of vrx_render. */

#include <stdint.h>

#include "graphics/vrx_menu.h"

/* Draw the whole menu screen into an RGB888 VRX_RENDER_WIDTH x
 * VRX_RENDER_HEIGHT framebuffer. */
void vrx_menu_render(vrx_menu *menu, uint8_t *framebuffer_rgb);

/* The same for any `count` items (the podium, D-SHOW-3). */
void vrx_menu_render_items(const vrx_menu_draw *items, int count,
                           uint8_t *framebuffer_rgb);

#endif /* VRX_GRAPHICS_VRX_MENU_RENDER_H */
