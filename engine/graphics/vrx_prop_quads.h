#ifndef VRX_GRAPHICS_VRX_PROP_QUADS_H
#define VRX_GRAPHICS_VRX_PROP_QUADS_H

/* The large scenery (vrx_props.h, D-SCN-1) as screen quads. */

#include "graphics/vrx_quads.h"
#include "world/vrx_props.h"

/* Every face of prop `index` that the camera sees, in drawing order. Each
 * corner is projected once, however many faces share it. `cm`: from
 * vrx_frame_set_cm for this view; it is moved to the prop. */
void vrx_prop_quads_add(vrx_quad_list *list, const vrx_view *view,
                        vrx_frame *cm, const vrx_props *props, int index);

#endif /* VRX_GRAPHICS_VRX_PROP_QUADS_H */
