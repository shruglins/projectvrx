#!/usr/bin/env python3
"""Detailed saloons (D-CAR-9, D-CAR-10): writes the meshes the game draws.

    python tools/gen_saloons.py          writes the C file
    python tools/gen_saloons.py --json   prints them for tools/car_viewer

A car is described by a few planes and lines, in cm (x right, y up from the
centre of mass, z forward), so every part comes out convex with flat faces,
which the Saturn's drawing order needs. A big face may be cut into pieces of
different colours (wheel arches, windows and pillars): the pieces lie side by
side, so they hide nothing and cost no overdraw. Lights, plates and grilles
are decals, 2 cm out of their face.

The shape numbers of each car are in CARS; lengths and widths are the
owner's (D-CAR-8).
"""
import json
import os
import sys

B, G, T, TL, HL, N = 0, 1, 2, 3, 4, 255
ROLE = {B: "B", G: "G", T: "T", TL: "TL", HL: "HL", N: "N"}
FENDER, HALF = 17, 80
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..",
                   "engine", "graphics", "vrx_car_mesh_saloons.c")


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


# Wheel arches: z of the lower corners (the car's bottom) and of the upper
# ones (the fender line). The wheels are the physics car's.
ARCH_FRONT = ((157, 146), (83, 94))
ARCH_REAR = ((-98, -109), (-172, -161))

MIRROR_PLANE = 75  # x: between the cabin and the door mirrors

# belt: top of the upper body. lower, upper: z of their front and rear ends.
# nose: half width of the ends at the bottom. bonnet: (z, y) of the top of the
# front face, the leading edge and the foot of the windscreen. boot: (z, y)
# where the deck ends and the top of the rear face. shoulder: (x, y) of the
# crease and of the belt. mirror: z of the door mirrors' glass.
CARS = {
    "autobahn": dict(
        name="Autobahn 3", bottom=-32, belt=41, lower=(193, -238),
        upper=(193, -238), nose=(68, 71),
        bonnet=((193, 29), (184, 33), (75, 41)), boot=((-196, 41), (-238, 33)),
        shoulder=((80, 29), (74, 41)), mirror=44,
        # Cabin: half widths at the belt, over the windows, of the roof; y
        # over the windows and of the roof; z of the windscreen and the rear
        # window at the belt and over the windows; the flat of the roof; the
        # pillars, each z at the belt and over the windows.
        cabin=dict(x=(74, 60, 53), y=(86, 92), screen=(75, 4),
                   back=(-162, -103), roof=(-28, -74),
                   pillars=((((75, 65), (4, -4)), B),
                            (((-46, -53), (-46, -53)), T),
                            (((-128, -162), (-84, -103)), B)))),
    "henry": dict(
        name="Henry F", bottom=-31, belt=47, lower=(205, -197),
        upper=(207, -202), nose=(66, 72),
        bonnet=((207, 25), (192, 31), (105, 47)), boot=((-195, 47),
                                                       (-202, 42)),
        shoulder=((80, 32), (75, 47)), mirror=70,
        cabin=dict(x=(74, 62, 54), y=(91, 98), screen=(105, 23),
                   back=(-195, -164), roof=(-14, -122),
                   pillars=((((105, 93), (23, 14)), B),
                            (((-16, -23), (-16, -23)), T),
                            (((-145, -195), (-128, -164)), B)))),
    "bird": dict(
        name="Bird Roadster", bottom=-33, belt=35, lower=(198, -216),
        upper=(200, -224), nose=(64, 69),
        bonnet=((200, 22), (186, 27), (55, 35)), boot=((-185, 35),
                                                      (-224, 28)),
        shoulder=((80, 26), (73, 35)), mirror=36,
        # Open: roll bar and windscreen instead of a cabin.
        bar=dict(z=(-50, -62), x=55, y=60),
        screen=dict(foot=(55, 51), top=(13, 9), y=74, x=(66, 58), frame=5)),
}


def corners(car):
    """The slanted corners of the bumpers, from the arches to the ends."""
    front = plane((HALF, car["bottom"], ARCH_FRONT[0][0]),
                  (HALF, FENDER, ARCH_FRONT[0][1]),
                  (car["nose"][0], car["bottom"], car["lower"][0]))
    rear = plane((HALF, car["bottom"], ARCH_REAR[1][0]),
                 (HALF, FENDER, ARCH_REAR[1][1]),
                 (car["nose"][1], car["bottom"], car["lower"][1]))
    return front, rear


def side():
    return ((1.0, 0.0, 0.0), float(HALF))


