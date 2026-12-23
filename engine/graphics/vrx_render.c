/* Portable render core (S3a, D-S3-1..3, D-S3-6): small3dlib framebuffer
 * path. No SDL, no heap, no I/O - headless-testable (suite 10) and the
 * reuse base for the Saturn backend (spec principle 2).
 *
 * small3dlib is a single-TU library: this file is the ONLY place that
 * includes small3dlib.h. Config macros and the pixel function must be
 * defined BEFORE the include (see the library header docs).
 *
 * Cameras and model rotations are applied HERE, in float, not by the library
 * (D-S3-49): its angles have 512 steps per turn (0.70 degrees, about 4 px),
 * which made a slowly turning camera jerk. Every mesh reaches small3dlib
 * already in view space (+X right, +Y up, +Z into the screen) and is drawn
 * with the library's identity camera. Angle signs are the engine's: +yaw
 * turns toward +X, +pitch is nose up, +roll is right side down.
 */

#include "graphics/vrx_render.h"

#include "graphics/vrx_car_models.h"
#include "graphics/vrx_night.h"
#include "graphics/vrx_night_pixels.h"
#include "graphics/vrx_palette.h"
#include "graphics/vrx_road_marks.h"

#include "physics/vrx_physics.h" /* geometry constants + mount offsets
                                  * (read-only; D-S3-26/27) */
#include "world/vrx_scenery.h"
#include "world/vrx_track.h"
#include "world/vrx_track_mesh.h"

/* --- small3dlib configuration (must precede the include) --- */
#define S3L_RESOLUTION_X VRX_RENDER_WIDTH
#define S3L_RESOLUTION_Y VRX_RENDER_HEIGHT
#define S3L_Z_BUFFER 1
/* Exact depth per pixel (D-CAM-2). With S3L_FLAT 1 a whole triangle had
 * one depth, the mean of its corners: from the close chase camera a big
 * road triangle under the car then won over the car's lower body, which
 * looked sunk into the road. Mode 1 overflowed S3L_Unit in
 * S3L_interpolateFrom0 on large triangles near the camera (caught by the
 * zig debug build); that product is now 64-bit in small3dlib.h. Mode 2
 * overflows elsewhere (S3L_drawTriangle, b1PC) and is not used. Colours
 * stay one per triangle (vrx_render_pixel). */
#define S3L_FLAT 0
#define S3L_PERSPECTIVE_CORRECTION 1
/* Geometric near-plane clipping: required so the large ground quad does
 * not vanish when the camera sits inside its footprint (default strategy
 * 0 strictly discards near-plane-crossing triangles - probe finding). */
#define S3L_NEAR_CROSS_STRATEGY 2
#define S3L_PIXEL_FUNCTION vrx_render_pixel

#include "small3dlib.h"

#include <math.h>   /* sinf/cosf for the camera forward vector */
#include <string.h> /* memset (framebuffer clear) - libc, not a platform dep */

#define VRX_MODEL_CAR 0
#define VRX_MODEL_GROUND 1
#define VRX_MODEL_TRACK 2 /* S3b-3 road mesh (D-S3-18) */
#define VRX_MODEL_SCENERY 3 /* S3d scenery (D-S3-47) */
#define VRX_MODEL_OPPONENT 4 /* S5-1: + 0..VRX_RENDER_MAX_OPPONENTS-1 */
/* Road marks (D-MARK-1): one model of every mark, lifted by layer. */
#define VRX_MODEL_MARKS (VRX_MODEL_OPPONENT + VRX_RENDER_MAX_OPPONENTS)
#define VRX_MODEL_COUNT (VRX_MODEL_MARKS + 1)

/* Anti-z-fight constants (D-S3-18): the ground quad sits at y = 0 and
 * the road surface is at y ~= 0. The road renders this far ABOVE its
 * true geometry and the ground renders this far BELOW y = 0 whenever
 * the track is visible - 0.25 m relative separation keeps the integer
 * z-buffer resolvable at gameplay distances. Render-core-only: the mesh
 * builder (D-S3-17) emits true geometry. */
#define VRX_TRACK_LIFT_UNITS 64   /* +0.125 m road lift */
#define VRX_GROUND_DROP_UNITS 64  /* -0.125 m ground drop when track on */
/* Road marks over the lifted road (D-MARK-1): patches 2 cm, lines 4 cm,
 * skid marks 6 cm above it, so each layer wins over the one below. */
#define VRX_MARK_LIFT_UNITS 10

/* Follow camera constants (meters). S3a tuning only. */
#define VRX_CAM_FOLLOW_DIST 8.0f
#define VRX_CAM_FOLLOW_HEIGHT 3.0f

/* Car meshes (owner task 2026-12-20): the three models of
 * vrx_car_models.h (the Saturn's shapes, built once in init) + 4
 * hexagonal-prism wheels (rebuilt every frame from the scene's sim
 * snapshot, D-S3-27/28).
 *
 * Mesh origin = CoM (the sim's car_position). Body-space geometry of the
 * wheels comes from the VRX_PHYS_* constants and
 * vrx_phys_wheel_mount_body() (single source of truth). Vertex layout of a
 * model: its body (parts, then decals 1 cm out of their face), then wheel w
 * at body_verts + w*12 .. +11 (ring A 6 + ring B 6). Triangle layout: body
 * first (one colour role and one normal each), then wheel w at body_tris +
 * w*20 .. +19 (12 side tris + 8 cap tris). The pixel function takes each
 * triangle's colour from a per-car table filled every frame (flat shading,
 * vrx_render_scene.flat_shading). No strut mesh: a mount->contact strut is
 * fully enclosed by the wheel prism (D-S3-28). Dimensions in metres
 * (float) -> library units (1 m = S3L_F = 512). */
#define VRX_CAR_BODY_VERTS (VRX_CAR_MAX_PARTS * VRX_CAR_MAX_PART_VERTS + \
                            VRX_CAR_MAX_DECALS * 4)
#define VRX_CAR_BODY_TRIS  (VRX_CAR_MAX_PARTS * VRX_CAR_MAX_PART_FACES * 2 + \
                            VRX_CAR_MAX_DECALS * 2)
#define VRX_CAR_VERT_COUNT (VRX_CAR_BODY_VERTS + 4 * 12)
#define VRX_CAR_TRI_COUNT  (VRX_CAR_BODY_TRIS + 4 * 20)
#define VRX_CAR_TRI_WHEEL    20 /* triangles per wheel (hex prism) */
/* Tyre radius and half width: vrx_car_model_wheel (whole cm, so a saloon's
 * are exactly 0.30f and 0.10f as before). */
#define VRX_CAR_DRAWN (1 + VRX_RENDER_MAX_OPPONENTS) /* player + opponents */

typedef struct car_mesh {
    S3L_Unit verts[VRX_CAR_BODY_VERTS * 3]; /* body only */
    S3L_Index tris[VRX_CAR_TRI_COUNT * 3];  /* body and wheels */
    uint8_t role[VRX_CAR_BODY_TRIS];        /* vrx_car_role */
    float normal[VRX_CAR_BODY_TRIS][3];     /* body space, unit */
    S3L_Index body_verts, body_tris;
} car_mesh;

static car_mesh g_mesh[VRX_CAR_MODEL_COUNT];
/* Colour of every triangle of each drawn car this frame: [0] the player,
 * [1 + i] opponent i. */
static uint8_t g_car_rgb[VRX_CAR_DRAWN][VRX_CAR_TRI_COUNT][3];
static S3L_Index g_wheel_base; /* first wheel vertex in g_car_verts */

static S3L_Unit g_car_verts[VRX_CAR_VERT_COUNT * 3]; /* body space */
static S3L_Unit g_car_view[VRX_CAR_VERT_COUNT * 3];  /* view space (D-S3-49) */
static S3L_Model3D g_models[VRX_MODEL_COUNT];

/* Opponent cars (S5-1): the same mesh, one view-space copy and one set of
 * wheel phases each. The scenes belong to the caller
 * (vrx_render_set_opponents). */
static S3L_Unit g_opp_view[VRX_RENDER_MAX_OPPONENTS][VRX_CAR_VERT_COUNT * 3];
static float g_opp_spin[VRX_RENDER_MAX_OPPONENTS][4];
static uint32_t g_opp_tick[VRX_RENDER_MAX_OPPONENTS];
static const vrx_render_scene *g_opp_scene;
static int g_opp_count;

/* The ghost (D-GHO-3): drawn last, with the depth of the finished picture,
 * mixed with what was there before it (so its own faces do not add up). */
#define GHOST_SLOT (VRX_RENDER_MAX_OPPONENTS - 1)
static const vrx_render_scene *g_ghost;
static int g_ghost_part; /* of 256 */
static int g_ghost_pass; /* drawing it now */
static uint8_t g_ghost_behind[VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT *
                              VRX_RENDER_BYTES_PER_PIXEL];

/* Visual wheel-spin phase (radians) + the sim tick it was last integrated
 * to (D-S3-28). Float-only, render-core-local: touches no fx32 sim state,
 * so vrx_sim_step determinism is untouched. Reset in vrx_render_init and
 * on sim-tick regression (sim reset). Equal ticks -> dt = 0 -> the frame
 * is bit-identical (test determinism). */
static float g_wheel_spin[4];
static uint32_t g_last_tick;

/* Ground: one large quad at y=0 (S3a), culling disabled (probe finding:
 * the winding is not guaranteed CCW under the follow camera). */
static S3L_Unit g_ground_verts[4 * 3];
static S3L_Unit g_ground_view[4 * 3];
static const S3L_Index g_ground_tris[6] = {0, 1, 2, 0, 2, 3};

/* Track road mesh scratch (S3b-3, D-S3-18): max-sized for the 4096
 * segment cap - 8192 vertices (left/right edges, fx32 -> S3L units) +
 * 8192 triangle indices. Static, no heap; rebuilt in the collect stage
 * while the track is visible (the track is immutable after init; the
 * rebuild avoids stale caches across test re-inits at negligible cost). */
static fx32 g_track_mesh_fx[VRX_TRACK_MAX_SEGMENTS * 2 * 3];
static S3L_Unit g_track_verts[VRX_TRACK_MAX_SEGMENTS * 2 * 3];
static uint16_t g_track_tris[VRX_TRACK_MAX_SEGMENTS * 2 * 3];
/* Segment of each road triangle (S5-8): the triangle list is compacted
 * by vrx_render_track_cull on circuits with relief. */
static uint16_t g_track_tri_seg[VRX_TRACK_MAX_SEGMENTS * 2];

/* Scenery mesh scratch (S3d, D-S3-47), sized for the placement caps.
 * Barrier: 2 vertices per post, 2 triangles per panel. Tree: 3-sided
 * trunk (6 vertices, 6 triangles) + 4-sided crown (5, 4). Gantry: two
 * legs + a beam in six pieces (short pieces cull cleanly, D-S3-48), all
 * boxes. The start line is painted on the road mesh, not modelled. */
/* S5-8: raised road sides (verge + embankment, 2 quads per side) on up to
 * VRX_SCN_MAX_BANK_SEGS segments of a circuit with relief. */
#define VRX_SCN_MAX_BANK_SEGS 1024
/* Large scenery (D-SCN-1): faces of a picture, each clipped to at most 9
 * corners. */
#define VRX_SCN_PROP_FACES 640
#define VRX_SCN_PROP_VERTS (VRX_SCN_PROP_FACES * 9)
#define VRX_SCN_PROP_TRIS  (VRX_SCN_PROP_FACES * 7)
#define VRX_SCN_MAX_VERTS (2 * VRX_SCENERY_MAX_POSTS * 2 + \
                           VRX_SCENERY_MAX_TREES * 19 + 8 * 8 + \
                           VRX_SCN_MAX_BANK_SEGS * 2 * 8 + \
                           VRX_NIGHT_MAX_LAMPS * 2 * 8 + VRX_SCN_PROP_VERTS)
#define VRX_SCN_MAX_TRIS  (2 * VRX_SCENERY_MAX_POSTS * 2 + \
                           VRX_SCENERY_MAX_TREES * 16 + 8 * 12 + \
                           VRX_SCN_MAX_BANK_SEGS * 2 * 4 + \
                           VRX_NIGHT_MAX_LAMPS * 2 * 12 + VRX_SCN_PROP_TRIS)
#define VRX_SCN_BASE_M (-0.25f) /* below the dropped ground: no gap */

