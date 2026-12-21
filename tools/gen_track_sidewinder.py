#!/usr/bin/env python3
"""Generate engine/world/track_sidewinder.c (owner request 2026-12-21).

The circuit copies the route of the owner's screenshot of an arena dirt
track: an outer lap of the arena with an S through the middle, three
hairpins round the ends of the dividers, and the terrain features of the
picture (hills, washboard whoops, two kicker jumps, a mud patch).

The route is written as a turtle path (straights and arcs, metres, x east,
z north, heading 0 = +x, left turns positive). It is sampled into exactly
64 control points (the Saturn cap, D-S4-9) evenly along its length; the
terrain features are given by distance along the path and turned into
segment ranges by running the same uniform Catmull-Rom sampling as
vrx_track_init (16 samples per span).

Run:  python3 tools/gen_track_sidewinder.py > engine/world/track_sidewinder.c
Also prints checks to stderr (lap length, closest approach of two lanes).
"""
import math
import sys

CP_COUNT = 64
SAMPLES = 16
WIDTH = 10.0
BARRIER = 1.0

# ---------------------------------------------------------------- the path
# Each piece: ("S", length) or ("A", radius, degrees; + = left turn).
# Lengths marked None are solved so the loop closes.
START = (-22.0, -35.0)
HEAD0 = 0.0
SLANT = math.degrees(math.atan2(-40.0, -15.0)) % 360.0  # left lane heading

PIECES = [
    ("S", 60.0, "bottom straight, east"),               # 0
    ("A", 12.5, 180.0, "hairpin 1, left, mud"),          # 1
    ("S", 52.0, "inner straight, west"),                # 2
    ("A", 11.0, -180.0, "hairpin 2, right"),             # 3
    ("S", 56.0, "middle straight, east"),               # 4
    ("A", 10.0, 180.0, "hairpin 3, left"),               # 5
    ("S", 18.0, "top straight, west"),                  # 6
    ("A", 12.0, -45.0, "jog, right"),                    # 7
    ("A", 12.0, 45.0, "jog, left"),                      # 8
    ("S", None, "top straight, west, the big hill"),    # 9
    ("A", 12.0, SLANT - 180.0, "top left corner"),       # 10
    ("S", None, "left lane, south"),                    # 11
    ("A", 12.0, 360.0 - SLANT, "bottom left corner"),    # 12
    ("S", 28.0, "to the start line (grid)"),            # 13
]


def walk(pieces, lengths):
    """Points every 0.05 m, plus the start distance of each piece."""
    x, z = START
    h = math.radians(HEAD0)
    pts = [(x, z)]
    starts = []
    s = 0.0
    li = 0
    for p in pieces:
        starts.append(s)
        if p[0] == "S":
            L = p[1] if p[1] is not None else lengths[li]
            if p[1] is None:
                li += 1
            n = max(1, int(round(L / 0.05)))
            for _ in range(n):
                x += math.cos(h) * L / n
                z += math.sin(h) * L / n
                pts.append((x, z))
            s += L
        else:
            r, deg = p[1], p[2]
            L = abs(math.radians(deg)) * r
            n = max(1, int(round(L / 0.05)))
            dh = math.radians(deg) / n
            for _ in range(n):
                # exact arc step (chord)
                x += 2 * r * math.sin(abs(dh) / 2) * math.cos(h + dh / 2)
                z += 2 * r * math.sin(abs(dh) / 2) * math.sin(h + dh / 2)
                h += dh
                pts.append((x, z))
            s += L
    return pts, starts, s


def solve():
    """Lengths of the two free straights so the loop closes."""
    a, b = 40.0, 30.0
    for _ in range(50):
        pts, _, _ = walk(PIECES, [a, b])
        ex, ez = pts[-1][0] - START[0], pts[-1][1] - START[1]
        # Jacobian by differences
        e = 1e-3
        p1, _, _ = walk(PIECES, [a + e, b])
        p2, _, _ = walk(PIECES, [a, b + e])
        j11 = (p1[-1][0] - pts[-1][0]) / e
        j21 = (p1[-1][1] - pts[-1][1]) / e
        j12 = (p2[-1][0] - pts[-1][0]) / e
        j22 = (p2[-1][1] - pts[-1][1]) / e
        det = j11 * j22 - j12 * j21
        da = (ex * j22 - ez * j12) / det
        db = (j11 * ez - j21 * ex) / det
        a -= da
        b -= db
        if abs(ex) + abs(ez) < 1e-6:
            break
    return a, b


