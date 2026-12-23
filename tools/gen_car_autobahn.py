#!/usr/bin/env python3
"""Detailed Autobahn 3 (D-CAR-9): writes the mesh the game draws.

    python tools/gen_car_autobahn.py          writes the C file
    python tools/gen_car_autobahn.py --json   prints it for tools/car_viewer

The car is described by a few planes and lines, in cm (x right, y up from the
centre of mass, z forward), so every part comes out convex with flat faces,
which the Saturn's drawing order needs. A big face may be cut into pieces of
different colours (wheel arches, windows and pillars): the pieces lie side by
side, so they hide nothing and cost no overdraw. Lights, plates and grilles
are decals, 2 cm out of their face.

The shape numbers are at the top of each part function. Length and width are
the owner's (D-CAR-8): z 193 to -238, x +-80.
"""
import json
import os
import sys

B, G, T, TL, HL, N = 0, 1, 2, 3, 4, 255
ROLE = {B: "B", G: "G", T: "T", TL: "TL", HL: "HL", N: "N"}
FENDER, BELT = 17, 41
HALF, FRONT, REAR = 80, 193, -238
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..",
                   "engine", "graphics", "vrx_car_mesh_autobahn.c")


def sub(a, b):
    return tuple(p - q for p, q in zip(a, b))


def dot(a, b):
    return sum(p * q for p, q in zip(a, b))


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2],
            a[0] * b[1] - a[1] * b[0])


def plane(a, b, c, inside=(0, 5, 0)):
    """Plane through three points: (unit normal away from inside, d)."""
    n = cross(sub(b, a), sub(c, a))
    size = dot(n, n) ** 0.5
    n = tuple(k / size for k in n)
    d = dot(n, a)
    return ((-n[0], -n[1], -n[2]), -d) if dot(n, inside) > d else (n, d)


def across(p, q, inside=(0, 5, 0)):
    """Plane through two (z, y) points, running straight across the car."""
    return plane((0, p[1], p[0]), (1, p[1], p[0]), (0, q[1], q[0]), inside)


def flip(pl):
    return (tuple(-k for k in pl[0]), -pl[1])


def mirror(pl):
    return ((-pl[0][0], pl[0][1], pl[0][2]), pl[1])


def clip(poly, pl):
    """The part of the polygon on the inner side of the plane."""
    out = []
    for i, a in enumerate(poly):
        b = poly[(i + 1) % len(poly)]
        da, db = dot(pl[0], a) - pl[1], dot(pl[0], b) - pl[1]
        if da <= 1e-7:
            out.append(a)
        if (da < -1e-7 and db > 1e-7) or (da > 1e-7 and db < -1e-7):
            t = da / (da - db)
            out.append(tuple(p + (q - p) * t for p, q in zip(a, b)))
    return out


