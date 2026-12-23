#ifndef VRX_GRAPHICS_VRX_CAR_MODELS_H
#define VRX_GRAPHICS_VRX_CAR_MODELS_H

/* Low-poly car models (owner task 2026-12-20), shared by every backend: the
 * Saturn's quads (vrx_object_quads.c) and the PC renderer (vrx_render.c).
 * Visual only: the three saloons share the physics car, so their wheels
 * stay at the physics mounts (vrx_phys_wheel_mount_body) and every race
 * result is unchanged. The buggy (buggy-4) has its own wheels and ride
 * height (vrx_car_model_wheel, cg_height).
 *
 * Body space as the scene's car: origin at the centre of mass, +X right,
 * +Y up, +Z forward; the ground is VRX_PHYS_CG_HEIGHT (0.45 m) below.
 *
 * A model is a few convex parts, so the faces of one part that face the
 * camera never overlap, and flat planes between the parts give the drawing
 * order without sorting:
 *   - the lower body (|x| <= LOWER_HALF_WIDTH) and the wheels, which stand
 *     partly inside it, all below fender_y;
 *   - the upper body, full width, between fender_y and belt_y;
 *   - one or two top parts above belt_y (cabin; or windshield and roll bar,
 *     split by the plane z = top_split_z).
 * Decals (lights, grille, cockpit) lie on one face of a part, drawn right
 * after it, 2 cm out (the PC depth buffer needs that much).
 *
 * The saloons are finer meshes (D-CAR-9/10, vrx_car_mesh.h) by the same rules,
 * with two door mirrors above the belt, outside the planes
 * x = +-VRX_CAR_MIRROR_PLANE. */

#include <stdint.h>

#include "graphics/vrx_palette.h"
#include "math/fx32.h"
#include "math/fx_vec3.h"

typedef enum vrx_car_model_id {
    VRX_CAR_BMW_323CI = 0, /* default: a zero-filled scene draws it */
    VRX_CAR_FORD_FOCUS,
    VRX_CAR_MAZDA_MX5,
    VRX_CAR_BUGGY, /* dune buggy (buggy-4, D-BUG-20); not in the menus yet */
    VRX_CAR_MODEL_COUNT
} vrx_car_model_id;

/* The saloons, ids 0..2: what the menus, the Saturn's pad Y, the PC's key M
 * and the opponents' choice cycle through (the buggy is picked elsewhere). */
#define VRX_CAR_SALOON_COUNT 3

/* How a model's parts are ordered for the Saturn (no depth buffer). */
enum {
    VRX_CAR_LAYOUT_SALOON = 0, /* lower, upper, one or two top parts */
    VRX_CAR_LAYOUT_BUGGY = 1   /* the VRX_CAR_BUGGY_* parts below */
};

/* Parts of the buggy layout. The tub, the top and the bumper are symmetric;
 * each fender stands over one wheel, outside the tub's sides. Planes give
 * the order with no sorting: x = +-side_x (the tub's sides) between the
 * tub (and the top over it) and the wheels and fenders; y = belt_y between
 * the tub and the top; z = bumper_z between the bumper and everything
 * else; z = axle_z between the front and the rear wheels and fenders; the
 * bottom of each fender (its profile point 0) between it and its wheel. */
enum {
    VRX_CAR_BUGGY_TUB = 0,
    VRX_CAR_BUGGY_TOP = 1,
    VRX_CAR_BUGGY_BUMPER = 2,
    VRX_CAR_BUGGY_FENDER = 3 /* + wheel: front left, front right, rear
                              * left, rear right */
};

/* What colour a face takes. */
typedef enum vrx_car_role {
    VRX_CAR_ROLE_BODY = 0, /* the car's own colour */
    VRX_CAR_ROLE_GLASS,
    VRX_CAR_ROLE_TRIM,
    VRX_CAR_ROLE_TAIL,
    VRX_CAR_ROLE_HEAD,
    /* Never seen: covered by the part above (the top of the lower body, the
     * bottoms of the top parts). Kept so face numbers follow the profile,
     * never drawn. */
    VRX_CAR_ROLE_HIDDEN = 255
} vrx_car_role;

enum {
    VRX_CAR_PART_LOWER = 0,
    VRX_CAR_PART_UPPER = 1,
    VRX_CAR_PART_TOP = 2, /* first top part: the one with z < top_split_z */
    VRX_CAR_MAX_PARTS = 8,
    VRX_CAR_MAX_PART_VERTS = 32, /* at most 32: a bit each in add_part */
    VRX_CAR_MAX_PART_FACES = 28,
    VRX_CAR_MAX_DECALS = 16
};

