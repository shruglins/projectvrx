#ifndef VRX_WORLD_VRX_TRACK_MESH_H
#define VRX_WORLD_VRX_TRACK_MESH_H

/* Road-mesh builder (S3b-3; D-S3-17).
 *
 * Pure geometry over the runtime track segments (docs/track_format.md
 * section 5 edge computation): one quad per segment, closed loop, with
 * banking applied. fx32-only, no small3dlib types, no heap - headless-
 * testable and the same data the renderer, physics queries and future
 * AI read, so visuals and collision cannot disagree (format section 8).
 *
 * Vertex layout (fx32, metres): TWO vertices per segment -
 *   vertex 2i   = LEFT edge of segment i
 *   vertex 2i+1 = RIGHT edge of segment i
 * i.e. six fx32 per segment (x, y, z, x, y, z), 2 * count total. The
 * loop is closed WITHOUT a duplicated wrap vertex: quad N-1 connects
 * back to vertex 0.
 *
 * Triangle index formula (uint16 indices; used by the render core and
 * the mesh test): for each segment i with j = (i + 1) % count, the quad
 * is two triangles
 *   (2i, 2i+1, 2j+1) and (2i, 2j+1, 2j)
 * Max counts: 2 * VRX_TRACK_MAX_SEGMENTS = 8192 vertices, max index
 * 8191 - both fit uint16 (S3L_Index), so a whole track is ONE model
 * with no chunking (D-S3-17).
 *
 * Output is TRUE geometry: no render lift, no colours (D-S3-18 keeps
 * the anti-z-fight lift and the surface palette in the render core).
 */

#include <stdint.h>

#include "math/fx32.h"
#include "world/vrx_track.h"

/* Build the closed-loop road mesh for segs[0 .. count-1] into
 * verts_out (needs 2 * count * 3 fx32). Returns the vertex count
 * (2 * count) on success; 0 on rejection:
 *   - segs or verts_out NULL;
 *   - count == 0 or count > VRX_TRACK_MAX_SEGMENTS;
 *   - any segment width <= 0;
 *   - any tangent degenerate (zero length) or saturated (the length
 *     check runs in fx32; a saturated squared length means an unusable
 *     derivative - the sampler's normalize guard keeps real tracks far
 *     below this). */
uint16_t vrx_track_mesh_build(const vrx_track_segment *segs,
                              uint16_t count, fx32 *verts_out);

#endif /* VRX_WORLD_VRX_TRACK_MESH_H */
