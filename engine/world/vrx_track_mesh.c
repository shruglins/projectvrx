/* Road-mesh builder (S3b-3, D-S3-17). See engine/world/vrx_track_mesh.h.
 *
 * fx32-only and deterministic; no heap, no I/O, no library types - the
 * render core (engine/graphics/vrx_render.c) converts the output to
 * small3dlib units and adds the render-only lift (D-S3-18).
 */

#include <stddef.h>

#include "world/vrx_track_mesh.h"
#include "math/fx_trig.h"
#include "math/fx_vec3.h"

/* Unit +Y world up (Q16.16). */
#define VRX_MESH_UP_Y ((fx32)VRX_ONE)

uint16_t vrx_track_mesh_build(const vrx_track_segment *segs,
                              uint16_t count, fx32 *verts_out)
{
    uint16_t i;

    if (segs == NULL || verts_out == NULL) {
        return 0;
    }
    if (count == 0 || count > VRX_TRACK_MAX_SEGMENTS) {
        return 0;
    }

    for (i = 0; i < count; i++) {
        const vrx_track_segment *s = &segs[i];
        fx_vec3 t, right, up, off;
        fx32 ls, rs, half, lat, ver;
        fx32 sn, cs;

        if (s->width <= 0) {
            return 0; /* degenerate road (D-S3-16 rejects at init too) */
        }

        /* Tangent as a vector; reject degenerate/saturated lengths. */
        t.x = s->tangent[0];
        t.y = s->tangent[1];
        t.z = s->tangent[2];
        ls = fx_vec3_len_sq(t);
        if (ls == 0 || ls == VRX_INT32_MAX_FX) {
            return 0;
        }

        /* right = tangent x +Y (binding left-handed cross; +X when the
         * tangent is +Z, docs/track_format.md section 5), normalised.
         * Degenerate only for a vertical tangent - rejected via the
         * squared-length check below. */
        {
            fx_vec3 y = { VRX_ZERO, VRX_MESH_UP_Y, VRX_ZERO };
            right = fx_vec3_cross(t, y);
        }
        rs = fx_vec3_len_sq(right);
        if (rs == 0 || rs == VRX_INT32_MAX_FX) {
            return 0;
        }
        fx_vec3_normalize(&right);

        /* up = right x tangent: the triple product gives Y - t*t.y,
         * i.e. always the +Y hemisphere (unit since |t| = |right| = 1
         * and right _|_ tangent). */
        up = fx_vec3_cross(right, t);

        /* Edge offsets: lat = (width/2)*cos(bank) lateral, ver =
         * (width/2)*sin(bank) vertical; +banking raises the LEFT edge
         * (format section 5). half = width/2 is exact in fx32. */
        half = s->width >> 1;
        sn = fx_sin(s->banking);
        cs = fx_cos(s->banking);
        lat = fx32_mul(half, cs);
        ver = fx32_mul(half, sn);
        /* S5-7 (D-S5-20): the offset points to the RIGHT edge (vertex
         * 2i is at +right), so + banking LOWERS it: the left edge goes up,
         * as format section 5 says. Before S5-7 the sign was the other
         * way round; no circuit had banking, so nothing changed. */
        off = fx_vec3_sub(fx_vec3_scale(right, lat), fx_vec3_scale(up, ver));

        {
            fx_vec3 center = { s->center[0], s->center[1], s->center[2] };
            fx_vec3 left = fx_vec3_add(center, off);
            fx_vec3 redge = fx_vec3_sub(center, off);
            fx32 *v = &verts_out[(size_t)i * 6];
            v[0] = left.x;  v[1] = left.y;  v[2] = left.z;
            v[3] = redge.x; v[4] = redge.y; v[5] = redge.z;
        }
    }

    return (uint16_t)(count * 2);
}