def ends(z):
    return ((0.0, 0.0, 1.0), float(z[0])), ((0.0, 0.0, -1.0), float(-z[1]))


def level(y, up=1):
    return ((0.0, float(up), 0.0), float(up * y))


def lower(car):
    p = Part("lower body")
    front, rear = ends(car["lower"])
    c_front, c_rear = corners(car)

    def cut(line):  # keeps the piece of a side ahead of a slanted line
        return across((line[0], car["bottom"]), (line[1], FENDER),
                      (0, 0, 500))

    pieces = [(cut(ARCH_FRONT[1]), T), (cut(ARCH_REAR[0]), B), T]
    p.solid([(front, B), (rear, B), (c_front, B), (mirror(c_front), B),
             (c_rear, B), (mirror(c_rear), B), (side(), pieces),
             (mirror(side()), pieces), (level(FENDER), N),
             (level(car["bottom"], -1), T)])
    return p


def upper(car):
    p = Part("upper body")
    front, rear = ends(car["upper"])
    c_front, c_rear = corners(car)
    (x0, y0), (x1, y1) = car["shoulder"]
    crease = plane((x0, y0, 0), (x0, y0, 1), (x1, y1, 0))
    nose = car["bonnet"]
    p.solid([(front, B), (rear, B), (c_front, B), (mirror(c_front), B),
             (c_rear, B), (mirror(c_rear), B), (side(), B),
             (mirror(side()), B), (crease, B), (mirror(crease), B),
             (across(nose[0], nose[1]), B), (across(nose[1], nose[2]), B),
             (level(car["belt"]), B), (across(*car["boot"]), B),
             (level(FENDER, -1), N)])
    return p


def cabin(car):
    p = Part("cabin")
    c = car["cabin"]

    def low(s, z):
        return (s * c["x"][0], car["belt"], z)

    def high(s, z):
        return (s * c["x"][1], c["y"][0], z)

    def roof(s, z):
        return (s * c["x"][2], c["y"][1], z)

    def strip(a, b):  # across the car, from the left to the right
        return [a(-1), b(-1), b(1), a(1)]

    (z0, z1), (b0, b1), (r0, r1) = c["screen"], c["back"], c["roof"]
    p.add(strip(lambda s: low(s, z0), lambda s: high(s, z1)), G)
    p.add(strip(lambda s: high(s, z1), lambda s: roof(s, r0)), B)
    p.add(strip(lambda s: roof(s, r0), lambda s: roof(s, r1)), B)
    p.add(strip(lambda s: roof(s, r1), lambda s: high(s, b1)), B)
    p.add(strip(lambda s: high(s, b1), lambda s: low(s, b0)), G)
    p.add(strip(lambda s: low(s, b0), lambda s: low(s, z0)), N)
    for s in (-1, 1):
        p.add([high(s, z1), roof(s, r0), roof(s, r1), high(s, b1)], B)
        last = None
        for (at_low, at_high), role in c["pillars"]:
            if last:  # the window between this pillar and the one before
                p.add([low(s, last[0]), high(s, last[1]),
                       high(s, at_high[0]), low(s, at_low[0])], G)
            p.add([low(s, at_low[0]), high(s, at_high[0]),
                   high(s, at_high[1]), low(s, at_low[1])], role)
            last = (at_low[1], at_high[1])
    return p


def roll_bar(car):
    p = Part("roll bar")
    b = car["bar"]
    x, y = b["x"], b["y"]
    ring = [(-x, car["belt"]), (-x, y), (x, y), (x, car["belt"])]
    front, rear = [[(a, c, z) for a, c in ring] for z in b["z"]]
    p.add(front, T)
    p.add(rear, T)
    for i in range(4):
        j = (i + 1) % 4
        p.add([front[i], front[j], rear[j], rear[i]], N if i == 3 else T)
    return p


def windscreen(car):
    p = Part("windscreen")
    w = car["screen"]

    def at(s, side_, high_, inset=0):
        z = (w["top"] if high_ else w["foot"])[side_]
        return (s * (w["x"][high_] - inset),
                w["y"] if high_ else car["belt"], z)

    f = w["frame"]  # front: the glass between its pillars
    p.add([at(-1, 0, 0, f), at(-1, 0, 1, f), at(1, 0, 1, f),
           at(1, 0, 0, f)], G)
    for s in (-1, 1):
        p.add([at(s, 0, 0), at(s, 0, 1), at(s, 0, 1, f), at(s, 0, 0, f)], T)
    p.add([at(-1, 1, 0), at(-1, 1, 1), at(1, 1, 1), at(1, 1, 0)], G)
    p.add([at(-1, 0, 1), at(-1, 1, 1), at(1, 1, 1), at(1, 0, 1)], T)
    p.add([at(-1, 0, 0), at(-1, 1, 0), at(1, 1, 0), at(1, 0, 0)], N)
    for s in (-1, 1):
        p.add([at(s, 0, 0), at(s, 0, 1), at(s, 1, 1), at(s, 1, 0)], T)
    return p