static S3L_Unit g_scn_verts[VRX_SCN_MAX_VERTS * 3];
static S3L_Index g_scn_tris[VRX_SCN_MAX_TRIS * 3];
static uint16_t g_scn_color[VRX_SCN_MAX_TRIS]; /* colour word per triangle */
static int g_start_line; /* paint the finish segment white this frame */

/* Road marks (D-MARK-1): each mark cut into up to 8 pieces, rebuilt per
 * frame like the road. */
#define VRX_MARK_MAX_PIECES 8
static S3L_Unit g_mark_verts[VRX_ROAD_MARKS_MAX * (VRX_MARK_MAX_PIECES + 1) * 2 * 3];
static S3L_Index g_mark_tris[VRX_ROAD_MARKS_MAX * VRX_MARK_MAX_PIECES * 2 * 3];
static uint8_t g_mark_color[VRX_ROAD_MARKS_MAX * VRX_MARK_MAX_PIECES * 2];

/* Framebuffer target for the current frame (set in vrx_render_frame). */
static uint8_t *g_fb;

/* Night races (D-NGT-2): the distance of every pixel, for the light. Not
 * from the depth buffer, which is not perspective correct: from the plane of
 * the triangle, n . p = d in view space (metres). */
static uint16_t g_night_depth[VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT];
static uint8_t g_car_glow[VRX_CAR_DRAWN][VRX_CAR_TRI_COUNT];
static struct {
    int model, triangle;
    float n[3], d;
} g_plane;

/* Blob shadows (D-SHD-1). Bit k of a pixel's mask: it may be inside shadow k
 * of g_shadow. The ground there is darkened by where it is in the world, so
 * nothing lies on anything and no depth can fight. */
#define VRX_SHADOW_REACH_M 0.6f /* of the ground from the shadow's plane */
typedef struct render_shadow {
    float center[3], slope[2];
    float sin_yaw, cos_yaw, half_width, half_length, strength;
} render_shadow;
static const vrx_shadow *g_shadow_in;
static int g_shadow_count;
static render_shadow g_shadow[VRX_RENDER_MAX_SHADOWS];
static uint8_t g_shadow_mask[VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT];
static int g_shadow_seen; /* some mask bit is set */

static vrx_render_clock_fn g_clock;

/* meters (fx32 Q16.16) -> library units (1 m = S3L_F = 512 units) */
static S3L_Unit m_to_u(fx32 meters)
{
    return (S3L_Unit)(meters >> 7);
}

/* View transform (D-S3-49), positions in library units. */
typedef struct render_view {
    float pos[3];
    float sin_yaw, cos_yaw;
    float sin_pitch, cos_pitch;
    float zoom;
} render_view;

static render_view g_view; /* of this frame, for the shadows */

static float turn_to_rad(fx_turn t)
{
    return (float)t * (6.2831853f / 65536.0f);
}

/* One world-space point (library units) -> view space. */
static void view_point(const render_view *v, float x, float y, float z,
                       S3L_Unit *out)
{
    float ahead;
    x -= v->pos[0];
    y -= v->pos[1];
    z -= v->pos[2];
    ahead = x * v->sin_yaw + z * v->cos_yaw;
    out[0] = (S3L_Unit)floorf((x * v->cos_yaw - z * v->sin_yaw) * v->zoom + 0.5f);
    out[1] = (S3L_Unit)floorf((y * v->cos_pitch - ahead * v->sin_pitch) *
                                    v->zoom + 0.5f);
    out[2] = (S3L_Unit)floorf(y * v->sin_pitch + ahead * v->cos_pitch + 0.5f);
}

/* World-space mesh -> view space, raised by lift. in == out is allowed. */
static void view_mesh(const render_view *v, const S3L_Unit *in, S3L_Unit *out,
                      int count, int lift)
{
    int i;
    for (i = 0; i < count; i++, in += 3, out += 3) {
        view_point(v, (float)in[0], (float)(in[1] + lift), (float)in[2], out);
    }
}

/* Car body space -> world directions: roll, pitch, yaw. */
typedef struct car_rot {
    float sy, cy, sp, cp, sr, cr;
} car_rot;

static void car_rot_set(car_rot *r, const vrx_render_scene *scene)
{
    float yaw = turn_to_rad(scene->car_yaw);
    float pitch = turn_to_rad(scene->car_pitch);
    float roll = turn_to_rad(scene->car_roll);

    r->sy = sinf(yaw);
    r->cy = cosf(yaw);
    r->sp = sinf(pitch);
    r->cp = cosf(pitch);
    r->sr = sinf(roll);
    r->cr = cosf(roll);
}

static void car_rotate(const car_rot *r, float bx, float by, float bz,
                       float out[3])
{
    float x = bx * r->cr + by * r->sr;
    float y0 = by * r->cr - bx * r->sr;
    float y = y0 * r->cp + bz * r->sp;
    float z = bz * r->cp - y0 * r->sp;

    out[0] = x * r->cy + z * r->sy;
    out[1] = y;
    out[2] = z * r->cy - x * r->sy;
}

/* Car body space -> view space: roll, pitch, yaw, then the car position.
 * count: vertices of the car's model (vrx_car_load). */
static void view_car(const render_view *v, const vrx_render_scene *scene,
                     S3L_Unit *out, int count)
{
    float px = (float)scene->car_position[0] / 128.0f;
    float py = (float)scene->car_position[1] / 128.0f;
    float pz = (float)scene->car_position[2] / 128.0f;
    car_rot r;
    int i;

    car_rot_set(&r, scene);
    for (i = 0; i < count; i++) {
        const S3L_Unit *b = &g_car_verts[i * 3];
        float x = (float)b[0] * r.cr + (float)b[1] * r.sr;
        float y0 = (float)b[1] * r.cr - (float)b[0] * r.sr;
        float y = y0 * r.cp + (float)b[2] * r.sp;
        float z = (float)b[2] * r.cp - y0 * r.sp;
        view_point(v, px + x * r.cy + z * r.sy, py + y,
                   pz + z * r.cy - x * r.sy, &out[i * 3]);
    }
}

/* float metres -> library units, rounded (mesh-build precision only;
 * sim-side fx32 metres keep going through m_to_u). */
static S3L_Unit car_u(float meters)
{
    return (S3L_Unit)roundf(meters * 512.0f);
}

/* Axis-aligned box winding (proven probe cube order): 36 components =
 * 12 triangles. Corner i: x high if i is 1, 2, 5, 6; y high if 2, 3, 6,
 * 7; z high from 4 on. */
static const S3L_Index box_tris[36] = {
    0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 4, 7, 0, 7, 3,
    1, 2, 6, 1, 6, 5, 3, 7, 6, 3, 6, 2, 0, 1, 5, 0, 5, 4
};

static void mesh_vertex(car_mesh *m, const fx_vec3 *p)
{
    S3L_Unit *out = &m->verts[m->body_verts * 3];

    out[0] = m_to_u(p->x);
    out[1] = m_to_u(p->y);
    out[2] = m_to_u(p->z);
    m->body_verts++;
}

static void mesh_tri(car_mesh *m, int a, int b, int c, int role,
                     const fx_vec3 *n)
{
    S3L_Index *t = &m->tris[m->body_tris * 3];

    t[0] = (S3L_Index)a;
    t[1] = (S3L_Index)b;
    t[2] = (S3L_Index)c;
    m->role[m->body_tris] = (uint8_t)role;
    m->normal[m->body_tris][0] = fx32_to_float(n->x);
    m->normal[m->body_tris][1] = fx32_to_float(n->y);
    m->normal[m->body_tris][2] = fx32_to_float(n->z);
    m->body_tris++;
}

/* A quad (or a triangle that repeats its last corner) as triangles. */
static void mesh_quad(car_mesh *m, int a, int b, int c, int d, int role,
                      const fx_vec3 *n)
{
    mesh_tri(m, a, b, c, role, n);
    if (d != c) {
        mesh_tri(m, a, c, d, role, n);
    }
}

/* One model's body and the triangle table of its wheels (built once in
 * init; only the wheel vertex positions move per frame). */
static void vrx_car_mesh_build(int id)
{
    const vrx_car_model *mdl = vrx_car_model_get(id);
    car_mesh *m = &g_mesh[id];
    int i, k, w;

    m->body_verts = 0;
    m->body_tris = 0;
    for (i = 0; i < mdl->part_count; i++) {
        const vrx_car_part *p = &mdl->part[i];
        int base = m->body_verts;

        for (k = 0; k < p->vert_count; k++) {
            fx_vec3 v = p->vert[k];

            /* The finer car's sides are cut into pieces below the fender
             * line but not above it, which leaves single pixels open along
             * it: the upper body reaches 1 cm over the lower (D-CAR-9). */
            if (mdl->mirror_part != 0 && i == VRX_CAR_PART_UPPER &&
                v.y == mdl->fender_y) {
                v.y -= VRX_ONE / 100;
            }
            mesh_vertex(m, &v);
        }
        for (k = 0; k < p->face_count; k++) {
            const vrx_car_face *f = &p->face[k];

            /* Faces looking down are seen only from under the car. The
             * library's depth is not perspective correct, so they would
             * show through the large faces above them. */
            if (f->role != VRX_CAR_ROLE_HIDDEN && f->n.y > -VRX_ONE * 9 / 10) {
                mesh_quad(m, base + f->v[0], base + f->v[1], base + f->v[2],
                          base + f->v[3], f->role, &f->n);
            }
        }
    }
    for (i = 0; i < mdl->decal_count; i++) {
        const vrx_car_decal *d = &mdl->decal[i];
        int base = m->body_verts;

        for (k = 0; k < 4; k++) {
            mesh_vertex(m, &d->p[k]);
        }
        mesh_quad(m, base, base + 1, base + 2, base + 3, d->role,
                  &mdl->part[d->part].face[d->face].n);
    }

    /* Per-wheel triangle blocks: the hex prism (12 side tris + 2 cap
     * fans of 4 tris). */
    for (w = 0; w < 4; w++) {
        S3L_Index wv = (S3L_Index)(m->body_verts + w * 12);
        S3L_Index *tr = &m->tris[(m->body_tris + w * 20) * 3];
        for (k = 0; k < 6; k++) {
            S3L_Index k1 = (S3L_Index)((k + 1) % 6);
            tr[0] = wv + k;      tr[1] = wv + k1;     tr[2] = wv + 6 + k1;
            tr[3] = wv + k;      tr[4] = wv + 6 + k1; tr[5] = wv + 6 + k;
            tr += 6;
        }
        /* Cap A (ring 0, k = 0..5): fan; cap B (ring 1): reversed fan.
         * Culling is off for the car model (D-S3-27), so the winding is
         * not load-bearing - it just stays consistent. */
        tr[0] = wv;      tr[1] = wv + 1;  tr[2] = wv + 2;
        tr[3] = wv;      tr[4] = wv + 2;  tr[5] = wv + 3;
        tr[6] = wv;      tr[7] = wv + 3;  tr[8] = wv + 4;
        tr[9] = wv;      tr[10] = wv + 4; tr[11] = wv + 5;
        tr[12] = wv + 6; tr[13] = wv + 8; tr[14] = wv + 7;
        tr[15] = wv + 6; tr[16] = wv + 9; tr[17] = wv + 8;
        tr[18] = wv + 6; tr[19] = wv + 10; tr[20] = wv + 9;
        tr[21] = wv + 6; tr[22] = wv + 11; tr[23] = wv + 10;
    }
}

/* Put a model's body into the shared body-space array and point the
 * wheel builder after it; the model's triangles go to `model`. */
static void vrx_car_load(int id, S3L_Model3D *model, S3L_Unit *view)
{
    const car_mesh *m;

    id = id >= 0 && id < VRX_CAR_MODEL_COUNT ? id : VRX_CAR_BMW_323CI;
    m = &g_mesh[id];
    memcpy(g_car_verts, m->verts, sizeof(S3L_Unit) * 3 * m->body_verts);
    g_wheel_base = m->body_verts;
    model->vertices = view;
    model->vertexCount = (S3L_Index)(m->body_verts + 48);
    model->triangles = m->tris;
    model->triangleCount = (S3L_Index)(m->body_tris + 4 * VRX_CAR_TRI_WHEEL);
}

/* Metres of a wheel size from vrx_car_model_wheel, rounded to whole cm so
 * a saloon's tyre stays exactly 0.30f by 0.10f (D-BUG-20). */
