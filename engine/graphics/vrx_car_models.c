/* Low-poly car models. See vrx_car_models.h.
 *
 * Proportions from the owner's reference pages (Gran Turismo wiki, read
 * 2026-12-20): length x width x height
 *   BMW 323Ci (E46 coupe, 1999)        4488 x 1757 x 1369 mm
 *   Ford Focus 1.8i Zetec (Mk1 5-door) 4152 x 1702 x 1430 mm
 *   Mazda Eunos Roadster NA '93        3955 x 1675 x 1235 mm
 * The wheelbase is the physics car's (2.55 m) for all three; the overhangs
 * are the real ones, so the lengths come out 0.1-0.3 m off. Each part is a
 * side profile (z, y) pushed out sideways; its half width may change
 * linearly with height (tumblehome of a cabin). */

#include "graphics/vrx_car_models.h"

#include "core/vrx_slow_ram.h"
#include "physics/vrx_physics.h"

#include <stddef.h>

#define CM(x) ((fx32)((x) * 65536 / 100))

/* ---- Definitions, whole centimetres --------------------------------- */

#define MAX_PROFILE 8

typedef struct part_def {
    uint8_t count;                 /* profile points, 3..MAX_PROFILE */
    int16_t z[MAX_PROFILE], y[MAX_PROFILE]; /* round the profile */
    int16_t hw_low, hw_high;       /* half width at the lowest and the
                                    * highest point */
    uint8_t edge_role[MAX_PROFILE]; /* face from point i to point i + 1 */
    uint8_t side_role;
    int16_t x;          /* centre across (0: the car's centre line) */
    uint8_t inner_role; /* x != 0: the side facing the centre line */
} part_def;

typedef struct decal_def {
    uint8_t part, face, role;
    uint8_t u0, u1, v0, v1; /* 1/200 of the face: u from its first edge
                             * point to the next, v from left to right */
} decal_def;

typedef struct model_def {
    const char *name;
    uint8_t part_count, decal_count;
    int16_t fender_y, belt_y, top_split_z;
    part_def part[VRX_CAR_MAX_PARTS];
    decal_def decal[VRX_CAR_MAX_DECALS];
    /* Buggy layout only (saloons leave them 0): planes, CoM height. */
    uint8_t layout;
    int16_t side_x, bumper_z, axle_z, cg_height;
} model_def;

enum { B = VRX_CAR_ROLE_BODY, G = VRX_CAR_ROLE_GLASS, T = VRX_CAR_ROLE_TRIM,
       TL = VRX_CAR_ROLE_TAIL, HL = VRX_CAR_ROLE_HEAD,
       N = VRX_CAR_ROLE_HIDDEN };

/* Faces of a part: edge i joins profile points i and i + 1 (the last edge
 * closes the profile); the two sides follow. */