def door_mirror(car, s):
    p = Part("left mirror" if s < 0 else "right mirror")
    y, zb = car["belt"] + 3, car["mirror"]
    za = zb + 11
    # Back (the glass), then the front: (x, y) round the ring. The front ring
    # is the back one shrunk, so the faces between are flat.
    back = [(76, y), (76, y + 11), (91, y + 11), (91, y + 1)]
    ahead = [(76, y + 1), (76, y + 9.8), (88, y + 9.8), (88, y + 1.8)]

    def at(ring, i, z):
        return (s * ring[i % 4][0], ring[i % 4][1], z)

    p.add([at(back, i, zb) for i in range(4)], T)
    p.add([at(ahead, i, za) for i in range(4)], B)
    for i, role in ((0, B), (1, B), (2, B), (3, N)):
        p.add([at(back, i, zb), at(back, i + 1, zb), at(ahead, i + 1, za),
               at(ahead, i, za)], role)
    return p


def decals(key, car, parts):
    """(part, face, role, corners): rectangles given by x and y on a face
    that looks ahead or back, by z and y on a side, by x and z on the deck."""
    out = []
    low_front, low_rear = ends(car["lower"])
    front, rear = ends(car["upper"])
    c_front, c_rear = corners(car)
    X, Y, Z = 0, 1, 2

    def on(part, pl, role, a0, a1, b0, b1, solve=Z):
        n, d = pl
        pts = []
        for a, b in ((a0, b0), (a0, b1), (a1, b1), (a1, b0)):
            q = {Z: [a, b, 0.0], X: [0.0, b, a], Y: [a, 0.0, b]}[solve]
            q[solve] = (d - dot(n, q)) / n[solve]
            pts.append(tuple(int(round((c + 2 * m) * 100))
                             for c, m in zip(q, n)))
        # The last quad of that face: the decal comes after all of them.
        best = None
        for i, f in enumerate(parts[part].face):
            quad = [tuple(c / 100 for c in parts[part].vert[j])
                    for j in f[:4]]
            if f[4] in (N, T) or any(abs(dot(n, q) - d) > 0.05 for q in quad):
                continue
            best = i
        assert best is not None, (part, role)
        out.append((part, best, role, pts))

    def pair(part, pl, role, a0, a1, b0, b1):  # the same on both halves
        for s in (-1, 1):
            on(part, pl, role, s * a0, s * a1, b0, b1)

    def both(part, pl, role, a0, a1, b0, b1):  # on a corner and its mirror
        for s in (-1, 1):
            on(part, pl if s > 0 else mirror(pl), role, s * a0, s * a1,
               b0, b1)

    def sides(part, role, z0, z1, y0, y1):
        for s in (-1, 1):
            on(part, side() if s > 0 else mirror(side()), role, z0, z1, y0,
               y1, X)

    if key == "autobahn":
        pair(1, front, HL, 34, 60, 19, 27)
        both(1, c_front, HL, 66.5, 72, 19, 27)
        pair(1, front, T, 3, 18, 18.5, 28)
        pair(1, rear, TL, 38, 66, 19, 31)
        both(1, c_rear, TL, 71, 75, 19, 31)
        sides(0, T, -94, 80, -5, 1)
        on(0, low_front, T, -46, 46, -26, -10)
        on(0, low_front, HL, -24, 24, -4, 6)
        on(1, rear, HL, -24, 24, 20, 30)
        on(0, low_rear, T, -58, 58, -32, -20)
    elif key == "henry":
        slope = across(*car["bonnet"][:2])
        pair(1, slope, HL, 26, 61, 25.4, 30.6)
        both(1, c_front, HL, 64.5, 71, 18.5, 24.5)
        on(1, front, T, -22, 22, 18.5, 23.5)
        sides(0, T, -94, 80, -6, 1)
        on(0, low_front, T, -50, 50, -25, -10)
        on(0, low_front, HL, -24, 24, -4, 6)
        # Tall lights beside the rear window.
        (z0, z1), y1 = car["cabin"]["back"], car["cabin"]["y"][0]
        pair(2, across((z0, car["belt"]), (z1, y1)), TL, 49, 62, 50, 84)
        on(1, rear, HL, -24, 24, 24, 34)
        on(0, low_rear, T, -62, 62, -12, -2)
    else:
        deck = level(car["belt"])
        both(1, c_front, HL, 66, 71.5, 18.5, 22.5)
        on(0, low_front, T, -34, 34, -20, -5)
        on(0, low_front, HL, -24, 24, 0, 10)
        pair(1, rear, TL, 38, 62, 18.5, 26.5)
        both(1, c_rear, TL, 69.5, 74, 18.5, 26.5)
        on(1, rear, HL, -20, 20, 18, 26.5)
        on(0, low_rear, T, -56, 56, -33, -22)
        # Cockpit: the floor and the dashboard, two seats, the tunnel.
        on(1, deck, T, -58, 58, 8, 48, Y)
        for a0, a1 in ((-58, -7), (7, 58)):
            on(1, deck, G, a0, a1, -48, 8, Y)
        on(1, deck, T, -7, 7, -48, 8, Y)
        sides(1, T, -48, -36, 20, 23)  # door handles
    return sorted(out, key=lambda d: (d[0], d[1]))