static float wheel_size_m(fx32 v)
{
    return (float)(int)(((int64_t)v * 100 + 32768) >> 16) / 100.0f;
}

/* One wheel, in body space (D-S3-27/28). The wheel centre sits at
 * mount + (L - R)*down so the tyre bottom lands on the contact point
 * (at the static L the tyre bottom is on the ground plane); the centre
 * height tracking L is how the suspension travel reads visually (no
 * strut mesh - it would be hidden inside the wheel, D-S3-28). Mount,
 * size and travel per model: vrx_car_model_wheel. Front wheels (0,1)
 * steer about the body up axis through the
 * mount: +steer (right) sends the wheel nose toward +X - the same
 * mapping as fx_mat3_rot_y(+a), which the tyre solve uses (verified
 * analytically 2026-12-19, D-S3-28). Phase is the spin angle about the
 * axle: +phase rolls the tyre top toward +Z (forward roll). */
static void vrx_car_wheel_build(const vrx_render_scene *scene, int w,
                                float phase)
{
    const float two_pi = 6.2831853f;
    vrx_car_wheel_geom g;
    float mx, my, mz, L, cy, steer_rad, cs, sn, R, hw;
    int k, s;

    vrx_car_model_wheel(scene->car_model, w, &g);
    mx = fx32_to_float(g.mount.x);
    my = fx32_to_float(g.mount.y);
    mz = fx32_to_float(g.mount.z);
    R = wheel_size_m(g.radius);
    hw = wheel_size_m(g.half_width);

    /* Suspension length, defensively clamped to the model's travel
     * (zero-filled scenes -> full bump; never a crash). */
    L = fx32_to_float(scene->wheel_suspension[w]);
    if (L < fx32_to_float(g.sus_min)) {
        L = fx32_to_float(g.sus_min);
    }
    if (L > fx32_to_float(g.sus_max)) {
        L = fx32_to_float(g.sus_max);
    }

    /* Steering: front wheels only. */
    if (w < 2) {
        steer_rad = fx32_to_float(scene->car_steer) * two_pi;
        cs = cosf(steer_rad);
        sn = sinf(steer_rad);
    } else {
        cs = 1.0f;
        sn = 0.0f;
    }

    /* Wheel: hexagonal prism (12 verts / 20 tris), axle along the
     * steered body X axis, ring A at -half width, ring B at +half. */
    cy = my - (L - R);
    for (k = 0; k < 6; k++) {
        float a = phase + (float)k * (two_pi / 6.0f);
        float wy = R * cosf(a);
        float wz = R * sinf(a);
        for (s = 0; s < 2; s++) {
            float lx = s ? hw : -hw;
            S3L_Unit *p =
                &g_car_verts[(g_wheel_base + w * 12 + s * 6 + k) * 3];
            p[0] = car_u(mx + lx * cs + wz * sn);
            p[1] = car_u(cy + wy);
            p[2] = car_u(mz + (wz * cs - lx * sn));
        }
    }
}

/* Rebuild the dynamic car parts (wheels + struts) from the scene's sim
 * snapshot and integrate the visual spin phases (D-S3-28). Called from
 * the collect stage. */
static void vrx_car_spin_build(const vrx_render_scene *scene, float spin[4],
                               uint32_t *last_tick)
{
    const float two_pi = 6.2831853f;
    float dt = 0.0f;
    int w;

    if (scene->sim_tick < *last_tick) {
        /* Sim reset (tick regressed): restart the phases. */
        for (w = 0; w < 4; w++) {
            spin[w] = 0.0f;
        }
        *last_tick = scene->sim_tick;
    } else {
        dt = (float)(scene->sim_tick - *last_tick) / 60.0f;
        *last_tick = scene->sim_tick;
    }

    for (w = 0; w < 4; w++) {
        vrx_car_wheel_geom g;
        float ph;

        vrx_car_model_wheel(scene->car_model, w, &g);
        ph = spin[w] + (fx32_to_float(scene->wheel_speed[w]) /
                        wheel_size_m(g.radius)) * dt;
        ph = fmodf(ph, two_pi);
        if (ph < 0.0f) {
            ph += two_pi;
        }
        spin[w] = ph;
        vrx_car_wheel_build(scene, w, ph);
    }
}

static void vrx_car_dynamic_build(const vrx_render_scene *scene)
{
    vrx_car_spin_build(scene, g_wheel_spin, &g_last_tick);
}

/* Colour of each of a car's triangles this frame, with its wheels built in
 * g_car_verts: palette colours, or one shade per triangle from the light
 * when the scene asks for flat shading. */
static void vrx_car_colors(const vrx_render_scene *scene, vrx_color body,
                           uint8_t (*rgb)[3], uint8_t *glow)
{
    int id = scene->car_model >= 0 && scene->car_model < VRX_CAR_MODEL_COUNT
                 ? scene->car_model
                 : VRX_CAR_BMW_323CI;
    const car_mesh *m = &g_mesh[id];
    const float lx = fx32_to_float(vrx_light_dir.x);
    const float ly = fx32_to_float(vrx_light_dir.y);
    const float lz = fx32_to_float(vrx_light_dir.z);
    car_rot r;
    int t, n = m->body_tris + 4 * VRX_CAR_TRI_WHEEL;

    car_rot_set(&r, scene);
    for (t = 0; t < n; t++) {
        vrx_color color = t < m->body_tris
                              ? vrx_car_role_color(m->role[t], body)
                              : VRX_COLOR_TYRE;
        unsigned level = 0;

        int lit = t < m->body_tris &&
                  vrx_car_role_lit(m->role[t], scene->car_braking);

        if (lit) {
            color = VRX_COLOR_BRAKE_LIGHT; /* glows: no shading */
        }
        glow[t] = vrx_night_on && vrx_night_glows(color);
        if (scene->flat_shading && !lit && !glow[t]) {
            float nb[3], nw[3];

            if (t < m->body_tris) {
                nb[0] = m->normal[t][0];
                nb[1] = m->normal[t][1];
                nb[2] = m->normal[t][2];
            } else {
                /* Wheel: the triangle's normal, away from the wheel's
                 * centre. */
                int w = (t - m->body_tris) / VRX_CAR_TRI_WHEEL, k;
                const S3L_Index *tri = &m->tris[t * 3];
                const S3L_Unit *a = &g_car_verts[tri[0] * 3];
                const S3L_Unit *b = &g_car_verts[tri[1] * 3];
                const S3L_Unit *c = &g_car_verts[tri[2] * 3];
                float e1[3], e2[3], centre[3] = { 0, 0, 0 }, len, out = 0;

                for (k = 0; k < 3; k++) {
                    e1[k] = (float)(b[k] - a[k]);
                    e2[k] = (float)(c[k] - a[k]);
                }
                for (k = 0; k < 12; k++) {
                    const S3L_Unit *q =
                        &g_car_verts[(g_wheel_base + w * 12 + k) * 3];
                    centre[0] += (float)q[0] / 12.0f;
                    centre[1] += (float)q[1] / 12.0f;
                    centre[2] += (float)q[2] / 12.0f;
                }
                nb[0] = e1[1] * e2[2] - e1[2] * e2[1];
                nb[1] = e1[2] * e2[0] - e1[0] * e2[2];
                nb[2] = e1[0] * e2[1] - e1[1] * e2[0];
                len = sqrtf(nb[0] * nb[0] + nb[1] * nb[1] + nb[2] * nb[2]);
                for (k = 0; k < 3; k++) {
                    nb[k] = len > 0.0f ? nb[k] / len : 0.0f;
                    out += nb[k] * ((float)a[k] - centre[k]);
                }
                if (out < 0.0f) {
                    nb[0] = -nb[0];
                    nb[1] = -nb[1];
                    nb[2] = -nb[2];
                }
            }
            car_rotate(&r, nb[0], nb[1], nb[2], nw);
            level = vrx_shade_level(
                (fx32)((nw[0] * lx + nw[1] * ly + nw[2] * lz) * 65536.0f));
        }
        vrx_color_word_rgb(VRX_COLOR_WORD(color, level), rgb[t]);
    }
}

void vrx_render_set_opponents(const vrx_render_scene *cars, int count)
{
    g_opp_scene = cars;
    g_opp_count = cars == NULL || count < 0 ? 0
                  : count > VRX_RENDER_MAX_OPPONENTS ? VRX_RENDER_MAX_OPPONENTS
                                                     : count;
}

void vrx_render_set_ghost(const vrx_render_scene *car, float strength)
{
    g_ghost = car;
    g_ghost_part = strength <= 0.0f ? 0
                   : strength >= 1.0f ? 256 : (int)(strength * 256.0f);
}

static void ghost_pixel(size_t off, uint32_t triangle)
{
    static const uint8_t tint[3] = { 70, 125, 160 };
    const uint8_t *own = g_car_rgb[1 + GHOST_SLOT][triangle];
    int light = (own[0] + own[1] + own[2]) / 6; /* 0..127 */
    int k;

    for (k = 0; k < 3; k++) {
        int c = tint[k] + light > 255 ? 255 : tint[k] + light;

        g_fb[off + k] = (uint8_t)((g_ghost_behind[off + k] *
                                       (256 - g_ghost_part) +
                                   c * g_ghost_part) >> 8);
    }
}

static void vrx_ground_mesh_build(void)
{
    /* Quad at y=0, x/z in [-192, 192] m (98304 units): large enough that
     * the follow camera (and the S3a test circuit) never leaves it. */
    const S3L_Unit e = 98304;
    g_ground_verts[0] = -e; g_ground_verts[1] = 0; g_ground_verts[2] = -e;
    g_ground_verts[3] = e;  g_ground_verts[4] = 0; g_ground_verts[5] = -e;
    g_ground_verts[6] = e;  g_ground_verts[7] = 0; g_ground_verts[8] = e;
    g_ground_verts[9] = -e; g_ground_verts[10] = 0; g_ground_verts[11] = e;
}

static void plane_set(int model, int triangle)
{
    const S3L_Model3D *m = &g_models[model];
    const S3L_Index *t = &m->triangles[triangle * 3];
    const S3L_Unit *a = &m->vertices[t[0] * 3];
    float e[2][3];
    int i, k;

    g_plane.model = model;
    g_plane.triangle = triangle;
    for (i = 0; i < 2; i++) {
        const S3L_Unit *b = &m->vertices[t[i + 1] * 3];

        for (k = 0; k < 3; k++) {
            e[i][k] = (float)(b[k] - a[k]) / 512.0f;
        }
    }
    g_plane.d = 0.0f;
    for (k = 0; k < 3; k++) {
        int u = (k + 1) % 3, w = (k + 2) % 3;

        g_plane.n[k] = e[0][u] * e[1][w] - e[0][w] * e[1][u];
        g_plane.d += g_plane.n[k] * (float)a[k] / 512.0f;
    }
}

/* 1 / distance (m) of the pixel's place on its triangle. */
static float pixel_nearness(const S3L_PixelInfo *p)
{
    const float step = 2.0f / VRX_RENDER_WIDTH;
    float across, w;

    if (p->modelIndex != g_plane.model ||
        p->triangleIndex != g_plane.triangle) {
        plane_set((int)p->modelIndex, (int)p->triangleIndex);
    }
    across = g_plane.n[0] * (float)(p->x - VRX_RENDER_WIDTH / 2) * step +
             g_plane.n[1] * (float)(VRX_RENDER_HEIGHT / 2 - p->y) * step +
             g_plane.n[2];
    w = g_plane.d != 0.0f ? across / g_plane.d : 0.0f;
    /* Seen edge on, a pixel may lie just off its plane. */
    return w > 0.0f ? w : 512.0f / (float)(p->depth + 256);
}

/* Distance of the pixel on its triangle, for vrx_night_pixels. */
static uint16_t pixel_distance(const S3L_PixelInfo *p)
{
    float w = pixel_nearness(p) * VRX_NIGHT_NEAR;

    return (uint16_t)(w < 1.0f ? 1.0f : w > 65534.0f ? 65534.0f : w);
}

