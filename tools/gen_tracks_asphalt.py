#!/usr/bin/env python3
"""Generate the asphalt circuits Maple Valley and Trial Mountain
(engine/world/track_maple_valley.c/.h, track_trial_mountain.c/.h), owner
request 2026-12-21: "two more asphalt circuits ... use these two images".

Each route is a closed polygon laid over the owner's map (map pixels, y
down), one vertex per corner in the direction of the corner numbers, with a
radius (m) that rounds the corner off. The first point is the start line.
The maps' tightest corners are opened up to what a 10 m road can take at
this size, and lanes that nearly touch on the map are moved apart.
World: x = right on the map, z = up on the map, scaled to the lap length.

Control points stand closer together in corners than on straights. 40 of them:
the Saturn takes 64 (D-S4-9), but fewer segments mean fewer road and barrier
pieces to draw (64 gave up to 1100 quads a picture).

Run:  python3 tools/gen_tracks_asphalt.py          writes the C files
      python3 tools/gen_tracks_asphalt.py --check  prints the checks only
      python3 tools/gen_tracks_asphalt.py --svg F  also draws the circuits
"""
import math
import os
import sys

SAMPLES = 16       # segments per control point (vrx_track_init)
WIDTH = 10.0       # m, as the off-road circuits
STEP = 0.25        # m between the points of the dense route
CORNER_CP = 11.0   # m between control points in corners ...
STRAIGHT_CP = 30.0  # ... and on straights (then scaled to the count)

MAPLE = [  # x, y, radius
    (330, 505, 0),
    (82, 506, 22), (82, 380, 22), (205, 380, 20), (234, 456, 16),
    (400, 452, 22), (420, 262, 30), (372, 196, 30), (250, 150, 14),
    (203, 336, 13), (281, 336, 14),    # the loop on the left
    (402, 36, 25), (519, 36, 25),      # the bridge, the loop at the top
    (498, 158, 25), (543, 215, 25), (512, 292, 35), (540, 362, 30),
    (462, 505, 22),
]
MAPLE_CROSSING = (343, 185)

TRIAL = [
    (605, 531, 0),
    (762, 542, 22), (822, 484, 30), (957, 437, 20), (960, 256, 14),
    (888, 256, 14), (812, 372, 16), (703, 297, 30), (592, 293, 18),
    (627, 79, 18), (22, 22, 14), (22, 104, 14), (190, 162, 18),
    (216, 216, 22), (284, 254, 13), (279, 305, 13), (66, 406, 15),
    (403, 548, 16), (448, 512, 16),
]


def route(verts, scale):
    """Dense points (m, x right, z up) of the rounded polygon; the curvature
    flag of each; the start is verts[0]."""
    v = [(x * scale, -y * scale, r) for x, y, r in verts]
    n, pts = len(v), []

    def line(a, b):
        k = max(1, int(math.dist(a, b) / STEP))
        for i in range(k):
            pts.append((a[0] + (b[0] - a[0]) * i / k,
                        a[1] + (b[1] - a[1]) * i / k, 0))
    at = v[0][:2]
    for i in range(1, n + 1):
        p, (x, z, r), q = v[i - 1], v[i % n], v[(i + 1) % n]
        if i == n:
            line(at, (x, z))
            break
        h0 = math.atan2(z - p[1], x - p[0])
        h1 = math.atan2(q[1] - z, q[0] - x)
        turn = (h1 - h0 + math.pi) % (2 * math.pi) - math.pi
        t = r * math.tan(abs(turn) / 2)
        a = (x - math.cos(h0) * t, z - math.sin(h0) * t)
        ahead = (a[0] - at[0]) * math.cos(h0) + (a[1] - at[1]) * math.sin(h0)
        if ahead < 0:
            print("corner %d overlaps the one before by %.1f m"
                  % (i, -ahead), file=sys.stderr)
        line(at, a)
        k = max(1, int(abs(turn) * r / STEP))
        s = 1 if turn > 0 else -1
        c = (a[0] - math.sin(h0) * r * s, a[1] + math.cos(h0) * r * s)
        for j in range(k):
            h = h0 + turn * j / k
            pts.append((c[0] + math.sin(h) * r * s,
                        c[1] - math.cos(h) * r * s, 1))
        at = (x + math.cos(h1) * t, z + math.sin(h1) * t)
    return pts


def lengths(p):
    s = [0.0]
    for i in range(len(p)):
        s.append(s[-1] + math.dist(p[i][:2], p[(i + 1) % len(p)][:2]))
    return s


def catmull(cps):
    n, out = len(cps), []
    for i in range(n):
        pm, p0, p1, p2 = (cps[(i + k) % n] for k in (-1, 0, 1, 2))
        for k in range(SAMPLES):
            t = k / SAMPLES
            h = (2 * t ** 3 - 3 * t ** 2 + 1, 3 * t ** 2 - 2 * t ** 3,
                 t ** 3 - 2 * t ** 2 + t, t ** 3 - t ** 2)
            out.append(tuple(h[0] * p0[a] + h[1] * p1[a] +
                             h[2] * (p1[a] - pm[a]) / 2 +
                             h[3] * (p2[a] - p0[a]) / 2 for a in range(3)))
    return out


