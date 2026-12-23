/* Writes what tools/gen_props.py needs to know about a circuit: road edges,
 * barrier posts and trees as the engine places them, as JSON on stdout.
 * Not part of the build. On Linux or WSL, from the repo root:
 *   gcc -std=c99 -O2 -DVRX_NO_PROPS -Iengine tools/track_geom.c
 *       engine/world/[!p]*.c engine/math/*.c engine/physics/vrx_car_params.c
 *       -o track_geom
 * VRX_NO_PROPS leaves the large scenery out: it is made from this. */
#include <stdio.h>
#include <stdlib.h>

#include "world/vrx_circuits.h"
#include "world/vrx_scenery.h"
#include "world/vrx_track.h"
#include "world/vrx_track_mesh.h"

static fx32 g_edges[VRX_TRACK_MAX_SEGMENTS * 2 * 3];

static double m(fx32 v)
{
    return (double)fx32_to_float(v);
}

int main(int argc, char **argv)
{
    const vrx_track_segment *s;
    const vrx_scenery *scn;
    int n, i, k, side;

    if (argc < 2 || (n = vrx_circuit_load(atoi(argv[1]))) == 0) {
        fprintf(stderr, "usage: track_geom <circuit id>\n");
        return 1;
    }
    s = vrx_track_segments();
    scn = vrx_scenery_get();
    vrx_track_mesh_build(s, (uint16_t)n, g_edges);
    printf("{\"seg\":[");
    for (i = 0; i < n; i++) {
        printf("%s[", i ? "," : "");
        for (k = 0; k < 6; k++) {
            printf("%.2f,", m(g_edges[i * 6 + k]));
        }
        printf("%.2f]", m(s[i].barrier));
    }
    printf("],\"post\":[");
    for (side = 0; side < 2; side++) {
        printf("%s[", side ? "," : "");
        for (i = 0; i < scn->post_count; i++) {
            printf("%s[%.2f,%.2f,%.2f,%d]", i ? "," : "",
                   m(scn->post[side][i].x), m(scn->post[side][i].y),
                   m(scn->post[side][i].z), scn->post_ok[side][i]);
        }
        printf("]");
    }
    printf("],\"tree\":[");
    for (i = 0; i < scn->tree_count; i++) {
        printf("%s[%.2f,%.2f]", i ? "," : "", m(scn->tree[i].x),
               m(scn->tree[i].z));
    }
    printf("]}\n");
    return 0;
}