/* World direction of pixel x, y: metres for each metre along the view. */
static void pixel_ray(int x, int y, float ray[3])
{
    const float step = 2.0f / VRX_RENDER_WIDTH;
    float side = (float)(x - VRX_RENDER_WIDTH / 2) * step / g_view.zoom;
    float up = (float)(VRX_RENDER_HEIGHT / 2 - y) * step / g_view.zoom;
    float ahead = g_view.cos_pitch - up * g_view.sin_pitch;

    ray[0] = side * g_view.cos_yaw + ahead * g_view.sin_yaw;
    ray[1] = up * g_view.cos_pitch + g_view.sin_pitch;
    ray[2] = ahead * g_view.cos_yaw - side * g_view.sin_yaw;
}

/* Darken the ground at pixel x, y, `z` metres along the view. The darkest of
 * the shadows there counts, so two cars side by side make no black patch. */
static void pixel_shadow(int x, int y, float z)
{
    int at = y * VRX_RENDER_WIDTH + x, bits = g_shadow_mask[at], i;
    uint8_t *rgb = &g_fb[at * VRX_RENDER_BYTES_PER_PIXEL];
    float dark = 0.0f, ray[3], p[3];
    int keep;

    pixel_ray(x, y, ray);
    for (i = 0; i < 3; i++) {
        p[i] = g_view.pos[i] / 512.0f + ray[i] * z;
    }
    for (i = 0; bits != 0; i++, bits >>= 1) {
        const render_shadow *s = &g_shadow[i];
        float dx, dz, u, v, q;

        if (!(bits & 1)) {
            continue;
        }
        dx = p[0] - s->center[0];
        dz = p[2] - s->center[2];
        if (fabsf(p[1] - s->center[1] - dx * s->slope[0] -
                  dz * s->slope[1]) > VRX_SHADOW_REACH_M) {
            continue; /* the road above or below */
        }
        u = (dx * s->cos_yaw - dz * s->sin_yaw) / s->half_width;
        v = (dx * s->sin_yaw + dz * s->cos_yaw) / s->half_length;
        u *= u;
        v *= v;
        q = u * u + v * v; /* a rectangle with round corners */
        if (q < 1.0f) {
            /* the outer half fades out */
            q = s->strength * (q < 0.5f ? 1.0f : 2.0f - 2.0f * q);
            dark = q > dark ? q : dark;
        }
    }
    keep = 256 - (int)(dark * 256.0f);
    for (i = 0; i < 3; i++) {
        rgb[i] = (uint8_t)(rgb[i] * keep >> 8);
    }
}

/* The shadows of this frame and the pixels each can reach: the box round its
 * corners, a little above and below the ground. */
static void shadows_set(void)
{
    int i, k, y;

    memset(g_shadow_mask, 0, sizeof g_shadow_mask);
    g_shadow_seen = 0;
    for (i = 0; i < g_shadow_count; i++) {
        const vrx_shadow *in = &g_shadow_in[i];
        render_shadow *s = &g_shadow[i];
        fx32 corner[VRX_SHADOW_CORNERS][3];
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
        int behind = 0, left, right, top, bottom;

        for (k = 0; k < 3; k++) {
            s->center[k] = fx32_to_float(in->center[k]);
        }
        s->slope[0] = fx32_to_float(in->slope[0]);
        s->slope[1] = fx32_to_float(in->slope[1]);
        s->sin_yaw = fx32_to_float(in->sin_yaw);
        s->cos_yaw = fx32_to_float(in->cos_yaw);
        s->half_width = fx32_to_float(in->half_width);
        s->half_length = fx32_to_float(in->half_length);
        s->strength = fx32_to_float(in->strength);
        if (s->half_width <= 0.0f || s->half_length <= 0.0f) {
            continue;
        }
        vrx_shadow_corners(in, corner);
        for (k = 0; k < 2 * VRX_SHADOW_CORNERS; k++) {
            const fx32 *c = corner[k / 2];
            float up = (k & 1) ? VRX_SHADOW_REACH_M : -VRX_SHADOW_REACH_M;
            float dx = fx32_to_float(c[0]) - g_view.pos[0] / 512.0f;
            float dy = fx32_to_float(c[1]) + up - g_view.pos[1] / 512.0f;
            float dz = fx32_to_float(c[2]) - g_view.pos[2] / 512.0f;
            float ahead = dx * g_view.sin_yaw + dz * g_view.cos_yaw;
            float z = dy * g_view.sin_pitch + ahead * g_view.cos_pitch;
            float half = VRX_RENDER_WIDTH * 0.5f * g_view.zoom, sx, sy;

            if (z < 0.2f) {
                behind++;
                continue;
            }
            sx = VRX_RENDER_WIDTH * 0.5f +
                 (dx * g_view.cos_yaw - dz * g_view.sin_yaw) / z * half;
            sy = VRX_RENDER_HEIGHT * 0.5f -
                 (dy * g_view.cos_pitch - ahead * g_view.sin_pitch) / z * half;
            x0 = sx < x0 ? sx : x0;
            x1 = sx > x1 ? sx : x1;
            y0 = sy < y0 ? sy : y0;
            y1 = sy > y1 ? sy : y1;
        }
        if (behind == 2 * VRX_SHADOW_CORNERS) {
            continue;
        }
        if (behind > 0) { /* round the camera: anywhere */
            x0 = y0 = 0.0f;
            x1 = VRX_RENDER_WIDTH;
            y1 = VRX_RENDER_HEIGHT;
        }
        if (x1 < 0.0f || y1 < 0.0f || x0 >= VRX_RENDER_WIDTH ||
            y0 >= VRX_RENDER_HEIGHT) {
            continue;
        }
        left = x0 < 1.0f ? 0 : (int)x0 - 1;
        top = y0 < 1.0f ? 0 : (int)y0 - 1;
        right = x1 >= VRX_RENDER_WIDTH - 2 ? VRX_RENDER_WIDTH - 1
                                           : (int)x1 + 1;
        bottom = y1 >= VRX_RENDER_HEIGHT - 2 ? VRX_RENDER_HEIGHT - 1
                                             : (int)y1 + 1;
        for (y = top; y <= bottom; y++) {
            uint8_t *m = &g_shadow_mask[y * VRX_RENDER_WIDTH];

            for (k = left; k <= right; k++) {
                m[k] |= (uint8_t)(1u << i);
            }
        }
        g_shadow_seen = 1;
    }
}

/* The ground plane, drawn first and on its own, at height `ground` (m). */
static void shadows_on_ground(float ground)
{
    int x, y;

    for (y = 0; y < VRX_RENDER_HEIGHT; y++) {
        for (x = 0; x < VRX_RENDER_WIDTH; x++) {
            float ray[3];

            if (g_shadow_mask[y * VRX_RENDER_WIDTH + x] == 0) {
                continue;
            }
            pixel_ray(x, y, ray);
            if (ray[1] < -1e-4f) {
                pixel_shadow(x, y, (ground - g_view.pos[1] / 512.0f) / ray[1]);
            }
        }
    }
}

static int pixel_glows(const S3L_PixelInfo *p)
{
    int m = (int)p->modelIndex;

    if (m == VRX_MODEL_SCENERY) {
        return vrx_night_glows(VRX_COLOR_BASE(g_scn_color[p->triangleIndex]));
    }
    if (m == VRX_MODEL_CAR) {
        return g_car_glow[0][p->triangleIndex];
    }
    return m >= VRX_MODEL_OPPONENT &&
           m < VRX_MODEL_OPPONENT + VRX_RENDER_MAX_OPPONENTS &&
           g_car_glow[1 + m - VRX_MODEL_OPPONENT][p->triangleIndex];
}

static void pixel_color(const S3L_PixelInfo *p)
{
    /* Defensive: the library clips to the viewport, but a bad index or
     * coordinate must never write out of bounds of the framebuffer. */
    if (p->x < 0 || p->x >= VRX_RENDER_WIDTH ||
        p->y < 0 || p->y >= VRX_RENDER_HEIGHT)
        return;

    /* Flat shading by model index (spec section 10 baseline): car = red,
     * ground = green, track = per-segment surface palette (D-S3-18). */
    size_t off = ((size_t)p->y * VRX_RENDER_WIDTH + p->x) * VRX_RENDER_BYTES_PER_PIXEL;
    int color = VRX_COLOR_COUNT;

    if (g_ghost_pass) {
        ghost_pixel(off, (uint32_t)p->triangleIndex);
        return;
    }
    if (vrx_night_on) {
        g_night_depth[p->y * VRX_RENDER_WIDTH + p->x] =
            pixel_glows(p) ? VRX_NIGHT_GLOW : pixel_distance(p);
    }
    switch ((int)p->modelIndex) {
    case VRX_MODEL_CAR:
        /* Per-triangle colours of this frame (vrx_car_colors). Body and
         * tyre stay outside the suite-10 ground-green detection band. */
        memcpy(&g_fb[off], g_car_rgb[0][p->triangleIndex],
               VRX_RENDER_BYTES_PER_PIXEL);
        return;
    case VRX_MODEL_GROUND:
        color = VRX_COLOR_GROUND;
        break;
    case VRX_MODEL_TRACK: {
        /* triangleIndex -> segment (two triangles per quad) -> surface.
         * The palette stays outside the suite-10 detection bands. */
        const vrx_track *trk = vrx_track_get();
        uint16_t seg = g_track_tri_seg[p->triangleIndex];
        color = VRX_COLOR_ROAD; /* defensive fallback */
        if (trk != NULL && seg < trk->header.segment_count) {
            uint16_t surf = vrx_track_segments()[seg].surface_type;
            if (surf < VRX_SURFACE_COUNT) {
                color = vrx_surface_color(surf);
            }
            if (g_start_line && seg == trk->checkpoints[0]) {
                color = VRX_COLOR_START_LINE;
            }
        }
        break;
    }
    case VRX_MODEL_SCENERY:
        vrx_color_word_rgb(g_scn_color[p->triangleIndex], &g_fb[off]);
        return;
    case VRX_MODEL_MARKS:
        color = g_mark_color[p->triangleIndex];
        break;
    default:
        if (p->modelIndex >= VRX_MODEL_OPPONENT &&
            p->modelIndex < VRX_MODEL_COUNT) {
            memcpy(&g_fb[off],
                   g_car_rgb[1 + p->modelIndex - VRX_MODEL_OPPONENT]
                            [p->triangleIndex],
                   VRX_RENDER_BYTES_PER_PIXEL);
            return;
        }
        break;
    }
    if (color < VRX_COLOR_COUNT) {
        memcpy(&g_fb[off], vrx_palette_rgb((unsigned)color),
               VRX_RENDER_BYTES_PER_PIXEL);
    } else {
        memset(&g_fb[off], 0, VRX_RENDER_BYTES_PER_PIXEL);
    }
}

static void vrx_render_pixel(S3L_PixelInfo *p)
{
    int m = (int)p->modelIndex;

    pixel_color(p);
    /* On the road, its marks and the scenery, never on a car; the ground
     * plane has shadows_on_ground. */
    if (g_shadow_seen &&
        (m == VRX_MODEL_TRACK || m == VRX_MODEL_MARKS ||
         m == VRX_MODEL_SCENERY) &&
        p->x >= 0 && p->x < VRX_RENDER_WIDTH && p->y >= 0 &&
        p->y < VRX_RENDER_HEIGHT &&
        g_shadow_mask[p->y * VRX_RENDER_WIDTH + p->x] != 0) {
        pixel_shadow(p->x, p->y, 1.0f / pixel_nearness(p));
    }
}

void vrx_render_set_shadows(const vrx_shadow *shadows, int count)
{
    g_shadow_in = shadows;
    g_shadow_count = shadows == NULL || count < 0 ? 0
                     : count > VRX_RENDER_MAX_SHADOWS ? VRX_RENDER_MAX_SHADOWS
                                                      : count;
}

