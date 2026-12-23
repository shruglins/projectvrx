#ifndef VRX_GRAPHICS_VRX_CAR_MESH_H
#define VRX_GRAPHICS_VRX_CAR_MESH_H

/* A car body as a ready mesh (D-CAR-9), for models with more detail than the
 * pushed-out side profiles of vrx_car_models.c. The parts keep the rules of
 * vrx_car_models.h (convex, split by planes); vrx_car_models.c turns the mesh
 * into a vrx_car_model. */

#include <stdint.h>

#include "graphics/vrx_car_models.h"

typedef struct vrx_car_mesh_part {
    uint8_t vert_count, face_count;
} vrx_car_mesh_part;

typedef struct vrx_car_mesh_decal {
    uint8_t part, face, role;
    int16_t p[4][3]; /* 0.1 mm, already 2 cm out of the face */
} vrx_car_mesh_decal;

typedef struct vrx_car_mesh_def {
    uint8_t part_count, decal_count;
    const vrx_car_mesh_part *part;
    const int16_t (*vert)[3]; /* all parts one after the other, 0.1 mm */
    const uint8_t (*face)[5]; /* the same: four corners, vrx_car_role */
    const vrx_car_mesh_decal *decal; /* sorted by part and face */
} vrx_car_mesh_def;

/* tools/gen_saloons.py */
extern const vrx_car_mesh_def vrx_car_mesh_autobahn;
extern const vrx_car_mesh_def vrx_car_mesh_henry;
extern const vrx_car_mesh_def vrx_car_mesh_bird;

#endif /* VRX_GRAPHICS_VRX_CAR_MESH_H */