static const model_def g_defs[VRX_CAR_MODEL_COUNT] = {
    /* BMW 323Ci: long bonnet, fast windscreen, short boot. */
    { "Autobahn 3", 3, 5, 17, 41, 0,
      { { 4, { 193, 193, -238, -238 }, { -32, 17, 17, -32 }, 80, 80,
             { B, N, B, T }, B, 0, 0 },
        { 6, { 193, 193, 75, -200, -238, -238 },
             { 17, 29, 41, 41, 33, 17 }, 80, 80,
             { B, B, B, B, B, T }, B, 0, 0 },
        { 4, { 75, -5, -95, -162 }, { 41, 92, 92, 41 }, 80, 62,
             { G, B, G, N }, G, 0, 0 } },
      { { 1, 0, HL, 20, 180, 8, 60 }, { 1, 0, T, 20, 160, 88, 112 },
        { 1, 0, HL, 20, 180, 140, 192 }, { 1, 4, TL, 30, 120, 6, 60 },
        { 1, 4, TL, 30, 120, 140, 194 } },
      0, 0, 0, 0, 0 },
    /* Ford Focus Mk1: short sloping bonnet, tall cabin, steep hatch, tall
     * rear lights up the pillars. */
    { "Henry F", 3, 5, 17, 47, 0,
      { { 4, { 205, 205, -197, -197 }, { -31, 17, 17, -31 }, 80, 80,
             { B, N, B, T }, B, 0, 0 },
        { 6, { 207, 207, 105, -195, -202, -202 },
             { 17, 25, 47, 47, 42, 17 }, 80, 80,
             { B, B, B, B, B, T }, B, 0, 0 },
        { 4, { 105, 10, -160, -195 }, { 47, 98, 96, 47 }, 80, 63,
             { G, B, G, N }, G, 0, 0 } },
      { { 1, 1, HL, 0, 50, 6, 60 }, { 1, 1, HL, 0, 50, 140, 194 },
        { 1, 0, T, 10, 190, 76, 124 }, { 2, 2, TL, 50, 190, 4, 28 },
        { 2, 2, TL, 50, 190, 172, 196 } },
      0, 0, 0, 0, 0 },
    /* Mazda Eunos Roadster NA: low, open, windshield and roll bar on the
     * deck, cockpit between them. */
    { "Bird Roadster", 4, 4, 17, 35, -20,
      { { 4, { 198, 198, -216, -216 }, { -33, 17, 17, -33 }, 80, 80,
             { B, N, B, T }, B, 0, 0 },
        { 6, { 200, 200, 55, -185, -224, -224 },
             { 17, 22, 35, 35, 28, 17 }, 80, 80,
             { B, B, B, B, B, T }, B, 0, 0 },
        { 4, { -50, -50, -62, -62 }, { 35, 60, 60, 35 }, 55, 55,
             { T, T, T, N }, T, 0, 0 },
        { 4, { 55, 13, 9, 51 }, { 35, 74, 74, 35 }, 66, 58,
             { G, T, G, N }, T, 0, 0 } },
      { { 1, 2, T, 2, 120, 24, 176 }, { 1, 4, TL, 40, 140, 10, 56 },
        { 1, 4, TL, 40, 140, 144, 190 }, { 1, 0, T, 40, 200, 60, 140 } },
      0, 0, 0, 0, 0 },
    /* Dune buggy (buggy-4, D-BUG-20), Meyers Manx style: a low tub with a
     * dark open cockpit, a fender over each exposed wheel, a soft top, a
     * light (chrome) front bumper bar. Ground at y = -50. Parts:
     * VRX_CAR_BUGGY_*. The soft top won over an open windscreen by the
     * owner's rule (fewer quads, soft top on a tie; D-BUG-21); the open
     * windscreen was { 4, { 50, 30, 26, 46 }, { 38, 82, 82, 38 }, 52, 50,
     * { G, T, G, N }, T, 0, 0 }. */
    { "Buggy", 7, 4, 0, 38, 0,
      { { 6, { 172, 175, 50, -125, -155, -155 },
             { -20, 12, 38, 38, 15, -20 }, 55, 55,
             { B, B, T, B, T, T }, B, 0, 0 },
        { 4, { 50, 28, -78, -100 }, { 38, 88, 90, 38 }, 52, 46,
             { G, T, T, N }, G, 0, 0 },
        { 3, { 186, 182, 178 }, { -12, -3, -12 }, 72, 72,
             { HL, N, T }, N, 0, 0 },
        { 3, { 152, 110, 68 }, { 13, 25, 13 }, 16, 16,
             { B, B, T }, B, -71, N },
        { 3, { 152, 110, 68 }, { 13, 25, 13 }, 16, 16,
             { B, B, T }, B, 71, N },
        { 3, { -42, -90, -138 }, { 27, 38, 27 }, 17, 17,
             { B, B, T }, B, -72, N },
        { 3, { -42, -90, -138 }, { 27, 38, 27 }, 17, 17,
             { B, B, T }, B, 72, N } },
      { { 0, 3, TL, 30, 150, 8, 40 }, { 0, 3, TL, 30, 150, 160, 192 },
        { 3, 0, HL, 30, 170, 40, 160 }, { 4, 0, HL, 30, 170, 40, 160 } },
      VRX_CAR_LAYOUT_BUGGY, 55, 177, 10, 50 }
};