void vrx_render_init(vrx_render_clock_fn now_us)
{
    int i;

    g_clock = now_us;
    g_fb = NULL;

    for (i = 0; i < VRX_CAR_MODEL_COUNT; i++) {
        vrx_car_mesh_build(i);
    }
    vrx_ground_mesh_build();

    /* Spin-phase state (D-S3-28): fresh phases, tick 0 - the first frame
     * integrates dt = 0, so test output stays deterministic. */
    memset(g_wheel_spin, 0, sizeof g_wheel_spin);
    g_last_tick = 0;
    memset(g_opp_spin, 0, sizeof g_opp_spin);
    memset(g_opp_tick, 0, sizeof g_opp_tick);
    g_opp_scene = NULL;
    g_opp_count = 0;
    vrx_render_set_shadows(NULL, 0);
    g_ghost = NULL;

    /* NOTE: S3L_model3DInit counts are VERTEX and TRIANGLE counts (the
     * library multiplies by 3 internally); passing component counts made
     * it read far past the index arrays -> OOB vertex refs -> SIGSEGV. */
    S3L_model3DInit(g_car_view, g_mesh[0].body_verts + 48, g_mesh[0].tris,
                    g_mesh[0].body_tris + 4 * VRX_CAR_TRI_WHEEL,
                    &g_models[VRX_MODEL_CAR]);
    S3L_model3DInit(g_ground_view, 4, g_ground_tris, 2, &g_models[VRX_MODEL_GROUND]);
    /* Ground: no backface culling (probe finding). Car: no culling
     * either (D-S3-27) - the hex-prism winding is not worth proving
     * under culling, and convex placeholders look identical with the
     * z-buffer. (S3a note: the probe cube rendered solid with the CCW
     * default.) */
    g_models[VRX_MODEL_GROUND].config.backfaceCulling = 0;
    g_models[VRX_MODEL_CAR].config.backfaceCulling = 0;
    for (i = 0; i < VRX_RENDER_MAX_OPPONENTS; i++) {
        S3L_Model3D *m = &g_models[VRX_MODEL_OPPONENT + i];

        S3L_model3DInit(g_opp_view[i], g_mesh[0].body_verts + 48,
                        g_mesh[0].tris,
                        g_mesh[0].body_tris + 4 * VRX_CAR_TRI_WHEEL, m);
        m->config.backfaceCulling = 0;
        m->config.visible = 0;
    }
    /* Track model (S3b-3): invisible until the first successful mesh
     * build (collect stage); no backface culling - the road is seen
     * from both sides like the ground (D-S3-18). */
    g_models[VRX_MODEL_TRACK].config.backfaceCulling = 0;
    g_models[VRX_MODEL_TRACK].config.visible = 0;
    g_models[VRX_MODEL_SCENERY].config.visible = 0;
    g_models[VRX_MODEL_MARKS].config.visible = 0;
}

static fx32 lerp_fx(fx32 a, fx32 b, float t)
{
    return a + (fx32)((float)(b - a) * t);
}

static fx_turn lerp_turn(fx_turn a, fx_turn b, float t)
{
    return (fx_turn)(a + (int)((float)(int16_t)(fx_turn)(b - a) * t));
}

void vrx_render_scene_lerp(const vrx_render_scene *a,
                           const vrx_render_scene *b, float t,
                           vrx_render_scene *out)
{
    vrx_render_scene s = *b; /* out may alias a or b */
    int i;

    for (i = 0; i < 3; i++) {
        s.car_position[i] = lerp_fx(a->car_position[i], b->car_position[i], t);
        s.camera_position[i] =
            lerp_fx(a->camera_position[i], b->camera_position[i], t);
        s.camera_target[i] =
            lerp_fx(a->camera_target[i], b->camera_target[i], t);
    }
    for (i = 0; i < 4; i++) {
        s.wheel_suspension[i] =
            lerp_fx(a->wheel_suspension[i], b->wheel_suspension[i], t);
    }
    s.car_steer = lerp_fx(a->car_steer, b->car_steer, t);
    s.car_yaw = lerp_turn(a->car_yaw, b->car_yaw, t);
    s.car_pitch = lerp_turn(a->car_pitch, b->car_pitch, t);
    s.car_roll = lerp_turn(a->car_roll, b->car_roll, t);
    s.camera_yaw = lerp_turn(a->camera_yaw, b->camera_yaw, t);
    s.camera_pitch = lerp_turn(a->camera_pitch, b->camera_pitch, t);
    s.camera_zoom = lerp_fx(a->camera_zoom, b->camera_zoom, t);
    *out = s;
}

void vrx_render_resize(uint32_t width, uint32_t height)
{
    /* D-S3-4: internal resolution is fixed (640x480). Accepted for
     * interface parity (D-S3-3); no-op in S3a. */
    (void)width;
    (void)height;
}

void vrx_render_shutdown(void)
{
    g_clock = NULL;
    g_fb = NULL;
}

static uint64_t now_us_or_zero(void)
{
    return g_clock ? (uint64_t)g_clock() : 0u;
}

/* Build (or refresh) the track road mesh model from the v1 singleton
 * (S3b-3, D-S3-18). Read-only on track data. Returns 1 when the model
 * is ready to draw, 0 when no track exists / the mesh was rejected.
 * Called from the collect stage while draw_track is set: the track is
 * immutable after init, and the per-frame rebuild avoids stale caches
 * across re-inits (e.g. between tests) at negligible cost. */
static int vrx_render_track_build(void)
{
    const vrx_track *trk = vrx_track_get();
    const vrx_track_segment *segs;
    uint16_t n, vc, i;

    if (trk == NULL) {
        return 0;
    }
    n = trk->header.segment_count;
    segs = vrx_track_segments();
    if (segs == NULL || n == 0) {
        return 0;
    }

    vc = vrx_track_mesh_build(segs, n, g_track_mesh_fx);
    if (vc == 0) {
        return 0;
    }

    /* fx32 metres -> library units, with the render-only lift (D-S3-18;
     * the mesh builder output stays true geometry). */
    for (i = 0; i < vc; i++) {
        g_track_verts[i * 3 + 0] = m_to_u(g_track_mesh_fx[i * 3 + 0]);
        g_track_verts[i * 3 + 1] = m_to_u(g_track_mesh_fx[i * 3 + 1]) +
                                   VRX_TRACK_LIFT_UNITS;
        g_track_verts[i * 3 + 2] = m_to_u(g_track_mesh_fx[i * 3 + 2]);
    }

    /* Quad indices (D-S3-17 formula): vertex 2i = left edge, 2i+1 =
     * right edge; j = (i+1) % n closes the loop. */
    for (i = 0; i < n; i++) {
        uint16_t j = (uint16_t)((i + 1) % n);
        uint16_t *t = &g_track_tris[(size_t)i * 6];
        t[0] = (uint16_t)(i * 2);
        t[1] = (uint16_t)(i * 2 + 1);
        t[2] = (uint16_t)(j * 2 + 1);
        t[3] = (uint16_t)(i * 2);
        t[4] = (uint16_t)(j * 2 + 1);
        t[5] = (uint16_t)(j * 2);
        g_track_tri_seg[i * 2] = g_track_tri_seg[i * 2 + 1] = i;
    }

    /* D-S3-10: model3DInit takes VERTEX and TRIANGLE counts (the library
     * multiplies by 3 internally), never component counts. */
    S3L_model3DInit(g_track_verts, (S3L_Index)(vc / 3), g_track_tris,
                    (S3L_Index)(n * 2), &g_models[VRX_MODEL_TRACK]);
    g_models[VRX_MODEL_TRACK].config.backfaceCulling = 0;
    return 1;
}

/* Road marks model (D-MARK-1) in world units, each layer lifted over the
 * road. Returns 1 when there is something to draw. */
static int vrx_render_marks_build(void)
{
    const vrx_road_mark *marks = vrx_road_marks();
    int n = vrx_road_marks_count(), i, j, k, nv = 0, nt = 0;

    for (i = 0; i < n; i++) {
        const vrx_road_mark *m = &marks[i];
        int lift = VRX_TRACK_LIFT_UNITS + (m->layer + 1) * VRX_MARK_LIFT_UNITS;
        S3L_Unit c[4][3];
        float dx, dz, len;
        int pieces;

        if (vrx_road_marks_far_only(i)) {
            continue;
        }
        for (k = 0; k < 4; k++) {
            const fx32 *p = vrx_road_marks_point(m->v[k]);

            c[k][0] = m_to_u(p[0]);
            c[k][1] = m_to_u(p[1]) + lift;
            c[k][2] = m_to_u(p[2]);
        }
        /* Pieces of about 2 m along: vrx_render_marks_cull then drops
         * only the piece under the camera. */
        dx = (float)(c[3][0] - c[0][0]);
        dz = (float)(c[3][2] - c[0][2]);
        len = sqrtf(dx * dx + dz * dz) / (float)S3L_F;
        pieces = (int)(len / 2.0f) + 1;
        if (pieces > VRX_MARK_MAX_PIECES) {
            pieces = VRX_MARK_MAX_PIECES;
        }
        for (j = 0; j <= pieces; j++) {
            for (k = 0; k < 3; k++) {
                g_mark_verts[(nv + 2 * j) * 3 + k] =
                    c[0][k] + (c[3][k] - c[0][k]) * j / pieces;
                g_mark_verts[(nv + 2 * j + 1) * 3 + k] =
                    c[1][k] + (c[2][k] - c[1][k]) * j / pieces;
            }
        }
        for (j = 0; j < pieces; j++, nt += 2) {
            S3L_Index *t = &g_mark_tris[nt * 3];
            int a = nv + 2 * j;

            t[0] = (S3L_Index)a;
            t[1] = (S3L_Index)(a + 1);
            t[2] = (S3L_Index)(a + 3);
            t[3] = (S3L_Index)a;
            t[4] = (S3L_Index)(a + 3);
            t[5] = (S3L_Index)(a + 2);
            g_mark_color[nt] = g_mark_color[nt + 1] = m->color;
        }
        nv += 2 * (pieces + 1);
    }
    if (nt == 0) {
        return 0;
    }
    S3L_model3DInit(g_mark_verts, (S3L_Index)nv, g_mark_tris, (S3L_Index)nt,
                    &g_models[VRX_MODEL_MARKS]);
    g_models[VRX_MODEL_MARKS].config.backfaceCulling = 0;
    return 1;
}

/* Append one vertex (metres) / one triangle to the scenery mesh. */
static void scn_vert(int *nv, float x, float y, float z)
{
    S3L_Unit *p = &g_scn_verts[*nv * 3];
    p[0] = car_u(x);
    p[1] = car_u(y);
    p[2] = car_u(z);
    (*nv)++;
}

static void scn_tri(int *nt, int a, int b, int c, int color)
{
    S3L_Index *t = &g_scn_tris[*nt * 3];
    t[0] = (S3L_Index)a;
    t[1] = (S3L_Index)b;
    t[2] = (S3L_Index)c;
    g_scn_color[*nt] = (uint16_t)color;
    (*nt)++;
}

/* Upright box along the ground line a -> b, `half` metres to each side. */
static void scn_beam(int *nv, int *nt, float ax, float az, float bx, float bz,
                     float y0, float y1, float half, int color)
{
    float dx = bx - ax, dz = bz - az;
    float len = sqrtf(dx * dx + dz * dz);
    float ox, oz;
    int base = *nv, i;

    if (len <= 0.0f) {
        return;
    }
    ox = -dz / len * half;
    oz = dx / len * half;
    /* Corner order of box_tris. */
    scn_vert(nv, ax - ox, y0, az - oz);
    scn_vert(nv, bx - ox, y0, bz - oz);
    scn_vert(nv, bx - ox, y1, bz - oz);
    scn_vert(nv, ax - ox, y1, az - oz);
    scn_vert(nv, ax + ox, y0, az + oz);
    scn_vert(nv, bx + ox, y0, bz + oz);
    scn_vert(nv, bx + ox, y1, bz + oz);
    scn_vert(nv, ax + ox, y1, az + oz);
    for (i = 0; i < 36; i += 3) {
        scn_tri(nt, base + box_tris[i], base + box_tris[i + 1],
                base + box_tris[i + 2], color);
    }
}

/* 1 when the XZ point (x, z) lies within the barrier of a segment whose
 * centre is more than VRX_SCENERY_LEVEL_M below `y` (S5-8: this part of a
 * raised road is a bridge over another road). */
static int over_road(float x, float z, float y)
{
    const vrx_track_segment *segs = vrx_track_segments();
    int n = vrx_track_get()->header.segment_count, k;
    float level = fx32_to_float(VRX_SCENERY_LEVEL_M);

    for (k = 0; k < n; k++) {
        float dx = x - fx32_to_float(segs[k].center[0]);
        float dz = z - fx32_to_float(segs[k].center[2]);
        float lim = fx32_to_float((segs[k].width >> 1) + segs[k].barrier) +
                    1.0f;
        if (y - fx32_to_float(segs[k].center[1]) > level &&
            dx * dx + dz * dz < lim * lim) {
            return 1;
        }
    }
    return 0;
}

