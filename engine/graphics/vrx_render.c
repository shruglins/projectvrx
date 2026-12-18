/* Portable render core (S3a, D-S3-1..3, D-S3-6): small3dlib framebuffer
 * path. No SDL, no heap, no I/O - headless-testable (suite 10) and the
 * reuse base for the Saturn backend (spec principle 2).
 *
 * small3dlib is a single-TU library: this file is the ONLY place that
 * includes small3dlib.h. Config macros and the pixel function must be
 * defined BEFORE the include (see the library header docs).
 *
 * Angle conventions verified empirically on 2026-12-16 (throwaway sign
 * probe; findings in CURRENT_STATE "Key facts learned"): small3dlib
 * +rotation.y turns the nose toward -X (opposite of the engine's
 * +yaw = right), while +rotation.x (nose up) and +rotation.z (right
 * side down) match the engine. The yaw mapping below sign-flips to
 * compensate. S3L_lookAt points the camera AT the target (verified;
 * small residual off-center offset ~2% of screen width, fine for S3a).
 */

#include "graphics/vrx_render.h"

#include "world/vrx_track.h"
#include "world/vrx_track_mesh.h"

/* --- small3dlib configuration (must precede the include) --- */
#define S3L_RESOLUTION_X VRX_RENDER_WIDTH
#define S3L_RESOLUTION_Y VRX_RENDER_HEIGHT
#define S3L_Z_BUFFER 1
#define S3L_FLAT 1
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

/* Anti-z-fight constants (D-S3-18): the ground quad sits at y = 0 and
 * the road surface is at y ~= 0. The road renders this far ABOVE its
 * true geometry and the ground renders this far BELOW y = 0 whenever
 * the track is visible - 0.25 m relative separation keeps the integer
 * z-buffer resolvable at gameplay distances. Render-core-only: the mesh
 * builder (D-S3-17) emits true geometry. */
#define VRX_TRACK_LIFT_UNITS 64   /* +0.125 m road lift */
#define VRX_GROUND_DROP_UNITS 64  /* -0.125 m ground drop when track on */

/* Follow camera constants (meters). S3a tuning only. */
#define VRX_CAM_FOLLOW_DIST 8.0f
#define VRX_CAM_FOLLOW_HEIGHT 3.0f

/* Car placeholder mesh: body box + raised nose box. The nose offset
 * toward +Z makes the yaw sign visible in renders and in the suite-10
 * test. Dimensions in meters -> library units at mesh-build time.
 * Winding follows the proven probe cube (backface culling default). */
#define VRX_CAR_VERT_COUNT 16
#define VRX_CAR_TRI_COUNT 24

static S3L_Unit g_car_verts[VRX_CAR_VERT_COUNT * 3];
static const S3L_Index g_car_tris[VRX_CAR_TRI_COUNT * 3] = {
    /* body box (verts 0-7) */
    0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 4, 7, 0, 7, 3,
    1, 2, 6, 1, 6, 5, 3, 7, 6, 3, 6, 2, 0, 1, 5, 0, 5, 4,
    /* nose box (verts 8-15), same winding mirrored by +8 */
    8, 10, 9, 8, 11, 10, 12, 13, 14, 12, 14, 15, 8, 12, 15, 8, 15, 11,
    9, 10, 14, 9, 14, 13, 11, 15, 14, 11, 14, 10, 8, 9, 13, 8, 13, 12
};
static S3L_Model3D g_models[3];

/* Ground: one large quad at y=0 (S3a), culling disabled (probe finding:
 * the winding is not guaranteed CCW under the follow camera). */
static S3L_Unit g_ground_verts[4 * 3];
static const S3L_Index g_ground_tris[6] = {0, 1, 2, 0, 2, 3};

/* Track road mesh scratch (S3b-3, D-S3-18): max-sized for the 4096
 * segment cap - 8192 vertices (left/right edges, fx32 -> S3L units) +
 * 8192 triangle indices. Static, no heap; rebuilt in the collect stage
 * while the track is visible (the track is immutable after init; the
 * rebuild avoids stale caches across test re-inits at negligible cost). */
