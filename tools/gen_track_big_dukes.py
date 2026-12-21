#!/usr/bin/env python3
"""Generate engine/world/track_big_dukes.c (owner request 2026-12-22).

The circuit copies the route and the humps of the owner's screenshot of an
arena dirt track ("Big Dukes"): two loops whose roads cross at the SAME
level in a pit in the middle. The pit is water in the picture; the owner
wants no water, so it is mud here.

Same method as tools/gen_track_sidewinder.py: a turtle path (metres, x
east, z north, heading 0 = +x, left turns positive) sampled into exactly 64
control points (the Saturn cap, D-S4-9), terrain features given by distance
along the path and turned into segment ranges with the sampling of
vrx_track_init (16 samples per span).

Run:  python3 tools/gen_track_big_dukes.py > engine/world/track_big_dukes.c
Checks go to stderr; it stops when the crossing is not level and all mud.
"""
import math
import sys

CP_COUNT = 64
SAMPLES = 16
WIDTH = 10.0
BARRIER = 1.0
CORRIDOR = WIDTH / 2 + BARRIER

# Crossing of the two roads: the centre of the pit.
CROSS = (0.0, -12.0)
START = (42.0, -40.0)

# ("S", length) or ("A", radius, degrees; + = left turn). The two None
# lengths are solved so the loop closes (one runs east-west, one
# north-south).
PIECES = [
    ("S", 24.0, "bottom straight, east"),                  # 0
    ("A", 14.0, 180.0, "right hairpin, left turn"),        # 1
    ("S", 99.0, "crossing lane, west, over the pit"),      # 2
    ("A", 12.0, -90.0, "bottom left corner"),              # 3
    ("S", 26.0, "left lane, north"),                       # 4
    ("A", 12.0, -90.0, "top left corner"),                 # 5
    ("S", 78.0, "top straight, east"),                     # 6
    ("A", 11.0, -180.0, "top right hairpin, right turn"),  # 7
    ("S", None, "middle lane, west"),                      # 8
    ("A", 12.0, 90.0, "left turn to the pit"),             # 9
    ("S", None, "short lane, south, over the pit"),        # 10
    ("A", 12.0, 90.0, "left turn to the bottom straight"), # 11
    ("S", 30.0, "to the start line (grid)"),               # 12
]


def walk(lengths):
    """Points every 0.05 m, the start distance of each piece, the lap."""
    x, z = START
    h = 0.0
    pts, starts, s, free = [(x, z)], [], 0.0, iter(lengths)
    for p in PIECES:
        starts.append(s)
        turn = 0.0
        if p[0] == "S":
            length = p[1] if p[1] is not None else next(free)
        else:
            turn = math.radians(p[2])
            length = abs(turn) * p[1]
        n = max(1, int(round(length / 0.05)))
        dh = turn / n
        step = (2 * p[1] * math.sin(abs(dh) / 2) if p[0] == "A"
                else length / n)
        for _ in range(n):
            x += step * math.cos(h + dh / 2)
            z += step * math.sin(h + dh / 2)
            h += dh
            pts.append((x, z))
        s += length
    return pts, starts, s


# Piece 8 runs west and piece 10 south, so what is left open is their length.
_end = walk([1.0, 1.0])[0][-1]
FREE = [1.0 + _end[0] - START[0], 1.0 + _end[1] - START[1]]
PATH, PIECE_START, LAP = walk(FREE)


def at(s):
    return PATH[int(round((s % LAP) / LAP * (len(PATH) - 1)))]


# Distance along the lap where each road passes the centre of the pit.
CROSS_A = PIECE_START[2] + (at(PIECE_START[2])[0] - CROSS[0])
CROSS_B = PIECE_START[10] + (at(PIECE_START[10])[1] - CROSS[1])

# ------------------------------------------------------- terrain features
# (distance along the lap, length m, height m, kind, count)
MOUND, JUMP, WHOOPS = 0, 1, 2
KINDS = ["VRX_FEATURE_MOUND", "VRX_FEATURE_JUMP", "VRX_FEATURE_WHOOPS"]
P = PIECE_START
FEATURES = [
    (P[1] + 5.0, 10.0, 0.8, MOUND, 1, "mound in the right hairpin"),
    (CROSS_A - 21.0, 14.0, 1.3, JUMP, 1, "big ramp into the pit"),
    (CROSS_A + 7.5, 13.0, 0.9, MOUND, 1, "far bank of the pit"),
    (P[3] + 7.0, 10.0, 0.8, MOUND, 1, "mound, bottom left corner"),
    (P[4] + 6.0, 11.0, 0.9, MOUND, 1, "mound, left lane"),
    (P[5] + 2.0, 10.0, 0.7, MOUND, 1, "mound, top left corner"),
    (P[6] + 8.0, 13.0, 0.6, WHOOPS, 2, "top straight, first pair"),
    (P[6] + 31.0, 13.0, 0.6, WHOOPS, 2, "top straight, second pair"),
    (P[6] + 54.0, 13.0, 0.6, WHOOPS, 2, "top straight, third pair"),
    (CROSS_B - 15.5, 8.5, 0.8, JUMP, 1, "short ramp into the pit"),
    (CROSS_B + 7.0, 9.0, 0.6, MOUND, 1, "far bank, short lane"),
]

CPS = [at(LAP * i / CP_COUNT) for i in range(CP_COUNT)]


def is_mud(i):
    """Span i covers a part of the square where the two roads overlap."""
    a, b = LAP * i / CP_COUNT, LAP * (i + 1) / CP_COUNT
    return any(a < c + CORRIDOR and b > c - CORRIDOR
               for c in (CROSS_A, CROSS_B))