/* Wheels and suspension of the buggy (D-BUG-20), cm: front, rear. The
 * drawing takes mounts and travel from the physics table (D-BUG-3,
 * engine/physics/vrx_car_params.c); x, mount_y, z and travel here are
 * the same numbers, kept for the car viewer's copy-back format. */
static const struct {
    int16_t x, mount_y, z[2], radius[2], half_width[2], sus_static[2];
    int16_t sus_min, sus_max;
} g_buggy_wheels = { 72, 0, { 110, -90 }, { 30, 36 }, { 12, 15 },
                     { 51, 49 }, 24, 78 };

/* ---- Building -------------------------------------------------------- */

static vrx_car_model g_models[VRX_CAR_MODEL_COUNT];
static int g_built;

static fx32 half_width(const part_def *d, int y_lo, int y_hi, int y)
{
    if (y_hi == y_lo) {
        return CM(d->hw_low);
    }
    return CM(d->hw_low) +
           (fx32)((int64_t)CM(d->hw_high - d->hw_low) * (y - y_lo) /
                  (y_hi - y_lo));
}

static void add_face(vrx_car_part *p, int a, int b, int c, int d, int role)
{
    vrx_car_face *f = &p->face[p->face_count++];

    f->v[0] = (uint8_t)a;
    f->v[1] = (uint8_t)b;
    f->v[2] = (uint8_t)c;
    f->v[3] = (uint8_t)d;
    f->role = (uint8_t)role;
    f->decal_first = 0;
    f->decal_count = 0;
}

static uint32_t isqrt64(uint64_t v)
{
    uint64_t r = 0, bit = (uint64_t)1 << 62;

    while (bit > v) {
        bit >>= 2;
    }
    while (bit != 0) {
        if (v >= r + bit) {
            v -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
        bit >>= 2;
    }
    return (uint32_t)r;
}

/* Outward unit normal from the diagonals, pointing away from the part's
 * centre. Integer only, exact to about 1e-4 for faces of a few cm. */
static void face_normal(vrx_car_part *p, vrx_car_face *f,
                        const fx_vec3 *centre)
{
    fx_vec3 d1 = fx_vec3_sub(p->vert[f->v[2]], p->vert[f->v[0]]);
    fx_vec3 d2 = fx_vec3_sub(p->vert[f->v[3]], p->vert[f->v[1]]);
    int64_t c[3];
    uint64_t len;
    fx_vec3 n;
    int k;

    if (f->v[3] == f->v[2]) { /* triangle: d2 would run along an edge */
        d2 = fx_vec3_sub(p->vert[f->v[1]], p->vert[f->v[0]]);
    }
    /* Q32 products brought back to Q16 (square metres). */
    c[0] = ((int64_t)d1.y * d2.z - (int64_t)d1.z * d2.y) >> 16;
    c[1] = ((int64_t)d1.z * d2.x - (int64_t)d1.x * d2.z) >> 16;
    c[2] = ((int64_t)d1.x * d2.y - (int64_t)d1.y * d2.x) >> 16;
    len = isqrt64((uint64_t)(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]));
    if (len == 0) {
        len = 1;
    }
    for (k = 0; k < 3; k++) {
        c[k] = c[k] * VRX_ONE / (int64_t)len;
    }
    n.x = (fx32)c[0];
    n.y = (fx32)c[1];
    n.z = (fx32)c[2];
    if (fx_vec3_dot(n, fx_vec3_sub(p->vert[f->v[0]], *centre)) < 0) {
        n.x = -n.x;
        n.y = -n.y;
        n.z = -n.z;
    }
    f->n = n;
    f->d = fx_vec3_dot(n, p->vert[f->v[0]]);
}