def radius(a, b, c):
    ab, bc, ca = math.dist(a, b), math.dist(b, c), math.dist(c, a)
    cross = abs((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]))
    return 1e9 if cross < 1e-9 else ab * bc * ca / (2 * cross)


class Circuit:
    """hills: (middle, half length, height) in m along the lap; the middle
    may be a map point. narrow: (middle, half length, barrier distance)."""

    def __init__(self, name, title, verts, lap, cp_count, barrier, hills,
                 narrow, text):
        self.name, self.title, self.text = name, title, text
        self.barrier = barrier
        scale = lap / lengths(route(verts, 0.4))[-1] * 0.4
        for _ in range(4):      # the radii do not scale with the map
            scale *= lap / lengths(route(verts, scale))[-1]
        p = route(verts, scale)
        s = lengths(p)
        self.lap, n = s[-1], len(p)
        # Control points: spacing from the corner flag averaged over +-12 m.
        w = int(12 / STEP)
        acc = [0]
        for i in range(-w, n + w + 1):
            acc.append(acc[-1] + p[i % n][2])
        dens = []
        for i in range(n):
            f = min(1.0, 1.6 * (acc[i + 2 * w + 1] - acc[i]) / (2 * w + 1))
            dens.append(1 / (STRAIGHT_CP + (CORNER_CP - STRAIGHT_CP) * f))
        cum = [0.0]
        for i in range(n):
            cum.append(cum[-1] + dens[i] * (s[i + 1] - s[i]))
        cx = (min(q[0] for q in p) + max(q[0] for q in p)) / 2
        cz = (min(q[1] for q in p) + max(q[1] for q in p)) / 2

        def where(m):
            if isinstance(m, tuple):    # map point: on the later pass
                q = (m[0] * scale, -m[1] * scale)
                return s[min(range(n // 2, n),
                             key=lambda i: math.dist(p[i][:2], q))]
            return m * self.lap
        self.hills = [(where(m), half, h) for m, half, h in hills]
        self.narrow = [(where(m), half, b) for m, half, b in narrow]
        self.cps, self.bars, i = [], [], 0
        for k in range(cp_count):
            want = cum[-1] * k / cp_count
            while cum[i + 1] < want:
                i += 1
            self.cps.append((p[i][0] - cx, self.height(s[i]), p[i][1] - cz))
            bar = barrier
            for m, half, b in self.narrow:
                if abs(self.gap(s[i], m)) < half:
                    bar = b
            self.bars.append(bar)
        self.segs = catmull(self.cps)
        self.scale = scale

    def gap(self, a, b):
        return (a - b + self.lap / 2) % self.lap - self.lap / 2

    def height(self, s):
        y = 0.0
        for m, half, h in self.hills:
            d = abs(self.gap(s, m))
            if d < half:
                y += h * (1 + math.cos(math.pi * d / half)) / 2
        return y

    def checks(self):
        s = [(p[0], p[2]) for p in self.segs]
        ys = [p[1] for p in self.segs]
        n = len(s)
        lens = [math.dist(s[i], s[(i + 1) % n]) for i in range(n)]
        lap = sum(lens)
        dist = [0.0]
        for d in lens:
            dist.append(dist[-1] + d)
        rad = [radius(s[i - 2], s[i], s[(i + 2) % n]) for i in range(n)]
        near = (1e9, 0, 0)
        for i in range(0, n, 2):
            for j in range(i + 2, n, 2):
                along = min(dist[j] - dist[i], lap - dist[j] + dist[i])
                if along > 55 and abs(ys[i] - ys[j]) < 3:
                    near = min(near, (math.dist(s[i], s[j]), i, j))
        grade = max(abs(ys[(i + 1) % n] - ys[i]) / lens[i] for i in range(n))
        print("%s: %.3f m a pixel, lap %.1f m, %d cps, segments %.2f..%.2f m,"
              " tightest radius %.1f m (segment %d), closest lanes %.1f m "
              "(%d / %d), %.0f x %.0f m, height %.2f..%.2f m, steepest %.1f %%"
              % (self.title, self.scale, lap, len(self.cps), min(lens),
                 max(lens), min(rad), rad.index(min(rad)), *near,
                 max(p[0] for p in s) - min(p[0] for p in s),
                 max(p[1] for p in s) - min(p[1] for p in s),
                 min(ys), max(ys), grade * 100), file=sys.stderr)
        return lap

    def emit(self, path):
        up = self.name.upper()
        o = ["/* Asphalt circuit \"%s\" (D-ASP-1) - control points.\n *\n"
             " * GENERATED by tools/gen_tracks_asphalt.py from the owner's map"
             "\n * (2026-12-21). Edit the script, not this file.\n *\n%s *\n"
             " * Lap %.0f m, width %.0f m, dry asphalt, no banking. cp 0 is "
             "the start\n * line. */\n"
             % (self.title, "".join(" * %s\n" % t for t in self.text),
                self.checks(), WIDTH),
             '#include "world/track_%s.h"\n' % self.name,
             "#define FXM(m) ((fx32)((m) * 65536))",
             "#define W FXM(%.0f)\n" % WIDTH,
             "const vrx_track_cp vrx_track_%s[VRX_TRACK_%s_COUNT] = {"
             % (self.name, up)]
        for i, (x, y, z) in enumerate(self.cps):
            o.append("    { { FXM(%.2f), FXM(%.2f), FXM(%.2f) }, W, 0, "
                     "VRX_SURFACE_DRY_ASPHALT }, /* %d */"
                     % (x, max(0.0, y), z, i))
        o += ["};\n", "/* roughness, barrier distance */",
              "const vrx_track_cp_ext vrx_track_%s_ext[VRX_TRACK_%s_COUNT] "
              "= {" % (self.name, up)]
        o += ["    { 0, FXM(%.1f) }," % b for b in self.bars]
        o.append("};")
        with open(path + ".c", "w", newline="\n") as f:
            f.write("\n".join(o) + "\n")
        guard = "VRX_WORLD_TRACK_%s_H" % up
        with open(path + ".h", "w", newline="\n") as f:
            f.write("#ifndef %s\n#define %s\n\n/* Asphalt circuit \"%s\" "
                    "(owner request 2026-12-21, D-ASP-1).\n * Generated by "
                    "tools/gen_tracks_asphalt.py; notes in track_%s.c. */\n\n"
                    '#include "world/vrx_track.h"\n\n'
                    "#define VRX_TRACK_%s_COUNT ((uint16_t)%d)\n\n"
                    "extern const vrx_track_cp\n    vrx_track_%s"
                    "[VRX_TRACK_%s_COUNT];\n"
                    "extern const vrx_track_cp_ext\n    vrx_track_%s_ext"
                    "[VRX_TRACK_%s_COUNT];\n\n#endif /* %s */\n"
                    % (guard, guard, self.title, self.name, up,
                       len(self.cps), self.name, up, self.name, up, guard))


CIRCUITS = [
    Circuit("maple_valley", "Maple Valley", MAPLE, 950.0, 40, 3.0,
            [(MAPLE_CROSSING, 55.0, 5.0)], [(MAPLE_CROSSING, 52.0, 1.0)],
            ["Clockwise: west from the line, the long right-hander at the "
             "bottom left,", "back east beside the start straight, north and "
             "under the bridge, the loop", "on the left, over the bridge "
             "(5 m, straight ramps), round the top and the", "sweepers down "
             "the right side. Flat but for the bridge, which the map shows",
             "by its shadow. Barriers 3 m from the road, 1 m on the "
             "bridge."]),
    Circuit("trial_mountain", "Trial Mountain", TRIAL, 900.0, 40, 4.0,
            [(0.25, 110.0, 2.5), (0.745, 90.0, 2.0)], [],
            ["Anticlockwise: east from the line, up the right side, the "
             "hairpin and the", "esses, the back straight west across the "
             "top, the zigzag down the left", "side, the sharp left and the "
             "kink before the line. Two gentle hills (not", "on the map): "
             "2.5 m over the right side, 2 m over the zigzag. Barriers 4 m",
             "from the road."]),
]


def draw(path):
    o = ['<svg xmlns="http://www.w3.org/2000/svg" width="1400" height="700" '
         'viewBox="0 0 800 400"><rect width="800" height="400" fill="#fff"/>']
    for k, c in enumerate(CIRCUITS):
        def line(pts, w, col):
            return ('<polygon points="%s" fill="none" stroke="%s" '
                    'stroke-width="%s"/>' % (" ".join(
                        "%.1f,%.1f" % (180 + 400 * k + p[0], 200 - p[2])
                        for p in pts), col, w))
        o.append(line(c.segs, WIDTH + 2 * c.barrier, "#ccc"))
        o.append(line(c.segs, WIDTH, "#777"))
        for i, p in enumerate(c.cps):
            o.append('<circle cx="%.1f" cy="%.1f" r="%s" fill="%s"/>'
                     % (180 + 400 * k + p[0], 200 - p[2], 4 if i == 0 else 1.2,
                        "#f60" if p[1] > 0.8 else "#00f"))
    with open(path, "w") as f:
        f.write("\n".join(o) + "</svg>")


if __name__ == "__main__":
    if "--svg" in sys.argv:
        draw(sys.argv[sys.argv.index("--svg") + 1])
    root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..",
                        "engine", "world")
    for c in CIRCUITS:
        if "--check" in sys.argv:
            c.checks()
        else:
            c.emit(os.path.join(root, "track_" + c.name))