def catmull(cps):
    """Segments as vrx_track_init samples them (floats)."""
    n = len(cps)
    out = []
    for i in range(n):
        pm, p0 = cps[i - 1], cps[i]
        p1, p2 = cps[(i + 1) % n], cps[(i + 2) % n]
        for k in range(SAMPLES):
            t = k / SAMPLES
            h00 = 2 * t ** 3 - 3 * t ** 2 + 1
            h10 = 3 * t ** 2 - 2 * t ** 3
            h01 = t ** 3 - 2 * t ** 2 + t
            h11 = t ** 3 - t ** 2
            out.append(tuple(h00 * p0[a] + h10 * p1[a] +
                             h01 * (p1[a] - pm[a]) / 2 +
                             h11 * (p2[a] - p0[a]) / 2 for a in range(2)))
    return out


SEGS = catmull(CPS)
NSEG = len(SEGS)
SEG_S = [0.0]
for _i in range(1, NSEG):
    SEG_S.append(SEG_S[-1] + math.dist(SEGS[_i - 1], SEGS[_i]))
SEG_LAP = SEG_S[-1] + math.dist(SEGS[-1], SEGS[0])


def seg_at(s):
    target = (s % LAP) / LAP * SEG_LAP
    return min(range(NSEG), key=lambda i: abs(SEG_S[i] - target))


ROWS = [(seg_at(s), (seg_at(s + ln) - seg_at(s)) % NSEG, ht, kind, cnt, name)
        for (s, ln, ht, kind, cnt, name) in FEATURES]


def checks():
    def say(text):
        print(text, file=sys.stderr)

    raised = {(a + k) % NSEG for (a, n, *_r) in ROWS for k in range(n + 1)}
    worst = 1e9
    for i in range(0, NSEG, 2):
        for j in range(i + 2, NSEG, 2):
            along = min(SEG_S[j] - SEG_S[i], SEG_LAP - SEG_S[j] + SEG_S[i])
            near = [math.dist(SEGS[k], CROSS) < 2.5 * CORRIDOR
                    for k in (i, j)]
            if along >= 40.0 and not all(near):
                worst = min(worst, math.dist(SEGS[i], SEGS[j]))
    for i, p in enumerate(SEGS):
        if math.dist(p, CROSS) < CORRIDOR:
            assert i not in raised, "crossing not level at %d" % i
            assert is_mud(i // SAMPLES), "crossing not mud at %d" % i
    grid = [i for i in range(NSEG) if SEG_S[i] > SEG_LAP - 28.0]
    assert not raised & set(grid), "grid not level"
    assert worst > 2 * CORRIDOR, "lanes too close"
    say("lap %.1f m (spline %.1f m), free %.2f / %.2f" %
        (LAP, SEG_LAP, FREE[0], FREE[1]))
    say("x %.1f..%.1f  z %.1f..%.1f" %
        (min(p[0] for p in SEGS), max(p[0] for p in SEGS),
         min(p[1] for p in SEGS), max(p[1] for p in SEGS)))
    say("crossing at segments %d and %d" % (seg_at(CROSS_A), seg_at(CROSS_B)))
    say("closest lanes %.2f m (need %.1f)" % (worst, 2 * CORRIDOR))


HEADER = """/* Off-road circuit "Big Dukes" - control points and terrain features.
 *
 * GENERATED by tools/gen_track_big_dukes.py (owner request 2026-12-22: one
 * more off-road circuit after a screenshot, without its water). Edit the
 * script, not this file.
 *
 * An arena dirt track whose two loops cross at the same level in a pit in
 * the middle. From the start line (cp 0) east along the bottom straight,
 * the right hairpin over a mound, west along the crossing lane, off the
 * big ramp over the pit, the left lane north over three mounds, the top
 * straight east over three pairs of humps, the top right hairpin, the
 * middle lane west, left and south over the pit again, left to the start.
 *
 * Both roads are level and mud (grip 0.50) where they cross; the rest is
 * dirt (0.70). The barriers open there (vrx_scenery drops the posts that
 * would stand on the other road). Width 10 m, barrier 1 m from the edge.
 * 64 control points = 1024 segments (the Saturn cap).
 *
 * Lap %.1f m (path), free straights %.2f m and %.2f m.
 */
"""


def emit():
    name = "vrx_track_big_dukes"
    macro = "VRX_TRACK_BIG_DUKES"
    o = [HEADER % (LAP, FREE[0], FREE[1]),
         '#include "world/track_big_dukes.h"\n',
         "#define FXM(m) ((fx32)((m) * 65536))",
         "#define W FXM(%.0f)\n" % WIDTH,
         "const vrx_track_cp %s[%s_COUNT] = {" % (name, macro)]
    for i, (x, z) in enumerate(CPS):
        o.append("    { { FXM(%.2f), FXM(0.00), FXM(%.2f) }, W, 0, "
                 "VRX_SURFACE_%s }, /* %d */"
                 % (x, z, "MUD" if is_mud(i) else "DIRT", i))
    o += ["};\n", "/* roughness, barrier distance */",
          "const vrx_track_cp_ext %s_ext[%s_COUNT] = {" % (name, macro)]
    o += ["    { 0, FXM(%.1f) }," % BARRIER] * CP_COUNT
    o += ["};\n", "/* first segment, segments, peak height, kind, humps */",
          "const vrx_track_feature %s_features[%s_FEATURES] = {"
          % (name, macro)]
    for (a, n, ht, kind, cnt, what) in ROWS:
        o.append("    { %d, %d, FXM(%.2f), %s, %d }, /* %s */"
                 % (a, n, ht, KINDS[kind], cnt, what))
    o.append("};")
    return "\n".join(o) + "\n"


if __name__ == "__main__":
    checks()
    sys.stdout.write(emit())