def face_of(planes, i):
    """Face i of the solid inside all planes."""
    n, d = planes[i]
    k = min(range(3), key=lambda j: abs(n[j]))
    u = cross(n, tuple(1.0 if j == k else 0.0 for j in range(3)))
    v = cross(n, u)
    at = tuple(c * d for c in n)
    poly = [tuple(at[j] + 2000 * (s * u[j] + t * v[j]) for j in range(3))
            for s, t in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    for j, other in enumerate(planes):
        if j != i:
            poly = clip(poly, other)
    return poly


class Part:
    def __init__(self, name):
        self.name, self.vert, self.face = name, [], []

    def corner(self, p):
        q = tuple(int(round(c * 100)) for c in p)  # 0.1 mm
        for i, v in enumerate(self.vert):
            if max(abs(a - b) for a, b in zip(q, v)) <= 1:
                return i
        self.vert.append(q)
        return len(self.vert) - 1

    def add(self, poly, role):
        """A flat polygon as quads (a triangle repeats its last corner)."""
        ids = []
        for p in poly:
            i = self.corner(p)
            if i not in ids:
                ids.append(i)
        for k in range(1, len(ids) - 1, 2):
            last = ids[k + 2] if k + 2 < len(ids) else ids[k + 1]
            self.face.append((ids[0], ids[k], ids[k + 1], last, role))

    def solid(self, faces):
        """faces: (plane, role), or (plane, [(cut, role), ..., role]): the
        piece inside the first cut, then of the rest inside the second..."""
        planes = [f[0] for f in faces]
        for i, (_, role) in enumerate(faces):
            poly = face_of(planes, i)
            if not isinstance(role, list):
                self.add(poly, role)
                continue
            for cut, r in role[:-1]:
                self.add(clip(poly, cut), r)
                poly = clip(poly, flip(cut))
            self.add(poly, role[-1])


# Wheel arches: z of the lower corners (y = -32) and the upper ones (fender).
BOTTOM = -32
ARCH_FRONT = ((157, 146), (83, 94))
ARCH_REAR = ((-98, -109), (-172, -161))


def corners():
    """The slanted corners of the bumpers, from the arches to the ends."""
    front = plane((HALF, BOTTOM, ARCH_FRONT[0][0]),
                  (HALF, FENDER, ARCH_FRONT[0][1]), (68, BOTTOM, FRONT))
    rear = plane((HALF, BOTTOM, ARCH_REAR[1][0]),
                 (HALF, FENDER, ARCH_REAR[1][1]), (71, BOTTOM, REAR))
    return front, rear


def side():
    return ((1.0, 0.0, 0.0), float(HALF))


def ends():
    return ((0.0, 0.0, 1.0), float(FRONT)), ((0.0, 0.0, -1.0), float(-REAR))


def lower():
    p = Part("lower body")
    front, rear = ends()
    c_front, c_rear = corners()

    def cut(line):  # keeps the piece of a side ahead of a slanted line
        return across((line[0], BOTTOM), (line[1], FENDER), (0, 0, 500))

    pieces = [(cut(ARCH_FRONT[1]), T), (cut(ARCH_REAR[0]), B), T]
    p.solid([(front, B), (rear, B), (c_front, B), (mirror(c_front), B),
             (c_rear, B), (mirror(c_rear), B), (side(), pieces),
             (mirror(side()), pieces),
             (((0.0, 1.0, 0.0), float(FENDER)), N),
             (((0.0, -1.0, 0.0), float(-BOTTOM)), T)])
    return p


NOSE = ((193, 29), (184, 33), (75, 41))      # leading edge, bonnet
BOOT = ((-196, 41), (-238, 33))
SHOULDER = ((80, 29), (74, 41))              # (x, y): crease, belt


def upper():
    p = Part("upper body")
    front, rear = ends()
    c_front, c_rear = corners()
    crease = plane((SHOULDER[0][0], SHOULDER[0][1], 0),
                   (SHOULDER[0][0], SHOULDER[0][1], 1),
                   (SHOULDER[1][0], SHOULDER[1][1], 0))
    p.solid([(front, B), (rear, B), (c_front, B), (mirror(c_front), B),
             (c_rear, B), (mirror(c_rear), B), (side(), B),
             (mirror(side()), B), (crease, B), (mirror(crease), B),
             (across(NOSE[0], NOSE[1]), B), (across(NOSE[1], NOSE[2]), B),
             (((0.0, 1.0, 0.0), float(BELT)), B),
             (across(BOOT[0], BOOT[1]), B),
             (((0.0, -1.0, 0.0), float(-FENDER)), N)])
    return p


GLASS_X, RAIL_X, ROOF_X = 74, 60, 53         # belt, top of the windows, roof
RAIL_Y, ROOF_Y = 86, 92
SCREEN = (75, 4)                             # z at the belt and at RAIL_Y
BACK = (-162, -103)
ROOF = (-28, -74)                            # the flat of the roof
PILLARS = (((75, 65), (4, -4)), ((-46, -53), (-46, -53)),
           ((-128, -162), (-84, -103)))      # A, B, C: z at belt, at RAIL_Y


def cabin():
    p = Part("cabin")

    def low(s, z):
        return (s * GLASS_X, BELT, z)

    def high(s, z):
        return (s * RAIL_X, RAIL_Y, z)

    def roof(s, z):
        return (s * ROOF_X, ROOF_Y, z)

    def strip(a, b):  # across the car, from the left to the right
        return [a(-1), b(-1), b(1), a(1)]

    p.add(strip(lambda s: low(s, SCREEN[0]), lambda s: high(s, SCREEN[1])), G)
    p.add(strip(lambda s: high(s, SCREEN[1]), lambda s: roof(s, ROOF[0])), B)
    p.add(strip(lambda s: roof(s, ROOF[0]), lambda s: roof(s, ROOF[1])), B)
    p.add(strip(lambda s: roof(s, ROOF[1]), lambda s: high(s, BACK[1])), B)
    p.add(strip(lambda s: high(s, BACK[1]), lambda s: low(s, BACK[0])), G)
    p.add(strip(lambda s: low(s, BACK[0]), lambda s: low(s, SCREEN[0])), N)
    for s in (-1, 1):
        p.add([high(s, SCREEN[1]), roof(s, ROOF[0]), roof(s, ROOF[1]),
               high(s, BACK[1])], B)
        a, b, c = PILLARS
        for z0, z1, role in (((a[0][0], a[1][0]), (a[0][1], a[1][1]), B),
                             ((a[0][1], a[1][1]), (b[0][0], b[1][0]), G),
                             ((b[0][0], b[1][0]), (b[0][1], b[1][1]), T),
                             ((b[0][1], b[1][1]), (c[0][0], c[1][0]), G),
                             ((c[0][0], c[1][0]), (c[0][1], c[1][1]), B)):
            p.add([low(s, z0[0]), high(s, z0[1]), high(s, z1[1]),
                   low(s, z1[0])], role)
    return p


MIRROR_PLANE = 75  # x: between the cabin and the door mirrors


def door_mirror(s):
    p = Part("mirror " + ("left" if s < 0 else "right"))
    # Back (the glass), then the front: (x, y) round the ring.
    back = [(76, 44), (76, 55), (91, 55), (91, 45)]
    zb, za = 44, 55

    def at(ring, i, z):
        return (s * ring[i % 4][0], ring[i % 4][1], z)

    # The front ring is the back one shrunk, so the faces between are flat.
    ahead = [(76, 45), (76, 45 + (55 - 44) * 0.8),
             (76 + 15 * 0.8, 45 + 11 * 0.8), (76 + 15 * 0.8, 45 + 1 * 0.8)]
    p.add([at(back, i, zb) for i in range(4)], T)
    p.add([at(ahead, i, za) for i in range(4)], B)
    for i, role in ((0, B), (1, B), (2, B), (3, N)):
        p.add([at(back, i, zb), at(back, i + 1, zb), at(ahead, i + 1, za),
               at(ahead, i, za)], role)
    return p


def decals(parts):
    """(part, face, role, corners): rectangles given by x and y on a face
    that looks ahead or back, by z and y on a side."""
    out = []
    front, rear = ends()
    c_front, c_rear = corners()

    def on(part, pl, role, a0, a1, y0, y1, sides=False):
        n, d = pl
        pts = []
        for a, y in ((a0, y0), (a0, y1), (a1, y1), (a1, y0)):
            q = [a, y, 0.0] if not sides else [0.0, y, a]
            k = 0 if sides else 2
            q[k] = (d - dot(n, q)) / n[k]
            pts.append(tuple(int(round((c + 2 * m) * 100))
                             for c, m in zip(q, n)))
        best = None
        for i, f in enumerate(parts[part].face):
            quad = [tuple(c / 100 for c in parts[part].vert[j])
                    for j in f[:4]]
            if f[4] in (N, T) or any(abs(dot(n, q) - d) > 0.05 for q in quad):
                continue
            best = i if best is None else best
        assert best is not None, (part, role)
        out.append((part, best, role, pts))

    for s in (-1, 1):
        on(1, front, HL, s * 34, s * 60, 19, 27)
        on(1, c_front if s > 0 else mirror(c_front), HL, s * 66.5, s * 72,
           19, 27)
        on(1, front, T, s * 3, s * 18, 18.5, 28)
        on(1, rear, TL, s * 38, s * 66, 19, 31)
        on(1, c_rear if s > 0 else mirror(c_rear), TL, s * 71, s * 75, 19, 31)
        on(0, side() if s > 0 else mirror(side()), T, -94, 80, -5, 1, True)
    on(0, front, T, -46, 46, -26, -10)
    on(0, front, HL, -24, 24, -4, 6)
    on(1, rear, HL, -24, 24, 20, 30)
    on(0, rear, T, -58, 58, -32, -20)
    return sorted(out, key=lambda d: (d[0], d[1]))


def build():
    parts = [lower(), upper(), cabin(), door_mirror(-1), door_mirror(1)]
    return parts, decals(parts)


def write_c(parts, dec):
    out = ["/* Detailed Autobahn 3 (D-CAR-9). Written by "
           "tools/gen_car_autobahn.py: change\n * the numbers there, not "
           "here. */\n\n#include \"graphics/vrx_car_mesh.h\"\n\n"
           "enum { B = VRX_CAR_ROLE_BODY, G = VRX_CAR_ROLE_GLASS, "
           "T = VRX_CAR_ROLE_TRIM,\n       TL = VRX_CAR_ROLE_TAIL, "
           "HL = VRX_CAR_ROLE_HEAD,\n       N = VRX_CAR_ROLE_HIDDEN };\n\n"]
    out.append("static const vrx_car_mesh_part g_parts[] = {\n")
    for p in parts:
        out.append("    { %d, %d }, /* %s */\n"
                   % (len(p.vert), len(p.face), p.name))
    out.append("};\n\n/* x, y, z in 0.1 mm. */\n"
               "static const int16_t g_verts[][3] = {\n")
    for p in parts:
        out.append("    /* %s */\n" % p.name)
        out += ["    { %d, %d, %d },\n" % v for v in p.vert]
    out.append("};\n\n/* Four corners in the part, role. */\n"
               "static const uint8_t g_faces[][5] = {\n")
    for p in parts:
        out.append("    /* %s */\n" % p.name)
        out += ["    { %d, %d, %d, %d, %s },\n" % (f[:4] + (ROLE[f[4]],))
                for f in p.face]
    out.append("};\n\nstatic const vrx_car_mesh_decal g_decals[] = {\n")
    for part, face, role, pts in dec:
        out.append("    { %d, %d, %s,\n      { %s } },\n" % (
            part, face, ROLE[role],
            ", ".join("{ %d, %d, %d }" % p for p in pts)))
    out.append("};\n\nconst vrx_car_mesh_def vrx_car_mesh_autobahn = {\n"
               "    %d, %d, g_parts, g_verts, g_faces, g_decals\n};\n"
               % (len(parts), len(dec)))
    with open(OUT, "w", newline="\n") as f:
        f.write("".join(out))


def main():
    parts, dec = build()
    if "--json" in sys.argv:
        print(json.dumps({
            "parts": [{"name": p.name,
                       "vert": [[c / 100 for c in v] for v in p.vert],
                       "faces": p.face} for p in parts],
            "decals": [[d[0], d[1], d[2], [[c / 100 for c in p]
                                           for p in d[3]]] for d in dec]}))
        return
    write_c(parts, dec)
    shown = [sum(f[4] != N for f in p.face) for p in parts]
    print("faces drawn per part", shown, "decals", len(dec), "total",
          sum(shown) + len(dec))
    print("vertices per part", [len(p.vert) for p in parts])


if __name__ == "__main__":
    main()