def build(key):
    car = CARS[key]
    tops = [cabin(car)] if "cabin" in car else [roll_bar(car),
                                                windscreen(car)]
    parts = [lower(car), upper(car)] + tops + [door_mirror(car, -1),
                                               door_mirror(car, 1)]
    return parts, decals(key, car, parts)


def write_c(cars):
    out = ["/* Detailed saloons (D-CAR-9, D-CAR-10). Written by "
           "tools/gen_saloons.py:\n * change the numbers there, not "
           "here. */\n\n#include \"graphics/vrx_car_mesh.h\"\n\n"
           "enum { B = VRX_CAR_ROLE_BODY, G = VRX_CAR_ROLE_GLASS, "
           "T = VRX_CAR_ROLE_TRIM,\n       TL = VRX_CAR_ROLE_TAIL, "
           "HL = VRX_CAR_ROLE_HEAD,\n       N = VRX_CAR_ROLE_HIDDEN };\n\n"
           "/* Per car: the sizes of its parts; x, y, z in 0.1 mm; four "
           "corners in the part\n * and the role of each face; the "
           "decals. */\n"]
    for key, (parts, dec) in cars.items():
        out.append("\n/* ---- %s ---- */\n\nstatic const vrx_car_mesh_part "
                   "g_%s_parts[] = {\n" % (CARS[key]["name"], key))
        for p in parts:
            out.append("    { %d, %d }, /* %s */\n"
                       % (len(p.vert), len(p.face), p.name))
        out.append("};\n\nstatic const int16_t g_%s_verts[][3] = {\n" % key)
        for p in parts:
            out.append("    /* %s */\n" % p.name)
            out += ["    { %d, %d, %d },\n" % v for v in p.vert]
        out.append("};\n\nstatic const uint8_t g_%s_faces[][5] = {\n" % key)
        for p in parts:
            out.append("    /* %s */\n" % p.name)
            out += ["    { %d, %d, %d, %d, %s },\n"
                    % (f[:4] + (ROLE[f[4]],)) for f in p.face]
        out.append("};\n\nstatic const vrx_car_mesh_decal g_%s_decals[] = "
                   "{\n" % key)
        for part, face, role, pts in dec:
            out.append("    { %d, %d, %s,\n      { %s } },\n" % (
                part, face, ROLE[role],
                ", ".join("{ %d, %d, %d }" % p for p in pts)))
        out.append("};\n\nconst vrx_car_mesh_def vrx_car_mesh_%s = {\n"
                   "    %d, %d, g_%s_parts, g_%s_verts, g_%s_faces,\n"
                   "    g_%s_decals\n};\n"
                   % (key, len(parts), len(dec), key, key, key, key))
    with open(OUT, "w", newline="\n") as f:
        f.write("".join(out))


def main():
    cars = {key: build(key) for key in CARS}
    if "--json" in sys.argv:
        print(json.dumps({key: {
            "parts": [{"name": p.name,
                       "vert": [[c / 100 for c in v] for v in p.vert],
                       "faces": p.face} for p in parts],
            "decals": [[d[0], d[1], d[2], [[c / 100 for c in p]
                                           for p in d[3]]] for d in dec]}
            for key, (parts, dec) in cars.items()}))
        return
    write_c(cars)
    for key, (parts, dec) in cars.items():
        shown = [sum(f[4] != N for f in p.face) for p in parts]
        print(key, "faces drawn", shown, "decals", len(dec), "total",
              sum(shown) + len(dec), "vertices",
              [len(p.vert) for p in parts], "faces",
              [len(p.face) for p in parts])


if __name__ == "__main__":
    main()