static fx32 g_track_mesh_fx[VRX_TRACK_MAX_SEGMENTS * 2 * 3];
static S3L_Unit g_track_verts[VRX_TRACK_MAX_SEGMENTS * 2 * 3];
static uint16_t g_track_tris[VRX_TRACK_MAX_SEGMENTS * 2 * 3];

/* Framebuffer target for the current frame (set in vrx_render_frame). */
static uint8_t *g_fb;

static vrx_render_clock_fn g_clock;

/* meters (fx32 Q16.16) -> library units (1 m = S3L_F = 512 units) */
static S3L_Unit m_to_u(fx32 meters)
{
    return (S3L_Unit)(meters >> 7);
}

/* turn units -> library angle units (full circle 65536 -> 512) */
static S3L_Unit turn_to_s3l(fx_turn t)
{
    return (S3L_Unit)(t >> 7);
}

/* Yaw is sign-flipped: small3dlib +rotation.y = nose toward -X, engine
 * +yaw = nose toward +X (verified empirically, see file header). */
static S3L_Unit turn_to_s3l_yaw(fx_turn t)
{
    return (S3L_Unit)(-(int32_t)t >> 7);
}

/* Fill g_car_verts with two axis-aligned boxes (body + nose). Box
 * corners in library units (m * 512); vertex order matches the winding
 * table g_car_tris (proven probe cube order). */
static void vrx_box(S3L_Unit *v, int base,
                    S3L_Unit x0, S3L_Unit x1,
                    S3L_Unit y0, S3L_Unit y1,
                    S3L_Unit z0, S3L_Unit z1)
{
    static const int sgn[8][3] = {
        {-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1},
        {-1, -1, 1}, {1, -1, 1}, {1, 1, 1}, {-1, 1, 1}
    };
    for (int i = 0; i < 8; i++) {
        S3L_Unit *p = &v[(base + i) * 3];
        p[0] = sgn[i][0] < 0 ? x0 : x1;
        p[1] = sgn[i][1] < 0 ? y0 : y1;
        p[2] = sgn[i][2] < 0 ? z0 : z1;
    }
}