static void build_part(const part_def *d, vrx_car_part *p)
{
    int n = d->count, i, y_lo = d->y[0], y_hi = d->y[0];
    fx_vec3 centre = { 0, 0, 0 };
    fx32 cx = CM(d->x);
    /* Roles of the left and the right side: the inner one differs on a
     * part off the centre line (a buggy's fender). */
    int left_role = d->x > 0 ? d->inner_role : d->side_role;
    int right_role = d->x < 0 ? d->inner_role : d->side_role;

    centre.x = cx;

    for (i = 1; i < n; i++) {
        y_lo = d->y[i] < y_lo ? d->y[i] : y_lo;
        y_hi = d->y[i] > y_hi ? d->y[i] : y_hi;
    }
    /* Vertex 2i on the left (-x), 2i + 1 on the right. */
    p->vert_count = (uint8_t)(2 * n);
    p->face_count = 0;
    for (i = 0; i < n; i++) {
        fx32 hw = half_width(d, y_lo, y_hi, d->y[i]);
        fx_vec3 *l = &p->vert[2 * i], *r = &p->vert[2 * i + 1];

        l->x = cx - hw;
        r->x = cx + hw;
        l->y = r->y = CM(d->y[i]);
        l->z = r->z = CM(d->z[i]);
        centre.y += l->y / n;
        centre.z += l->z / n;
    }
    for (i = 0; i < n; i++) {
        int j = i + 1 < n ? i + 1 : 0;

        add_face(p, 2 * i, 2 * j, 2 * j + 1, 2 * i + 1, d->edge_role[i]);
    }
    /* Each side as a fan of quads from point 0. */
    for (i = 1; i + 1 < n; i += 2) {
        int c = i + 2 < n ? i + 2 : i + 1;

        add_face(p, 0, 2 * i, 2 * (i + 1), 2 * c, left_role);
        add_face(p, 1, 2 * i + 1, 2 * (i + 1) + 1, 2 * c + 1, right_role);
    }
    for (i = 0; i < p->face_count; i++) {
        face_normal(p, &p->face[i], &centre);
    }
}

static fx_vec3 lerp3(fx_vec3 a, fx_vec3 b, int t) /* t / 200 */
{
    fx_vec3 r;

    r.x = a.x + (fx32)((int64_t)(b.x - a.x) * t / 200);
    r.y = a.y + (fx32)((int64_t)(b.y - a.y) * t / 200);
    r.z = a.z + (fx32)((int64_t)(b.z - a.z) * t / 200);
    return r;
}

static void build_decal(const decal_def *d, vrx_car_model *m,
                        vrx_car_decal *out)
{
    const vrx_car_part *p = &m->part[d->part];
    const vrx_car_face *f = &p->face[d->face];
    /* Edge face corners: left i, left i+1, right i+1, right i. */
    fx_vec3 a = p->vert[f->v[0]], b = p->vert[f->v[1]];
    fx_vec3 c = p->vert[f->v[2]], e = p->vert[f->v[3]];
    int uu[4] = { d->u0, d->u1, d->u1, d->u0 };
    int vv[4] = { d->v0, d->v0, d->v1, d->v1 };
    fx_vec3 out1 = fx_vec3_scale(f->n, CM(2));
    int k;

    out->part = d->part;
    out->face = d->face;
    out->role = d->role;
    for (k = 0; k < 4; k++) {
        fx_vec3 left = lerp3(a, b, uu[k]), right = lerp3(e, c, uu[k]);

        out->p[k] = fx_vec3_add(lerp3(left, right, vv[k]), out1);
    }
}

