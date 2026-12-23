/* Large scenery as quads (D-SCN-1). See vrx_prop_quads.h. */

#include "graphics/vrx_prop_quads.h"

/* A prop seen from the camera: its origin in view space, and how far one cm
 * along x, y and z moves a point there, Q24. */
typedef struct prop_frame {
    fx32 origin[3];
    int32_t axis[3][3];
} prop_frame;

static fx32 mul2(fx32 a, fx32 b, fx32 c, fx32 d)
{
    return (fx32)(((int64_t)a * b + (int64_t)c * d) >> 16);
}

/* Q16 per m to Q24 per cm. */
static int32_t per_cm(fx32 v)
{
    return (int32_t)(((int64_t)v * 671089) >> 18); /* 2.56 */
}

static void prop_frame_set(prop_frame *f, const vrx_view *v,
                           const vrx_prop *p)
{
    fx32 x = p->x - v->pos[0], y = -v->pos[1], z = p->z - v->pos[2];
    fx32 ahead = mul2(x, v->sin_yaw, z, v->cos_yaw);

    f->origin[0] = mul2(x, v->zoom_cos_yaw, z, -v->zoom_sin_yaw);
    f->origin[1] = mul2(y, v->zoom_cos_pitch, ahead, -v->zoom_sin_pitch);
    f->origin[2] = mul2(y, v->sin_pitch, ahead, v->cos_pitch);
    f->axis[0][0] = per_cm(v->zoom_cos_yaw);
    f->axis[0][1] = per_cm(-fx32_mul(v->sin_yaw, v->zoom_sin_pitch));
    f->axis[0][2] = per_cm(fx32_mul(v->sin_yaw, v->cos_pitch));
    f->axis[1][0] = 0;
    f->axis[1][1] = per_cm(v->zoom_cos_pitch);
    f->axis[1][2] = per_cm(v->sin_pitch);
    f->axis[2][0] = per_cm(-v->zoom_sin_yaw);
    f->axis[2][1] = per_cm(-fx32_mul(v->cos_yaw, v->zoom_sin_pitch));
    f->axis[2][2] = per_cm(fx32_mul(v->cos_yaw, v->cos_pitch));
}

static void prop_point_view(const prop_frame *f, const vrx_prop_point *p,
                            vrx_view_vertex *out)
{
    out->x = f->origin[0] + (fx32)(((int64_t)p->x * f->axis[0][0] +
                                    (int64_t)p->z * f->axis[2][0]) >> 8);
    out->y = f->origin[1] + (fx32)(((int64_t)p->x * f->axis[0][1] +
                                    (int64_t)p->y * f->axis[1][1] +
                                    (int64_t)p->z * f->axis[2][1]) >> 8);
    out->z = f->origin[2] + (fx32)(((int64_t)p->x * f->axis[0][2] +
                                    (int64_t)p->y * f->axis[1][2] +
                                    (int64_t)p->z * f->axis[2][2]) >> 8);
    vrx_view_project(out);
}

void vrx_prop_quads_add(vrx_quad_list *list, const vrx_view *view,
                        const vrx_props *props, int index)
{
    const vrx_prop *p = &props->prop[index];
    const vrx_prop_point *point = &props->point[p->first_point];
    const vrx_prop_face *face = &props->face[p->first_face];
    int want = vrx_prop_is_distant(p, view->pos) ? VRX_PROP_DISTANT
                                                 : VRX_PROP_NEAR;
    vrx_view_vertex v[VRX_PROPS_MAX_POINTS];
    uint32_t done = 0;
    int32_t eye[3];
    prop_frame frame;
    int i, k;

    prop_frame_set(&frame, view, p);
    vrx_prop_eye(p, view->pos, eye);
    for (i = 0; i < p->faces; i++) {
        const vrx_prop_face *f = &face[i];

        if (!(f->flags & want) || !vrx_prop_faces(f, point, eye)) {
            continue;
        }
        for (k = 0; k < 4; k++) {
            unsigned j = f->v[k];

            if (!(done & (1u << j))) {
                prop_point_view(&frame, &point[j], &v[j]);
                done |= 1u << j;
            }
        }
        vrx_quad_add(list, &v[f->v[0]], &v[f->v[1]], &v[f->v[2]],
                     &v[f->v[3]], f->color);
    }
}