static void vrx_car_mesh_build(void)
{
    /* Body: x +-0.9 m, y 0..0.75 m, z +-2.0 m (sits on the ground). */
    vrx_box(g_car_verts, 0, -461, 461, 0, 384, -1024, 1024);
    /* Nose: x +-0.4 m, y 0.75..1.05 m (raised), z 2.0..2.8 m (in front).
     * The +Z offset makes the yaw sign visible in renders and tests. */
    vrx_box(g_car_verts, 8, -205, 205, 384, 538, 1024, 1434);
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

static void vrx_render_pixel(S3L_PixelInfo *p)
{
    /* Defensive: the library clips to the viewport, but a bad index or
     * coordinate must never write out of bounds of the framebuffer. */
    if (p->x < 0 || p->x >= VRX_RENDER_WIDTH ||
        p->y < 0 || p->y >= VRX_RENDER_HEIGHT)
        return;

    /* Flat shading by model index (spec section 10 baseline): car = red,
     * ground = green, track = per-segment surface palette (D-S3-18). */
    size_t off = ((size_t)p->y * VRX_RENDER_WIDTH + p->x) * VRX_RENDER_BYTES_PER_PIXEL;
    uint8_t r = 0, g = 0, b = 0;
    switch ((int)p->modelIndex) {
    case VRX_MODEL_CAR:
        r = 200;
        break;
    case VRX_MODEL_GROUND:
        g = 90;
        break;
    case VRX_MODEL_TRACK: {
        /* triangleIndex -> segment (two triangles per quad) -> surface
         * -> flat palette. Palette entries stay outside the suite-10
         * car-red / ground-green detection bands. */
        static const uint8_t pal[VRX_SURFACE_COUNT][3] = {
            { 90,  90,  90 }, /* dry asphalt */
            { 55,  55,  62 }, /* wet asphalt */
            { 70, 120,  55 }, /* grass */
            {140, 115,  70 }, /* gravel */
            {190,  70,  60 }  /* kerbs */
        };
        const vrx_track *trk = vrx_track_get();
        uint16_t seg = (uint16_t)(p->triangleIndex >> 1);
        if (trk != NULL && seg < trk->header.segment_count) {
            uint16_t surf = vrx_track_segments()[seg].surface_type;
            if (surf < VRX_SURFACE_COUNT) {
                r = pal[surf][0]; g = pal[surf][1]; b = pal[surf][2];
            }
        }
        if (r == 0 && g == 0 && b == 0) { /* defensive fallback */
            r = 90; g = 90; b = 90;
        }
        break;
    }
    default:
        break;
    }
    g_fb[off + 0] = r;
    g_fb[off + 1] = g;
    g_fb[off + 2] = b;
}

void vrx_render_init(vrx_render_clock_fn now_ms)
{
    g_clock = now_ms;
    g_fb = NULL;

    vrx_car_mesh_build();
    vrx_ground_mesh_build();

    /* NOTE: S3L_model3DInit counts are VERTEX and TRIANGLE counts (the
     * library multiplies by 3 internally); passing component counts made
     * it read far past the index arrays -> OOB vertex refs -> SIGSEGV. */
    S3L_model3DInit(g_car_verts, VRX_CAR_VERT_COUNT, g_car_tris,
                    VRX_CAR_TRI_COUNT, &g_models[VRX_MODEL_CAR]);
    S3L_model3DInit(g_ground_verts, 4, g_ground_tris, 2, &g_models[VRX_MODEL_GROUND]);
    /* Ground: no backface culling (probe finding). Car: library default
     * (CCW culled) - the probe cube rendered solid with it. */
    g_models[VRX_MODEL_GROUND].config.backfaceCulling = 0;
    /* Track model (S3b-3): invisible until the first successful mesh
     * build (collect stage); no backface culling - the road is seen
     * from both sides like the ground (D-S3-18). */
    g_models[VRX_MODEL_TRACK].config.backfaceCulling = 0;
    g_models[VRX_MODEL_TRACK].config.visible = 0;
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

static uint64_t now_ms_or_zero(void)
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
    }

    /* D-S3-10: model3DInit takes VERTEX and TRIANGLE counts (the library
     * multiplies by 3 internally), never component counts. */
    S3L_model3DInit(g_track_verts, (S3L_Index)(vc / 3), g_track_tris,
                    (S3L_Index)(n * 2), &g_models[VRX_MODEL_TRACK]);
    g_models[VRX_MODEL_TRACK].config.backfaceCulling = 0;
    return 1;
}