FREE = solve()
PATH, PIECE_START, LAP = walk(PIECES, FREE)


def at(s):
    """Point at distance s along the dense path."""
    i = int(round((s % LAP) / LAP * (len(PATH) - 1)))
    return PATH[i]


# ------------------------------------------------------- terrain features
# (piece, offset from the piece start m, length m, height m, kind, count)
MOUND, JUMP, WHOOPS = 0, 1, 2
FEATURES = [
    (0, 7.0, 10.0, 0.8, MOUND, 1, "ridge across the bottom straight"),
    (0, 21.0, 16.0, 0.35, WHOOPS, 4, "washboard"),
    (0, 45.0, 4.0, 0.3, MOUND, 1, "bump"),
    (0, 52.0, 4.0, 0.3, MOUND, 1, "bump"),
    (2, 29.0, 5.0, 0.4, MOUND, 1, "bump"),
    (2, 37.0, 8.0, 1.0, JUMP, 1, "kicker on the ridge"),
    (3, 13.0, 9.0, 0.5, MOUND, 1, "hump in hairpin 2"),
    (4, 23.0, 8.0, 1.2, JUMP, 1, "kicker on the middle straight"),
    (4, 40.0, 9.0, 0.25, WHOOPS, 3, "ripples"),
    (6, 6.0, 8.0, 0.6, MOUND, 1, "hump after hairpin 3"),
    (7, 4.0, 10.0, 0.7, MOUND, 1, "ridge on the jog"),
    (9, 11.0, 18.0, 2.0, MOUND, 1, "the big hill"),
    (9, 33.0, 4.0, 0.3, MOUND, 1, "bump"),
    (11, 4.0, 8.0, 0.8, MOUND, 1, "hump, top of the left lane"),
    (11, 16.0, 12.0, 0.3, WHOOPS, 3, "ripples, left lane"),
    (12, 10.0, 4.0, 0.3, MOUND, 1, "bump in the bottom left corner"),
]
MUD = (1, 8.0, 31.0)  # piece, from, to (m): the mud patch round hairpin 1

# ------------------------------------------------------- control points
CPS = [at(LAP * i / CP_COUNT) for i in range(CP_COUNT)]


def catmull(cps):
    """Segments as vrx_track_init samples them (floats)."""
    n = len(cps)
    out = []
    for i in range(n):
        p0, p1 = cps[i], cps[(i + 1) % n]
        pm, p2 = cps[i - 1], cps[(i + 2) % n]
        m0 = ((p1[0] - pm[0]) / 2, (p1[1] - pm[1]) / 2)
        m1 = ((p2[0] - p0[0]) / 2, (p2[1] - p0[1]) / 2)
        for k in range(SAMPLES):
            t = k / SAMPLES
            h00 = 2 * t ** 3 - 3 * t ** 2 + 1
            h10 = 3 * t ** 2 - 2 * t ** 3
            h01 = t ** 3 - 2 * t ** 2 + t
            h11 = t ** 3 - t ** 2
            out.append(tuple(h00 * p0[a] + h10 * p1[a] + h01 * m0[a] +
                             h11 * m1[a] for a in range(2)))
    return out


SEGS = catmull(CPS)
NSEG = len(SEGS)
SEG_S = [0.0]
for i in range(1, NSEG):
    SEG_S.append(SEG_S[-1] + math.dist(SEGS[i - 1], SEGS[i]))
SEG_LAP = SEG_S[-1] + math.dist(SEGS[-1], SEGS[0])


def seg_at(s):
    """Segment index nearest to path distance s (scaled to the spline)."""
    target = (s % LAP) / LAP * SEG_LAP
    best = min(range(NSEG), key=lambda i: abs(SEG_S[i] - target))
    return best


def cp_surface(i):
    s = LAP * i / CP_COUNT
    a = PIECE_START[MUD[0]] + MUD[1]
    b = PIECE_START[MUD[0]] + MUD[2]
    return "MUD" if a <= s < b else "DIRT"


def fx(v):
    return "FXM(%.2f)" % v