/* Raised road sides (S5-8, D-S5-23). Beyond the road edge the physics
 * ground stays at the edge height out to the barrier; where that is
 * visibly above the ground plane, draw it: a verge at the edge height out
 * to the barrier line, then an embankment down to the ground - except
 * where the road is a bridge over another road. Needs the track mesh
 * (g_track_mesh_fx, true geometry) of this frame. Nothing on a flat
 * circuit. */
#define VRX_BANK_MIN_M 0.15f

static void vrx_render_banks_build(int *nv, int *nt)
{
    const vrx_track *trk = vrx_track_get();
    const vrx_track_segment *segs;
    int n, i, side, used = 0;

    if (trk == NULL || !vrx_track_has_relief()) {
        return;
    }
    segs = vrx_track_segments();
    n = trk->header.segment_count;
    if (vrx_track_mesh_build(segs, (uint16_t)n, g_track_mesh_fx) == 0) {
        return;
    }
    for (i = 0; i < n && used < VRX_SCN_MAX_BANK_SEGS; i++) {
        int j = (i + 1) % n, any = 0;

        for (side = 0; side < 2; side++) {
            /* Vertex 2i + side: side 0 = the +X (right) edge, 1 = -X. */
            const fx32 *ea = &g_track_mesh_fx[(2 * i + side) * 3];
            const fx32 *eb = &g_track_mesh_fx[(2 * j + side) * 3];
            float ya = fx32_to_float(ea[1]), yb = fx32_to_float(eb[1]);
            float ax = fx32_to_float(ea[0]), az = fx32_to_float(ea[2]);
            float bx = fx32_to_float(eb[0]), bz = fx32_to_float(eb[2]);
            float ca = fx32_to_float(segs[i].barrier);
            float cb = fx32_to_float(segs[j].barrier);
            float ra[2], rb[2], len, oax, oaz, obx, obz;
            int base;

            if (ya < VRX_BANK_MIN_M && yb < VRX_BANK_MIN_M) {
                continue;
            }
            /* Outward unit vectors: from the centre through the edge. */
            ra[0] = ax - fx32_to_float(segs[i].center[0]);
            ra[1] = az - fx32_to_float(segs[i].center[2]);
            rb[0] = bx - fx32_to_float(segs[j].center[0]);
            rb[1] = bz - fx32_to_float(segs[j].center[2]);
            len = sqrtf(ra[0] * ra[0] + ra[1] * ra[1]);
            if (len <= 0.0f) {
                continue;
            }
            oax = ax + ra[0] / len * ca;
            oaz = az + ra[1] / len * ca;
            len = sqrtf(rb[0] * rb[0] + rb[1] * rb[1]);
            if (len <= 0.0f) {
                continue;
            }
            obx = bx + rb[0] / len * cb;
            obz = bz + rb[1] / len * cb;
            any = 1;

            /* Verge, a little above the road lift's ground drop. */
            base = *nv;
            scn_vert(nv, ax, ya, az);
            scn_vert(nv, bx, yb, bz);
            scn_vert(nv, obx, yb, obz);
            scn_vert(nv, oax, ya, oaz);
            scn_tri(nt, base, base + 1, base + 2,
                    VRX_COLOR_ROAD + VRX_SURFACE_GRASS);
            scn_tri(nt, base, base + 2, base + 3,
                    VRX_COLOR_ROAD + VRX_SURFACE_GRASS);
            /* Embankment, unless this is a bridge over a road. */
            if (!over_road(oax, oaz, ya) && !over_road(obx, obz, yb)) {
                base = *nv;
                scn_vert(nv, oax, ya, oaz);
                scn_vert(nv, obx, yb, obz);
                scn_vert(nv, obx, VRX_SCN_BASE_M, obz);
                scn_vert(nv, oax, VRX_SCN_BASE_M, oaz);
                scn_tri(nt, base, base + 1, base + 2, VRX_COLOR_EARTH);
                scn_tri(nt, base, base + 2, base + 3, VRX_COLOR_EARTH);
            }
        }
        used += any;
    }
}

/* Build the scenery mesh from the placement singleton (S3d, D-S3-47).
 * Rebuilt per frame like the track mesh, for the same reason (no stale
 * cache across re-inits). Returns 1 when there is something to draw. */
static int vrx_render_scenery_build(void)
{
    const vrx_scenery *scn = vrx_scenery_get();
    int nv = 0, nt = 0, side, i, k;

    if (scn == NULL) {
        return 0;
    }

    for (side = 0; side < 2; side++) {
        int base = nv, n = scn->post_count;
        for (i = 0; i < n; i++) {
            float x = fx32_to_float(scn->post[side][i].x);
            float z = fx32_to_float(scn->post[side][i].z);
            float y = fx32_to_float(scn->post[side][i].y);
            float top = y + 0.8f;
            if (scn->post_top[side][i] != 0) { /* tunnel wall (S5-8) */
                top = fx32_to_float(scn->post_top[side][i]) - 0.3f;
            }
            scn_vert(&nv, x, y + VRX_SCN_BASE_M, z);
            scn_vert(&nv, x, top, z);
        }
        for (i = 0; i < n; i++) {
            int j = (i + 1) % n;
            int c = ((i >> 1) & 1) ? VRX_COLOR_BARRIER_WHITE : VRX_COLOR_BARRIER_RED;
            if (scn->post_top[side][i] != 0 || scn->post_top[side][j] != 0) {
                c = VRX_COLOR_CONCRETE;
            }
            if (scn->post_ok[side][i] && scn->post_ok[side][j]) {
                scn_tri(&nt, base + 2 * i, base + 2 * j, base + 2 * j + 1, c);
                scn_tri(&nt, base + 2 * i, base + 2 * j + 1, base + 2 * i + 1,
                        c);
            }
        }
    }

    for (i = 0; i < scn->tree_count; i++) {
        static const float tri3[3][2] = {
            { 0.0f, 0.2f }, { 0.17f, -0.1f }, { -0.17f, -0.1f }
        };
        static const float quad[4][2] = {
            { -1.0f, -1.0f }, { 1.0f, -1.0f }, { 1.0f, 1.0f }, { -1.0f, 1.0f }
        };
        int autumn = scn->tree[i].autumn;
        int leaf = autumn ? VRX_COLOR_AUTUMN + autumn - 1 : VRX_COLOR_LEAF;
        int dark = autumn ? VRX_COLOR_AUTUMN_DARK + autumn - 1
                          : VRX_COLOR_LEAF_DARK;
        float x = fx32_to_float(scn->tree[i].x);
        float z = fx32_to_float(scn->tree[i].z);
        float h = fx32_to_float(scn->tree[i].height);
        /* Corner distance = the crown radius the placement reserves. */
        float r = fx32_to_float(VRX_SCENERY_TREE_RADIUS) * 0.7071f;
        int base = nv;
        for (k = 0; k < 3; k++) {
            scn_vert(&nv, x + tri3[k][0], VRX_SCN_BASE_M, z + tri3[k][1]);
            scn_vert(&nv, x + tri3[k][0], h * 0.4f, z + tri3[k][1]);
        }
        for (k = 0; k < 3; k++) {
            int j = (k + 1) % 3;
            scn_tri(&nt, base + 2 * k, base + 2 * j, base + 2 * j + 1,
                    VRX_COLOR_TRUNK);
            scn_tri(&nt, base + 2 * k, base + 2 * j + 1, base + 2 * k + 1,
                    VRX_COLOR_TRUNK);
        }
        base = nv;
        for (k = 0; k < 4; k++) {
            scn_vert(&nv, x + quad[k][0] * r, h * 0.3f, z + quad[k][1] * r);
        }
        scn_vert(&nv, x, h, z);
        for (k = 0; k < 4; k++) {
            scn_tri(&nt, base + k, base + (k + 1) % 4, base + 4,
                    (k & 1) ? dark : leaf);
        }
        if (g_shadow_in != NULL) {
            /* Its shadow (D-SHD-1), just over the dropped ground, which is
             * drawn before all this and cannot win. */
            static const float ring[8][2] = {
                { 1.0f, 0.4f },   { 0.4f, 1.0f },   { -0.4f, 1.0f },
                { -1.0f, 0.4f },  { -1.0f, -0.4f }, { -0.4f, -1.0f },
                { 0.4f, -1.0f },  { 1.0f, -0.4f }
            };
            int shade = vrx_shadow_strength() * 9 / VRX_ONE; /* 4, 3, 2 */

            r = fx32_to_float(VRX_SCENERY_TREE_RADIUS) * 0.9f;
            base = nv;
            for (k = 0; k < 8; k++) {
                scn_vert(&nv, x + ring[k][0] * r, -0.1f, z + ring[k][1] * r);
            }
            for (k = 1; k < 7; k++) {
                scn_tri(&nt, base, base + k, base + k + 1,
                        VRX_COLOR_WORD(VRX_COLOR_GROUND, shade));
            }
        }
    }

    vrx_render_banks_build(&nv, &nt);

    if (scn->has_gantry) {
        float lx = fx32_to_float(scn->gantry[0].x);
        float lz = fx32_to_float(scn->gantry[0].z);
        float rx = fx32_to_float(scn->gantry[1].x);
        float rz = fx32_to_float(scn->gantry[1].z);
        float dx = rx - lx, dz = rz - lz;
        float len = sqrtf(dx * dx + dz * dz);
        if (len > 1.0f) {
            /* Legs grow outward from the reserved points. */
            float ux = dx / len * 0.4f, uz = dz / len * 0.4f;
            scn_beam(&nv, &nt, lx - ux, lz - uz, lx, lz, VRX_SCN_BASE_M, 6.0f,
                     0.2f, VRX_COLOR_GANTRY);
            scn_beam(&nv, &nt, rx, rz, rx + ux, rz + uz, VRX_SCN_BASE_M, 6.0f,
                     0.2f, VRX_COLOR_GANTRY);
            for (k = 0; k < 6; k++) {
                float a = (float)k / 6.0f, b = (float)(k + 1) / 6.0f;
                scn_beam(&nv, &nt, lx + dx * a, lz + dz * a, lx + dx * b,
                         lz + dz * b, 6.0f, 7.0f, 0.2f, VRX_COLOR_GANTRY_BEAM);
            }
        }
    }

    { /* street lamps (D-NGT-4) */
        const vrx_night_lamp *l;
        int n = vrx_night_lamps(&l);

        for (i = 0; i < n; i++, l++) {
            float x = fx32_to_float(l->foot[0]), z = fx32_to_float(l->foot[2]);
            float hx = fx32_to_float(l->head[0]);
            float hz = fx32_to_float(l->head[1]);
            float y = fx32_to_float(l->foot[1]);
            float top = y + fx32_to_float(VRX_NIGHT_POST_M);

            scn_beam(&nv, &nt, x - 0.08f, z, x + 0.08f, z,
                     y + VRX_SCN_BASE_M, top, 0.08f, VRX_COLOR_GANTRY);
            scn_beam(&nv, &nt, x, z, hx, hz, top - 0.2f, top, 0.15f,
                     VRX_COLOR_LAMP);
        }
    }

    S3L_model3DInit(g_scn_verts, (S3L_Index)nv, g_scn_tris, (S3L_Index)nt,
                    &g_models[VRX_MODEL_SCENERY]);
    g_models[VRX_MODEL_SCENERY].config.backfaceCulling = 0;
    return 1;
}

/* Drop scenery triangles the library cannot draw (D-S3-48). It stores
 * projected coordinates in int16 BEFORE its off-screen test, so a piece
 * far to the side but nearly level with the camera wraps around and covers
 * the screen. Such a piece is outside the 90 degree view anyway (pieces
 * are a few metres long). Runs on the view-space mesh. 45 = 14400 px off centre, well inside int16 even for the
 * differences the rasteriser takes. */
#define VRX_SCN_MAX_SLOPE 45

/* A zoomed view (D-CRR-13) stretches everything sideways, so far more would
 * wrap: there every piece wholly outside the picture is dropped. Not in the
 * plain views, whose pictures are pinned by the tests. */
static int g_cull_outside;

static int outside_view(const S3L_Unit *verts, const S3L_Index *tri)
{
    int code = 31, k;

    if (!g_cull_outside) {
        return 0;
    }
    for (k = 0; k < 3; k++) {
        const S3L_Unit *p = &verts[tri[k] * 3];

        code &= (p[2] < S3L_NEAR ? 1 : 0) | (p[0] > p[2] ? 2 : 0) |
                (p[0] < -p[2] ? 4 : 0) | (p[1] > p[2] ? 8 : 0) |
                (p[1] < -p[2] ? 16 : 0);
    }
    return code != 0;
}