void vrx_render_frame(const vrx_render_scene *scene,
                      uint8_t *framebuffer_rgb,
                      vrx_render_timings *timings)
{
    uint64_t t0, t1, t2, t3, t4;
    S3L_Scene s3l_scene;

    t0 = now_ms_or_zero();

    /* --- Stage: collect (scene input -> render models + camera) --- */
    g_fb = framebuffer_rgb;
    memset(framebuffer_rgb, 0,
           (size_t)VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT * VRX_RENDER_BYTES_PER_PIXEL);

    /* Car: world transform read from sim state (READ-only; the renderer
     * never writes sim state). */
    {
        S3L_Transform3D *t = &g_models[VRX_MODEL_CAR].transform;
        t->translation.x = m_to_u(scene->car_position[0]);
        t->translation.y = m_to_u(scene->car_position[1]);
        t->translation.z = m_to_u(scene->car_position[2]);
        t->rotation.x = turn_to_s3l(scene->car_pitch);   /* nose up */
        t->rotation.y = turn_to_s3l_yaw(scene->car_yaw); /* sign-flipped */
        t->rotation.z = turn_to_s3l(scene->car_roll);    /* right side down */
    }

    /* Camera position + forward vector (needed by cull and rasterize).
     * Engine convention: +yaw turns the nose toward +X. */
    fx32 cam_pos[3];
    float fwd_x, fwd_z;
    if (scene->camera_follow) {
        float yaw_rad = (float)scene->car_yaw * (2.0f * 3.14159265358979f / 65536.0f);
        fwd_x = sinf(yaw_rad);
        fwd_z = cosf(yaw_rad);
        cam_pos[0] = scene->car_position[0] - (fx32)(fwd_x * VRX_CAM_FOLLOW_DIST * 65536.0f);
        cam_pos[1] = scene->car_position[1] + (fx32)(VRX_CAM_FOLLOW_HEIGHT * 65536.0f);
        cam_pos[2] = scene->car_position[2] - (fx32)(fwd_z * VRX_CAM_FOLLOW_DIST * 65536.0f);
    } else {
        float yaw_rad = (float)scene->camera_yaw * (2.0f * 3.14159265358979f / 65536.0f);
        fwd_x = sinf(yaw_rad);
        fwd_z = cosf(yaw_rad);
        cam_pos[0] = scene->camera_position[0];
        cam_pos[1] = scene->camera_position[1];
        cam_pos[2] = scene->camera_position[2];
    }

    g_models[VRX_MODEL_GROUND].config.visible = scene->draw_ground ? 1 : 0;

    /* Track mesh (S3b-3, D-S3-18): rebuilt while requested; the ground
     * drops below the road surface whenever the track is visible so the
     * coplanar y = 0 pair cannot z-fight (D-S3-18). */
    {
        int track_on = scene->draw_track && vrx_render_track_build();
        g_models[VRX_MODEL_TRACK].config.visible = track_on ? 1 : 0;
        g_models[VRX_MODEL_GROUND].transform.translation.y =
            track_on ? -VRX_GROUND_DROP_UNITS : 0;
    }

    t1 = now_ms_or_zero();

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
        float dot_m = fwd_x * dx_m + fwd_z * dz_m;
        g_models[VRX_MODEL_CAR].config.visible = (dot_m > -4.0f) ? 1 : 0;
    }

    t2 = now_ms_or_zero();

    /* --- Stage: rasterize (small3dlib fuses transform/project/visibility
     * /rasterize inside S3L_drawScene; see file header) --- */
    {
        /* g_models is the persistent model array (car + ground + track);
         * the scene references it directly. */
        S3L_sceneInit(g_models, 3, &s3l_scene);
        s3l_scene.camera.focalLength = S3L_F;

        s3l_scene.camera.transform.translation.x = m_to_u(cam_pos[0]);
        s3l_scene.camera.transform.translation.y = m_to_u(cam_pos[1]);
        s3l_scene.camera.transform.translation.z = m_to_u(cam_pos[2]);

        if (scene->camera_follow) {
            /* Point the camera at the car (library convention; verified
             * empirically - see file header). */
            S3L_Vec4 target;
            target.x = m_to_u(scene->car_position[0]);
            target.y = m_to_u(scene->car_position[1]);
            target.z = m_to_u(scene->car_position[2]);
            target.w = 0;
            S3L_lookAt(target, &s3l_scene.camera.transform);
        } else {
            s3l_scene.camera.transform.rotation.x = turn_to_s3l(scene->camera_pitch);
            s3l_scene.camera.transform.rotation.y = turn_to_s3l_yaw(scene->camera_yaw);
            s3l_scene.camera.transform.rotation.z = 0;
        }

        S3L_newFrame();
        S3L_drawScene(s3l_scene);
    }

    t3 = now_ms_or_zero();

    /* --- Stage: present (core: framebuffer already written; the host
     * blits/scales it - nothing extra to do here) --- */
    t4 = now_ms_or_zero();

    if (timings != NULL) {
        timings->collect_ms = (uint32_t)(t1 - t0);
        timings->cull_ms = (uint32_t)(t2 - t1);
        timings->rasterize_ms = (uint32_t)(t3 - t2);
        timings->present_ms = (uint32_t)(t4 - t3);
    }
}