/* Lower body half width limit (D-CAR-8, owner): the body side, as wide as
 * the upper body. The wheels (0.65-0.85 m out) stand 5 cm out of it; the
 * Saturn draws the wheels on the camera's side cut at this plane. */
#define VRX_CAR_LOWER_HALF_WIDTH ((fx32)(80 * 65536 / 100))

/* Between the cabin and a door mirror. */
#define VRX_CAR_MIRROR_PLANE ((fx32)(75 * 65536 / 100))

typedef struct vrx_car_face {
    uint8_t v[4];  /* part vertices, in order round the face; a triangle
                    * repeats its last corner */
    uint8_t role;  /* vrx_car_role */
    uint8_t decal_first, decal_count; /* decals lying on this face */
    fx_vec3 n;     /* outward unit normal */
    fx32 d;        /* n . (any corner): the camera sees the face when
                    * n . eye > d */
} vrx_car_face;

typedef struct vrx_car_part {
    uint8_t vert_count, face_count;
    const fx_vec3 *vert;
    const vrx_car_face *face;
} vrx_car_part;

typedef struct vrx_car_decal {
    uint8_t part, face, role;
    fx_vec3 p[4]; /* corners, already 1 cm out of the face */
} vrx_car_decal;

typedef struct vrx_car_model {
    const char *name;
    uint8_t layout;     /* VRX_CAR_LAYOUT_* */
    uint8_t part_count; /* saloon: 3 or 4, and the mirrors; buggy: 7 */
    uint8_t mirror_part; /* the left door mirror, the right one follows it;
                          * 0 = none */
    uint8_t decal_count;
    fx32 fender_y;      /* top of the lower body and wheels, bottom of the
                         * upper body */
    fx32 belt_y;        /* top of the upper body, bottom of the top parts */
    fx32 top_split_z;   /* between the two top parts (if there are two) */
    fx32 side_x, bumper_z, axle_z; /* buggy planes (see above) */
    fx32 cg_height;     /* centre of mass above the ground at static ride */
    vrx_car_part part[VRX_CAR_MAX_PARTS];
    vrx_car_decal decal[VRX_CAR_MAX_DECALS]; /* sorted by part and face */
} vrx_car_model;

/* The model; an id out of range gives the default. Built on first use. */
const vrx_car_model *vrx_car_model_get(int id);

/* Where wheel `wheel` (0 front left, 1 front right, 2 rear left, 3 rear
 * right) of model `id` is drawn: the one place for the renderers' per-model
 * wheel and suspension numbers. The saloons get the physics car's
 * (vrx_phys_wheel_mount_body, VRX_PHYS_SUS_MIN/MAX, radius 0.30 m, half
 * width 0.10 m). The wheel centre is drawn at mount.y - (length - radius),
 * the scene's suspension length clamped to [sus_min, sus_max]. */
typedef struct vrx_car_wheel_geom {
    fx_vec3 mount;      /* body space: where the strut hangs */
    fx32 radius, half_width;
    fx32 sus_static;    /* length at static ride height */
    fx32 sus_min, sus_max;
} vrx_car_wheel_geom;

void vrx_car_model_wheel(int id, int wheel, vrx_car_wheel_geom *out);

/* Name shown in the game (owner 2026-12-20, D-MENU-2): "Autobahn 3"
 * (BMW 323Ci), "Henry F" (Ford Focus), "Bird Roadster" (Mazda MX-5);
 * "Buggy" (dune buggy, buggy-4). */
const char *vrx_car_model_name(int id);

/* Direction toward the light in the world, unit length (from above, behind
 * and left of a car driving along +Z). */
extern const fx_vec3 vrx_light_dir;

/* Shade level of a face whose unit normal makes cosine `n_dot_l` with the
 * light: 0 facing it, VRX_SHADE_LEVELS - 1 facing away or edge-on. */
unsigned vrx_shade_level(fx32 n_dot_l);

/* Palette entry of a role, body_color for the body. */
vrx_color vrx_car_role_color(int role, vrx_color body_color);

/* 1 = this role glows: a tail light while braking. It is drawn in
 * VRX_COLOR_BRAKE_LIGHT, never shaded (D-BRK-1). */
int vrx_car_role_lit(int role, int braking);

#endif /* VRX_GRAPHICS_VRX_CAR_MODELS_H */