VRX_SLOW_CODE static void build_all(void)
{
    int id, i;

    for (id = 0; id < VRX_CAR_MODEL_COUNT; id++) {
        const model_def *d = &g_defs[id];
        vrx_car_model *m = &g_models[id];
        int count = 0;

        m->name = d->name;
        m->part_count = d->part_count;
        m->fender_y = CM(d->fender_y);
        m->belt_y = CM(d->belt_y);
        m->top_split_z = CM(d->top_split_z);
        m->layout = d->layout;
        m->side_x = CM(d->side_x);
        m->bumper_z = CM(d->bumper_z);
        m->axle_z = CM(d->axle_z);
        m->cg_height = d->cg_height != 0 ? CM(d->cg_height)
                                         : VRX_PHYS_CG_HEIGHT;
        for (i = 0; i < d->part_count; i++) {
            build_part(&d->part[i], &m->part[i]);
        }
        /* Decals sorted by part and face, so each face points at a run. */
        for (i = 0; i < d->part_count * VRX_CAR_MAX_PART_FACES; i++) {
            int part = i / VRX_CAR_MAX_PART_FACES;
            int face = i % VRX_CAR_MAX_PART_FACES;
            vrx_car_face *f = &m->part[part].face[face];
            int k;

            f->decal_first = (uint8_t)count;
            for (k = 0; k < d->decal_count; k++) {
                const decal_def *dd = &d->decal[k];

                if (dd->part == part && dd->face == face) {
                    build_decal(dd, m, &m->decal[count++]);
                }
            }
            if (face < m->part[part].face_count) {
                f->decal_count = (uint8_t)(count - f->decal_first);
            }
        }
        m->decal_count = (uint8_t)count;
    }
    g_built = 1;
}

const vrx_car_model *vrx_car_model_get(int id)
{
    if (!g_built) {
        build_all();
    }
    if (id < 0 || id >= VRX_CAR_MODEL_COUNT) {
        id = VRX_CAR_BMW_323CI;
    }
    return &g_models[id];
}

const char *vrx_car_model_name(int id)
{
    return vrx_car_model_get(id)->name;
}

void vrx_car_model_wheel(int id, int wheel, vrx_car_wheel_geom *out)
{
    /* Mounts and travel from the car's physics numbers (vrx_car_params,
     * D-BUG-2/3: car number = model id), so the wheels follow the
     * suspension the physics solved; tyre sizes are the model's. */
    const vrx_car_params *p = vrx_car_params_get(id);

    vrx_phys_wheel_mount_car(p, wheel, &out->mount);
    out->sus_min = p->sus_min;
    out->sus_max = p->sus_max;
    if (id == VRX_CAR_BUGGY) {
        int rear = wheel >= 2;

        out->radius = CM(g_buggy_wheels.radius[rear]);
        out->half_width = CM(g_buggy_wheels.half_width[rear]);
        out->sus_static = CM(g_buggy_wheels.sus_static[rear]);
        return;
    }
    /* The saloons (any other id draws the default). */
    out->radius = CM(30);
    out->half_width = CM(10);
    out->sus_static = VRX_PHYS_CG_HEIGHT - VRX_PHYS_MOUNT_DROP;
}

/* ---- Light ----------------------------------------------------------- */

/* (-0.5, 0.75, -0.43), length 1 to 0.1 %. */
const fx_vec3 vrx_light_dir = { -32768, 49152, -28180 };

unsigned vrx_shade_level(fx32 n_dot_l)
{
    /* Levels 0..7 over the cosine 1..0; away from the light is the darkest
     * level, the ambient part. */
    int64_t lit = n_dot_l <= 0 ? 0 : n_dot_l;
    unsigned level = (unsigned)(((VRX_ONE - lit) * (VRX_SHADE_LEVELS - 1) +
                                 VRX_HALF) >> 16);

    return level < VRX_SHADE_LEVELS ? level : VRX_SHADE_LEVELS - 1;
}

vrx_color vrx_car_role_color(int role, vrx_color body_color)
{
    switch (role) {
    case VRX_CAR_ROLE_GLASS:
        return VRX_COLOR_GLASS;
    case VRX_CAR_ROLE_TRIM:
        return VRX_COLOR_TRIM;
    case VRX_CAR_ROLE_TAIL:
        return VRX_COLOR_TAIL_LIGHT;
    case VRX_CAR_ROLE_HEAD:
        return VRX_COLOR_HEAD_LIGHT;
    default:
        return body_color;
    }
}

int vrx_car_role_lit(int role, int braking)
{
    return braking && role == VRX_CAR_ROLE_TAIL;
}