static void vrx_render_scenery_cull(void)
{
    S3L_Model3D *m = &g_models[VRX_MODEL_SCENERY];
    int in, out = 0, k;

    for (in = 0; in < m->triangleCount; in++) {
        S3L_Unit z_min = 0, side = 0;
        for (k = 0; k < 3; k++) {
            const S3L_Unit *p = &g_scn_verts[g_scn_tris[in * 3 + k] * 3];
            if (k == 0 || p[2] < z_min) {
                z_min = p[2];
            }
            side = S3L_max(side, S3L_max(S3L_abs(p[0]), S3L_abs(p[1])));
        }
        if (outside_view(g_scn_verts, &g_scn_tris[in * 3]) ||
            side > S3L_max(z_min, S3L_NEAR) * VRX_SCN_MAX_SLOPE) {
            continue;
        }
        for (k = 0; k < 3; k++) {
            g_scn_tris[out * 3 + k] = g_scn_tris[in * 3 + k];
        }
        g_scn_color[out++] = g_scn_color[in];
    }
    m->triangleCount = (S3L_Index)out;
}

/* One plane of the view: near (0) or a side, four times as wide as the
 * picture. Positive inside. */
static float prop_plane(const float p[3], int plane)
{
    switch (plane) {
    case 0: return p[2] - (float)S3L_NEAR;
    case 1: return 4.0f * p[2] - p[0];
    case 2: return 4.0f * p[2] + p[0];
    default: return 4.0f * p[2] - (plane == 3 ? p[1] : -p[1]);
    }
}

/* Clip a face to those planes: the library drops or wraps such large ones
 * (see VRX_SCN_MAX_SLOPE). Returns the corners left. */
static int prop_clip(float poly[10][3], int n)
{
    float in[10][3];
    int plane, i, k, m;

    for (plane = 0; plane < 5 && n > 0; plane++) {
        memcpy(in, poly, sizeof in);
        m = 0;
        for (i = 0; i < n; i++) {
            const float *a = in[i], *b = in[(i + 1) % n];
            float da = prop_plane(a, plane), db = prop_plane(b, plane);

            if (da >= 0.0f) {
                memcpy(poly[m++], a, sizeof in[0]);
            }
            if ((da >= 0.0f) != (db >= 0.0f)) {
                for (k = 0; k < 3; k++) {
                    poly[m][k] = a[k] + (b[k] - a[k]) * da / (da - db);
                }
                m++;
            }
        }
        n = m;
    }
    return n;
}

/* Append the large scenery (D-SCN-1) to the scenery mesh, which is in view
 * space by now: the faces that vrx_prop_quads.c draws on the Saturn. */
static void vrx_render_props_add(const render_view *view, const fx32 pos[3],
                                 int steep)
{
    const vrx_scenery *scn = vrx_scenery_get();
    const vrx_props *props = scn != NULL ? scn->props : NULL;
    S3L_Model3D *m = &g_models[VRX_MODEL_SCENERY];
    int nv = m->vertexCount, nt = m->triangleCount, faces = 0, i, j, k;

    for (i = 0; props != NULL && i < props->count; i++) {
        const vrx_prop *p = &props->prop[i];
        const vrx_prop_point *point = &props->point[p->first_point];
        int want = vrx_prop_is_distant(p, pos) ? VRX_PROP_DISTANT
                                               : VRX_PROP_NEAR;
        int32_t eye[3];

        if (p->kind == VRX_PROP_TUNNEL && steep) {
            continue; /* seen from above it would hide its road */
        }
        vrx_prop_eye(p, pos, eye);
        for (j = 0; j < p->faces && faces < VRX_SCN_PROP_FACES; j++) {
            const vrx_prop_face *f = &props->face[p->first_face + j];
            float poly[10][3];
            int n = f->v[3] == f->v[2] ? 3 : 4;

            if (!(f->flags & want) || !vrx_prop_faces(f, point, eye)) {
                continue;
            }
            for (k = 0; k < n; k++) {
                const vrx_prop_point *c = &point[f->v[k]];
                float y = c->y != 0 ? (float)c->y / 100.0f : VRX_SCN_BASE_M;
                S3L_Unit u[3];
                int q;

                view_point(view, (float)p->x / 128.0f + (float)c->x * 5.12f,
                           y * 512.0f,
                           (float)p->z / 128.0f + (float)c->z * 5.12f, u);
                for (q = 0; q < 3; q++) {
                    poly[k][q] = (float)u[q];
                }
            }
            n = prop_clip(poly, n);
            if (n < 3) {
                continue;
            }
            faces++;
            for (k = 0; k < n; k++) {
                g_scn_verts[(nv + k) * 3] = (S3L_Unit)poly[k][0];
                g_scn_verts[(nv + k) * 3 + 1] = (S3L_Unit)poly[k][1];
                g_scn_verts[(nv + k) * 3 + 2] = (S3L_Unit)poly[k][2];
            }
            for (k = 1; k + 1 < n; k++) {
                scn_tri(&nt, nv, nv + k, nv + k + 1, f->color);
            }
            nv += n;
        }
    }
    m->vertexCount = (S3L_Index)nv;
    m->triangleCount = (S3L_Index)nt;
}

/* The same for the road mesh, on circuits with relief only (S5-8): from
 * the tunnel the bridge deck is level with the camera and wide, and
 * wrapped it covers the whole picture. Flat circuits keep every road
 * triangle (their pictures are pinned by the tests). */
static void vrx_render_track_cull(void)
{
    S3L_Model3D *m = &g_models[VRX_MODEL_TRACK];
    int in, out = 0, k;

    for (in = 0; in < m->triangleCount; in++) {
        S3L_Unit z_min = 0, side = 0;
        for (k = 0; k < 3; k++) {
            const S3L_Unit *p = &g_track_verts[g_track_tris[in * 3 + k] * 3];
            if (k == 0 || p[2] < z_min) {
                z_min = p[2];
            }
            side = S3L_max(side, S3L_max(S3L_abs(p[0]), S3L_abs(p[1])));
        }
        if (outside_view(g_track_verts, &g_track_tris[in * 3]) ||
            side > S3L_max(z_min, S3L_NEAR) * VRX_SCN_MAX_SLOPE) {
            continue;
        }
        for (k = 0; k < 3; k++) {
            g_track_tris[out * 3 + k] = g_track_tris[in * 3 + k];
        }
        g_track_tri_seg[out++] = g_track_tri_seg[in];
    }
    m->triangleCount = (S3L_Index)out;
}

/* The same for the road marks (D-MARK-1): a thin mark that wraps behind
 * the camera is drawn as a white band across the picture. */
static void vrx_render_marks_cull(void)
{
    S3L_Model3D *m = &g_models[VRX_MODEL_MARKS];
    int in, out = 0, k;

    for (in = 0; in < m->triangleCount; in++) {
        S3L_Unit z_min = 0, side = 0;
        for (k = 0; k < 3; k++) {
            const S3L_Unit *p = &g_mark_verts[g_mark_tris[in * 3 + k] * 3];
            if (k == 0 || p[2] < z_min) {
                z_min = p[2];
            }
            side = S3L_max(side, S3L_max(S3L_abs(p[0]), S3L_abs(p[1])));
        }
        if (outside_view(g_mark_verts, &g_mark_tris[in * 3]) ||
            side > S3L_max(z_min, S3L_NEAR) * VRX_SCN_MAX_SLOPE) {
            continue;
        }
        for (k = 0; k < 3; k++) {
            g_mark_tris[out * 3 + k] = g_mark_tris[in * 3 + k];
        }
        g_mark_color[out++] = g_mark_color[in];
    }
    m->triangleCount = (S3L_Index)out;
}

/* Backdrop with scenery on (D-S3-47/48): sky above the horizon, ground
 * colour below it, so ground the library fails to draw (D-S3-30) is not a
 * hole. The camera never rolls, so the horizon is one pixel row. */
static void vrx_render_backdrop(uint8_t *fb, const render_view *view,
                                int draw_ground)
{
    const size_t row = (size_t)VRX_RENDER_WIDTH * VRX_RENDER_BYTES_PER_PIXEL;
    float h = VRX_RENDER_HEIGHT * 0.5f;
    int horizon = VRX_RENDER_HEIGHT, y;
    size_t i;

    if (draw_ground && view->cos_pitch > 0.01f) {
        h += view->sin_pitch / view->cos_pitch * view->zoom *
             (VRX_RENDER_WIDTH * 0.5f);
        horizon = h < 0.0f ? 0
                  : h > VRX_RENDER_HEIGHT ? VRX_RENDER_HEIGHT : (int)h;
    }
    for (y = 0; y < VRX_RENDER_HEIGHT; y++) {
        uint8_t *dst = fb + (size_t)y * row;
        if (y == 0 || y == horizon) {
            const uint8_t *col = vrx_palette_rgb(
                y >= horizon   ? VRX_COLOR_GROUND
                : vrx_night_on ? VRX_COLOR_NIGHT_SKY : VRX_COLOR_SKY);
            for (i = 0; i < row; i++) {
                dst[i] = col[i % VRX_RENDER_BYTES_PER_PIXEL];
            }
        } else {
            memcpy(dst, dst - row, row);
        }
    }
}

void vrx_render_memory_get(vrx_render_memory *out)
{
    if (out == NULL) {
        return;
    }
    out->framebuffer = (uint32_t)VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT *
                       VRX_RENDER_BYTES_PER_PIXEL;
    out->z_buffer = (uint32_t)sizeof S3L_zBuffer;
    out->meshes = (uint32_t)(sizeof g_car_verts + sizeof g_car_view +
                             sizeof g_opp_view + sizeof g_opp_spin +
                             sizeof g_mesh + sizeof g_car_rgb + sizeof g_ground_view +
                             sizeof g_ground_verts + sizeof g_ground_tris +
                             sizeof g_track_mesh_fx + sizeof g_track_verts +
                             sizeof g_track_tris + sizeof g_track_tri_seg +
                             sizeof g_scn_verts +
                             sizeof g_scn_tris + sizeof g_scn_color +
                             sizeof g_night_depth + sizeof g_car_glow +
                             sizeof g_shadow_mask);
    /* The track singleton's storage is fixed by D-S3-16. */
    out->world = (uint32_t)(sizeof(vrx_track) +
                            sizeof(vrx_track_segment) *
                                (size_t)VRX_TRACK_MAX_SEGMENTS +
                            sizeof(vrx_scenery));
    out->total = out->framebuffer + out->z_buffer + out->meshes + out->world;
}

/* In a zoomed view: a car (radius 4 m) off to one side of the picture. */
static int car_outside(const render_view *view, float dx, float dz,
                       float depth)
{
    float side = fabsf(dx * view->cos_yaw - dz * view->sin_yaw);

    return view->zoom > 1.0f && (side - 4.0f) * view->zoom > depth + 4.0f;
}

/* The ghost over the finished picture, after the night's light: it is always
 * seen. The depth buffer is still that of the picture. */
static void ghost_draw(const render_view *view, const fx32 cam_pos[3],
                       S3L_Scene s3l_scene)
{
    S3L_Model3D *m = &g_models[VRX_MODEL_OPPONENT + GHOST_SLOT];
    int8_t visible[VRX_MODEL_COUNT];
    float dx, dy, dz, ahead;
    int i;

    if (g_ghost == NULL || g_ghost_part == 0 || g_opp_count > GHOST_SLOT) {
        return;
    }
    dx = fx32_to_float(g_ghost->car_position[0] - cam_pos[0]);
    dy = fx32_to_float(g_ghost->car_position[1] - cam_pos[1]);
    dz = fx32_to_float(g_ghost->car_position[2] - cam_pos[2]);
    ahead = view->cos_pitch * (view->sin_yaw * dx + view->cos_yaw * dz) +
            view->sin_pitch * dy;
    if (ahead <= -4.0f || car_outside(view, dx, dz, ahead)) {
        return;
    }
    vrx_car_load(g_ghost->car_model, m, g_opp_view[GHOST_SLOT]);
    vrx_car_spin_build(g_ghost, g_opp_spin[GHOST_SLOT],
                       &g_opp_tick[GHOST_SLOT]);
    view_car(view, g_ghost, g_opp_view[GHOST_SLOT], m->vertexCount);
    vrx_car_colors(g_ghost, VRX_COLOR_CAR, g_car_rgb[1 + GHOST_SLOT],
                   g_car_glow[1 + GHOST_SLOT]);
    memcpy(g_ghost_behind, g_fb, sizeof g_ghost_behind);
    for (i = 0; i < VRX_MODEL_COUNT; i++) {
        visible[i] = g_models[i].config.visible;
        g_models[i].config.visible = i == VRX_MODEL_OPPONENT + GHOST_SLOT;
    }
    g_ghost_pass = 1;
    S3L_drawScene(s3l_scene); /* no S3L_newFrame: it clears the depth */
    g_ghost_pass = 0;
    for (i = 0; i < VRX_MODEL_COUNT; i++) {
        g_models[i].config.visible = visible[i];
    }
}