def emit():
    o = []
    o.append("""/* Off-road circuit "Sidewinder" - control points and terrain features.
 *
 * GENERATED by tools/gen_track_sidewinder.py (owner request 2026-12-21:
 * "a new offroad circuit based on the screenshot ... replicating both the
 * shape but also the bumps, jumps"). Edit the script, not this file.
 *
 * An arena dirt track: the outer lap of the arena with an S through the
 * middle. From the start line (cp 0) east along the bottom straight, a
 * left hairpin through the mud, west along the inner straight, a right
 * hairpin, east along the middle straight, a left hairpin, west along the
 * top straight (a jog to the left half-way), down the slanted left lane
 * and round the bottom left corner to the start. The lanes run side by
 * side with 1 m from the road edge to each barrier, so the dividers are
 * the double barriers between them.
 *
 * Terrain (vrx_track_feature, heights added to the flat road): the ridge
 * and washboard whoops on the bottom straight, two kicker jumps on the
 * inner and middle straights, the big hill on the top straight, humps and
 * ripples elsewhere. Width 10 m, dirt (grip 0.70), mud (0.50) round the
 * first hairpin. 64 control points = 1024 segments (the Saturn cap).
 *""")
    o.append(" * Lap %.1f m (path), free straights %.2f m and %.2f m.\n */\n"
             % (LAP, FREE[0], FREE[1]))
    o.append('#include "world/track_sidewinder.h"\n')
    o.append("#define FXM(m) ((fx32)((m) * 65536))")
    o.append("#define W FXM(%.0f)\n" % WIDTH)
    o.append("const vrx_track_cp vrx_track_sidewinder"
             "[VRX_TRACK_SIDEWINDER_COUNT] = {")
    for i, (x, z) in enumerate(CPS):
        o.append("    { { %s, FXM(0.00), %s }, W, 0, VRX_SURFACE_%s }, /* %d */"
                 % (fx(x), fx(z), cp_surface(i), i))
    o.append("};\n")
    o.append("/* roughness, barrier distance: 1 m everywhere (the dividers). */")
    o.append("const vrx_track_cp_ext vrx_track_sidewinder_ext"
             "[VRX_TRACK_SIDEWINDER_COUNT] = {")
    for i in range(CP_COUNT):
        o.append("    { 0, FXM(%.1f) }," % BARRIER)
    o.append("};\n")
    o.append("/* first segment, segments, peak height, kind, humps */")
    o.append("const vrx_track_feature vrx_track_sidewinder_features"
             "[VRX_TRACK_SIDEWINDER_FEATURES] = {")
    kinds = ["VRX_FEATURE_MOUND", "VRX_FEATURE_JUMP", "VRX_FEATURE_WHOOPS"]
    for (pc, off, ln, ht, kind, cnt, name) in FEATURES:
        s0 = PIECE_START[pc] + off
        a = seg_at(s0)
        b = seg_at(s0 + ln)
        length = (b - a) % NSEG
        o.append("    { %d, %d, %s, %s, %d }, /* %s */"
                 % (a, length, fx(ht), kinds[kind], cnt, name))
    o.append("};")
    return "\n".join(o) + "\n"


def checks():
    """Closest approach of two parts of the road that are not neighbours
    along the lap (they must keep their barriers apart)."""
    need = WIDTH + 2 * BARRIER
    worst = (1e9, 0, 0)
    step = 4
    for i in range(0, NSEG, step):
        for j in range(i + step, NSEG, step):
            along = min(SEG_S[j] - SEG_S[i], SEG_LAP - (SEG_S[j] - SEG_S[i]))
            if along < 40.0:
                continue
            d = math.dist(SEGS[i], SEGS[j])
            if d < worst[0]:
                worst = (d, i, j)
    xs = [p[0] for p in SEGS]
    zs = [p[1] for p in SEGS]
    seglen = [math.dist(SEGS[i], SEGS[(i + 1) % NSEG]) for i in range(NSEG)]
    print("lap %.1f m (spline %.1f m), free %.2f / %.2f" %
          (LAP, SEG_LAP, FREE[0], FREE[1]), file=sys.stderr)
    print("x %.1f..%.1f  z %.1f..%.1f" % (min(xs), max(xs), min(zs),
                                          max(zs)), file=sys.stderr)
    print("segment length %.2f..%.2f m" % (min(seglen), max(seglen)),
          file=sys.stderr)
    print("closest lanes %.2f m (need %.1f) at segments %d / %d" %
          (worst[0], need, worst[1], worst[2]), file=sys.stderr)


if __name__ == "__main__":
    checks()
    sys.stdout.write(emit())
