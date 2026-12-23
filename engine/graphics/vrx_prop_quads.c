/* Large scenery as quads (D-SCN-1). See vrx_prop_quads.h. */

#include "graphics/vrx_prop_quads.h"

void vrx_prop_quads_add(vrx_quad_list *list, const vrx_view *view,
                        vrx_frame *cm, const vrx_props *props, int index)
{
    const vrx_prop *p = &props->prop[index];
    const vrx_prop_point *point = &props->point[p->first_point];
    const vrx_prop_face *face = &props->face[p->first_face];
    int want = vrx_prop_is_distant(p, view->pos) ? VRX_PROP_DISTANT
                                                 : VRX_PROP_NEAR;
    vrx_view_vertex v[VRX_PROPS_MAX_POINTS];
    uint32_t done = 0;
    int32_t eye[3];
    int i, k;

    vrx_frame_move(cm, view, p->x, 0, p->z);
    vrx_prop_eye(p, view->pos, eye);
    for (i = 0; i < p->faces; i++) {
        const vrx_prop_face *f = &face[i];

        if (!(f->flags & want) || !vrx_prop_faces(f, point, eye)) {
            continue;
        }
        for (k = 0; k < 4; k++) {
            unsigned j = f->v[k];

            if (!(done & (1u << j))) {
                vrx_frame_point(cm, point[j].x, point[j].y, point[j].z,
                                &v[j]);
                done |= 1u << j;
            }
        }
        vrx_quad_add(list, &v[f->v[0]], &v[f->v[1]], &v[f->v[2]],
                     &v[f->v[3]], f->color);
    }
}