void vrx_render_frame(const vrx_render_scene *scene,
                      uint8_t *framebuffer_rgb,
                      vrx_render_timings *timings)
{
    uint64_t t0, t1, t2, t3, t4;
    S3L_Scene s3l_scene;

    t0 = now_us_or_zero();

    /* --- Stage: collect (scene input -> render models + camera) --- */
    g_fb = framebuffer_rgb;
    memset(framebuffer_rgb, 0,
           (size_t)VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT * VRX_RENDER_BYTES_PER_PIXEL);

    /* Car physical elements (D-S3-28): rebuild the wheels/struts in body
     * space from the sim snapshot and integrate the visual spin phases.
     * Read-only on the scene; view_car applies the world transform. */

    /* Camera position + forward vector (needed by cull and rasterize).
     * Engine convention: +yaw turns the nose toward +X. */
    render_view view;
    fx32 cam_pos[3];
    float fwd_x, fwd_z;
    int track_on, steep, i;
    {
        const fx32 *aim = NULL; /* look-at point, if any */
        float yaw_rad, pitch_rad;

        if (scene->camera_follow) {
            yaw_rad = turn_to_rad(scene->car_yaw);
            cam_pos[0] = scene->car_position[0] -
                (fx32)(sinf(yaw_rad) * VRX_CAM_FOLLOW_DIST * 65536.0f);
            cam_pos[1] = scene->car_position[1] +
                (fx32)(VRX_CAM_FOLLOW_HEIGHT * 65536.0f);
            cam_pos[2] = scene->car_position[2] -
                (fx32)(cosf(yaw_rad) * VRX_CAM_FOLLOW_DIST * 65536.0f);
            aim = scene->car_position;
        } else {
            cam_pos[0] = scene->camera_position[0];
            cam_pos[1] = scene->camera_position[1];
            cam_pos[2] = scene->camera_position[2];
            if (scene->camera_look_at) {
                aim = scene->camera_target;
            }
        }
        yaw_rad = turn_to_rad(scene->camera_yaw);
        pitch_rad = turn_to_rad(scene->camera_pitch);
        if (aim != NULL) {
            float dx = fx32_to_float(aim[0] - cam_pos[0]);
            float dy = fx32_to_float(aim[1] - cam_pos[1]);
            float dz = fx32_to_float(aim[2] - cam_pos[2]);
            yaw_rad = atan2f(dx, dz);
            pitch_rad = atan2f(dy, sqrtf(dx * dx + dz * dz));
        }
        fwd_x = view.sin_yaw = sinf(yaw_rad);
        fwd_z = view.cos_yaw = cosf(yaw_rad);
        view.sin_pitch = sinf(pitch_rad);
        view.cos_pitch = cosf(pitch_rad);
        view.zoom = scene->camera_zoom > 0 ? fx32_to_float(scene->camera_zoom)
                                           : 1.0f;
        for (i = 0; i < 3; i++) {
            view.pos[i] = (float)cam_pos[i] / 128.0f;
        }
    }

    g_cull_outside = view.zoom > 1.0f;
    g_view = view;
    shadows_set();

    /* Looking steeply down (top-down camera, D-TOP-1) the backdrop is
     * all ground colour, and the huge ground quad would project to
     * coordinates the library overflows on: it is not drawn then. */
    steep = view.sin_pitch < -0.7f; /* more than 44 degrees down */
    g_models[VRX_MODEL_GROUND].config.visible =
        scene->draw_ground && !steep ? 1 : 0;

    /* Track mesh (S3b-3, D-S3-18): rebuilt while requested; the ground
     * drops below the road surface whenever the track is visible so the
     * coplanar y = 0 pair cannot z-fight (D-S3-18). */
    track_on = scene->draw_track && vrx_render_track_build();
    g_models[VRX_MODEL_TRACK].config.visible = track_on ? 1 : 0;
    g_models[VRX_MODEL_MARKS].config.visible =
        track_on && vrx_render_marks_build();

    g_start_line = scene->draw_scenery;
    g_models[VRX_MODEL_SCENERY].config.visible =
        scene->draw_scenery && vrx_render_scenery_build();

    t1 = now_us_or_zero();

    /* --- Stage: cull (model-level visibility) ---
     * Conservative behind-camera test for the car (radius ~4 m); the
     * ground is huge and never culled. Per-triangle culling stays inside
     * S3L_drawScene (library-internal, not forkable in S3a scope). */
    {
        float dx_m = fx32_to_float(scene->car_position[0] - cam_pos[0]);
        float dz_m = fx32_to_float(scene->car_position[2] - cam_pos[2]);
        /* Forward is a unit vector in the XZ plane; conservative 4 m
         * car radius margin. Cull in floats: visibility is a coarse
         * decision, exact fixed-point precision is not needed. */
        /* Pitch counts (D-TOP-2): under a camera looking down, a car
         * behind it horizontally can still be in the picture. */
        float dy_m = fx32_to_float(scene->car_position[1] - cam_pos[1]);
        float dot_m = view.cos_pitch * (fwd_x * dx_m + fwd_z * dz_m) +
                      view.sin_pitch * dy_m;
        g_models[VRX_MODEL_CAR].config.visible =
            dot_m > -4.0f && !car_outside(&view, dx_m, dz_m, dot_m) ? 1 : 0;
        for (i = 0; i < VRX_RENDER_MAX_OPPONENTS; i++) {
            int on = 0;

            if (i < g_opp_count) {
                const vrx_render_scene *o = &g_opp_scene[i];
                float ahead;

                dx_m = fx32_to_float(o->car_position[0] - cam_pos[0]);
                dz_m = fx32_to_float(o->car_position[2] - cam_pos[2]);
                dy_m = fx32_to_float(o->car_position[1] - cam_pos[1]);
                ahead = view.cos_pitch * (fwd_x * dx_m + fwd_z * dz_m) +
                        view.sin_pitch * dy_m;
                on = ahead > -4.0f && !car_outside(&view, dx_m, dz_m, ahead);
            }
            g_models[VRX_MODEL_OPPONENT + i].config.visible = on;
        }
    }

    t2 = now_us_or_zero();

    /* --- Stage: rasterize (small3dlib fuses transform/project/visibility
     * /rasterize inside S3L_drawScene; see file header) --- */
    {
        /* g_models is the persistent model array (VRX_MODEL_*);
         * the scene references it directly. */
        S3L_sceneInit(g_models, VRX_MODEL_COUNT, &s3l_scene);
        s3l_scene.camera.focalLength = S3L_F;

        /* World -> view (D-S3-49); the library camera stays identity. The
         * track and scenery meshes are rebuilt every frame, so they are
         * transformed in place. */
        /* Opponents first: they share the body-space mesh, whose wheels
         * are rebuilt per car; the player's go back last. */
        for (i = 0; i < g_opp_count; i++) {
            S3L_Model3D *m = &g_models[VRX_MODEL_OPPONENT + i];

            if (m->config.visible) {
                const vrx_render_scene *o = &g_opp_scene[i];

                vrx_car_load(o->car_model, m, g_opp_view[i]);
                vrx_car_spin_build(o, g_opp_spin[i], &g_opp_tick[i]);
                view_car(&view, o, g_opp_view[i], m->vertexCount);
                vrx_car_colors(o, (vrx_color)(VRX_COLOR_OPPONENT + i),
                               g_car_rgb[1 + i], g_car_glow[1 + i]);
            }
        }
        /* The player's car last: its wheels (D-S3-28) are integrated here
         * every frame, visible or not. */
        vrx_car_load(scene->car_model, &g_models[VRX_MODEL_CAR], g_car_view);
        vrx_car_dynamic_build(scene);
        view_car(&view, scene, g_car_view,
                 g_models[VRX_MODEL_CAR].vertexCount);
        vrx_car_colors(scene, VRX_COLOR_CAR, g_car_rgb[0], g_car_glow[0]);
        view_mesh(&view, g_ground_verts, g_ground_view, 4,
                  track_on ? -VRX_GROUND_DROP_UNITS : 0);
        if (track_on) {
            view_mesh(&view, g_track_verts, g_track_verts,
                      vrx_track_get()->header.segment_count * 2, 0);
            if (vrx_track_has_relief() || steep || g_cull_outside) {
                vrx_render_track_cull();
            }
        }
        if (g_models[VRX_MODEL_MARKS].config.visible) {
            view_mesh(&view, g_mark_verts, g_mark_verts,
                      g_models[VRX_MODEL_MARKS].vertexCount, 0);
            vrx_render_marks_cull();
        }
        if (scene->draw_scenery) {
            vrx_render_backdrop(framebuffer_rgb, &view, scene->draw_ground);
            if (g_models[VRX_MODEL_SCENERY].config.visible) {
                view_mesh(&view, g_scn_verts, g_scn_verts,
                          g_models[VRX_MODEL_SCENERY].vertexCount, 0);
                vrx_render_scenery_cull();
                vrx_render_props_add(&view, cam_pos, steep);
            }
        }

        /* The ground plane first, on its own, then the rest over it with
         * the depth buffer cleared (D-CAM-2): it is the lowest surface, as
         * the Saturn's VDP2 ground, and with depth per pixel this huge
         * clipped quad would streak through the road far ahead. */
        {
            int8_t visible[VRX_MODEL_COUNT];

            for (i = 0; i < VRX_MODEL_COUNT; i++) {
                visible[i] = g_models[i].config.visible;
                g_models[i].config.visible = i == VRX_MODEL_GROUND &&
                                             visible[i];
            }
            if (vrx_night_on) {
                memset(g_night_depth, 0, sizeof g_night_depth);
            }
            g_plane.model = -1;
            S3L_newFrame();
            S3L_drawScene(s3l_scene);
            if (g_shadow_seen && scene->draw_ground) {
                shadows_on_ground(track_on ? -VRX_GROUND_DROP_UNITS / 512.0f
                                           : 0.0f);
            }
            for (i = 0; i < VRX_MODEL_COUNT; i++) {
                g_models[i].config.visible =
                    i != VRX_MODEL_GROUND && visible[i];
            }
            S3L_newFrame();
            S3L_drawScene(s3l_scene);
            g_models[VRX_MODEL_GROUND].config.visible =
                visible[VRX_MODEL_GROUND];
        }
        if (vrx_night_on) {
            vrx_night_camera c;

            for (i = 0; i < 3; i++) {
                c.pos[i] = view.pos[i] / 512.0f;
            }
            c.sin_yaw = view.sin_yaw;
            c.cos_yaw = view.cos_yaw;
            c.sin_pitch = view.sin_pitch;
            c.cos_pitch = view.cos_pitch;
            c.zoom = view.zoom;
            c.ground = track_on ? -VRX_GROUND_DROP_UNITS / 512.0f : 0.0f;
            vrx_night_pixels(framebuffer_rgb, g_night_depth,
                             VRX_RENDER_WIDTH, VRX_RENDER_HEIGHT, &c);
        }
        ghost_draw(&view, cam_pos, s3l_scene);
    }

    t3 = now_us_or_zero();

    /* --- Stage: present (core: framebuffer already written; the host
     * blits/scales it - nothing extra to do here) --- */
    t4 = now_us_or_zero();

    if (timings != NULL) {
        timings->collect_us = (uint32_t)(t1 - t0);
        timings->cull_us = (uint32_t)(t2 - t1);
        timings->rasterize_us = (uint32_t)(t3 - t2);
        timings->present_us = (uint32_t)(t4 - t3);
    }
}