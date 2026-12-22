#!/usr/bin/env python3
"""Paint the race sky (D-SKY-1): blue with white clouds, all the way round.

  python tools/gen_sky.py      writes assets/sky/sky.png and assets/sky/saturn/sky.bin

Needs numpy and Pillow. Output is the same on every run (fixed seeds).

The picture is 1024x256: 1024 columns are one full turn of the camera, so the
right edge runs into the left one, and the bottom row stands on the horizon.
With the chase camera about the lower 110 rows are on the screen.

sky.bin is what the Saturn's VDP2 reads, big-endian, no header:
  2048 bytes     256 colours of 16 bits (RGB1555), then zeros to a full sector
  262144 bytes   the picture, one byte per pixel, never colour 0 (transparent)
"""
import os

import numpy as np
from PIL import Image

W, H = 1024, 256
S = 2                       # painted at twice the size
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets",
                   "sky")
rng = np.random.default_rng(1998)


def noise(cells_x, cells_y, octaves, gain=0.55):
    """Fractal value noise, 0..1 or so, that repeats in x."""
    w, h = W * S, H * S
    total, amp, norm = np.zeros((h, w), np.float32), 1.0, 0.0
    for _ in range(octaves):
        grid = rng.random((cells_y + 2, cells_x), dtype=np.float32)
        x = np.arange(w) * cells_x / w
        y = np.arange(h) * cells_y / h
        ix, iy = x.astype(int), y.astype(int)
        fx, fy = (x - ix).astype(np.float32), (y - iy).astype(np.float32)
        fx, fy = fx * fx * (3 - 2 * fx), (fy * fy * (3 - 2 * fy))[:, None]
        jx = (ix + 1) % cells_x
        a = grid[iy][:, ix] * (1 - fx) + grid[iy][:, jx] * fx
        b = grid[iy + 1][:, ix] * (1 - fx) + grid[iy + 1][:, jx] * fx
        total += amp * (a * (1 - fy) + b * fy)
        norm += amp
        amp *= gain
        cells_x, cells_y = cells_x * 2, cells_y * 2
    return total / norm


def smooth(lo, hi, x):
    t = np.clip((x - lo) / (hi - lo), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    return a + (b - a) * t[..., None]


def sky():
    """Pale at the horizon, deep blue overhead. rgb 0..1."""
    up = 1 - np.arange(H * S, dtype=np.float32) / (H * S - 1)  # 0 = horizon
    stops = [0, 0.10, 0.30, 0.60, 1.0]
    rgb = np.array([[186, 216, 240], [150, 198, 238], [92, 158, 228],
                    [48, 112, 205], [26, 74, 168]], np.float32) / 255
    line = np.stack([np.interp(up, stops, rgb[:, c]) for c in range(3)], 1)
    return np.repeat(line[:, None, :], W * S, 1).astype(np.float32)


def cirrus(img):
    n = noise(5, 9, 6, 0.6)
    y = np.arange(H * S)[:, None] / S
    a = smooth(0.52, 0.80, n) * smooth(170, 60, y) * 0.55
    return mix(img, np.array([0.93, 0.96, 1.0], np.float32), a)


def blur(a, r):
    """Box blur of 2r+1 pixels, twice; repeats in x."""
    for _ in range(2):
        for axis, mode in ((0, "edge"), (1, "wrap")):
            pad = [(0, 0), (0, 0)]
            pad[axis] = (r + 1, r)
            c = np.cumsum(np.pad(a, pad, mode=mode), axis, dtype=np.float64)
            n = c.shape[axis]
            a = ((np.take(c, range(2 * r + 1, n), axis) -
                  np.take(c, range(0, n - 2 * r - 1), axis)) /
                 (2 * r + 1)).astype(np.float32)
    return a


def cumulus(img, clouds, haze):
    """Heaps of balls melted together, with a flat base, roughened by noise
    and lit from the upper left. clouds: (centre x, base y, width, height)."""
    w, h = W * S, H * S
    melt = np.zeros((h, w), np.float32)          # sum of exp(6 * ball)
    base, tall = np.zeros((h, w), np.float32), np.ones((h, w), np.float32)
    fine = noise(64, 16, 5, 0.62) - 0.5
    coarse = noise(28, 9, 5, 0.55) - 0.5
    warp_x, warp_y = noise(40, 10, 5) - 0.5, noise(40, 10, 5) - 0.5
    yy = np.arange(h, dtype=np.float32)[:, None]
    for cx, by, cw, ch in clouds:
        cx, by, cw, ch = cx * S, by * S, cw * S, ch * S
        for _ in range(int(20 + cw / S / 3)):
            u = np.clip(rng.normal(0, 0.38), -0.78, 0.78)
            crown = (1 - u * u) ** 0.9           # how high the heap is here
            r = ch * rng.uniform(0.20, 0.38) * (0.45 + 0.55 * crown)
            px = cx + u * cw / 2
            py = by - r * 0.5 - rng.random() * max(ch * crown - 1.5 * r, 0)
            x0 = int(px - 2 * r)
            cols = np.arange(x0, int(px + 2 * r)) % w
            y0, y1 = max(int(py - 2 * r), 0), min(int(py + 2 * r), h)
            box = np.ix_(np.arange(y0, y1), cols)
            dx = np.arange(x0, x0 + len(cols), dtype=np.float32)[None] - px
            dx = (dx + warp_x[box] * r * 1.6) / r
            dy = (yy[y0:y1] - py + warp_y[box] * r * 1.6) / r
            z = (1 - dx * dx - dy * dy) * (0.6 + 0.4 * r / (0.38 * ch))
            melt[box] += np.exp(6 * np.maximum(z, -2)) - np.exp(-12.0)
            base[box], tall[box] = by, ch
    body = np.log(np.maximum(melt, 1e-5)) / 6    # 0 = the edge of one ball
    body -= np.clip((yy - base + 3 * coarse * S) / (0.14 * tall), 0, 6)
    alpha = smooth(-0.05, 0.42, body + 1.0 * fine + 0.5 * coarse)
    # Slope of the melted heap, over the size of a ball and over a detail's.
    lump = np.clip(body, -0.3, 1.2) + 0.8 * coarse + 0.45 * fine
    slope = 0
    for r, weight in ((2, 0.8), (5, 1.6)):
        soft = blur(lump, r)
        gx = np.roll(soft, -1, 1) - np.roll(soft, 1, 1)
        gy = np.gradient(soft, axis=0) * 2
        slope = slope + weight * r * (0.55 * gx + 0.85 * gy)
    height = np.clip((base - yy) / tall, 0, 1)
    light = np.clip(0.36 + 0.55 * height + 0.42 * np.tanh(slope * 0.8), 0, 1)
    shade = np.array([[142, 164, 196], [200, 214, 233], [255, 255, 255]],
                     np.float32) / 255
    rgb = np.stack([np.interp(light, [0.10, 0.42, 0.78], shade[:, c])
                    for c in range(3)], 2).astype(np.float32)
    rgb = mix(rgb, np.array([0.82, 0.90, 0.97], np.float32),
              np.full((h, w), haze, np.float32))
    return mix(img, rgb, alpha * (1 - 0.35 * haze))


def row_of(count, base, spread, width, ratio, gap=0.75):
    """Clouds round the whole turn at uneven steps."""
    step = W / count
    out = []
    for i in range(count):
        cw = width * rng.uniform(0.6, 1.35)
        out.append(((i + rng.uniform(0, gap)) * step,
                    base + rng.uniform(-spread, spread), cw,
                    cw * ratio * rng.uniform(0.8, 1.25)))
    return out


def paint():
    img = cirrus(sky())
    for clouds, haze in (
            (row_of(26, 247, 3, 40, 0.24), 0.55),            # far away
            (row_of(12, 224, 8, 76, 0.34), 0.22),
            (row_of(6, 178, 13, 140, 0.36, 0.5), 0.0),
            (row_of(4, 92, 16, 190, 0.32, 0.5), 0.0)):
        # Neighbours may overlap: every other one is painted on top.
        img = cumulus(img, clouds[::2], haze)
        img = cumulus(img, clouds[1::2], haze)
    haze = np.repeat(smooth(236, 256, np.arange(H * S) / S)[:, None], W * S, 1)
    img = mix(img, np.array([0.76, 0.87, 0.95], np.float32), haze * 0.6)
    img = img.reshape(H, S, W, S, 3).mean((1, 3))
    return np.clip(img * 255, 0, 255)


def to_palette(img):
    """255 colours the Saturn can show (5 bits each), ordered dither. The
    dither repeats every 4 pixels, so the ends still meet."""
    bayer = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9],
                      [15, 7, 13, 5]], np.float32)
    d = (np.tile(bayer, (H // 4, W // 4)) + 0.5) / 16
    five = np.clip(np.floor(img / 255 * 31 + d[..., None]), 0, 31).astype(int)
    code = five[..., 0] | five[..., 1] << 5 | five[..., 2] << 10
    colors, index, count = np.unique(code, return_inverse=True,
                                     return_counts=True)
    index = index.reshape(H, W)
    keep = np.sort(np.argsort(-count, kind="stable")[:255])
    rgb = np.stack([colors & 31, colors >> 5 & 31, colors >> 10], 1)
    far = ((rgb[:, None] - rgb[keep][None]) ** 2 * [3, 4, 2]).sum(2)
    return colors[keep], far.argmin(1)[index] + 1, len(colors)


def main():
    colors, pixels, wanted = to_palette(paint())
    cram = np.zeros(1024, ">u2")
    cram[1:1 + len(colors)] = 0x8000 | colors
    os.makedirs(os.path.join(OUT, "saturn"), exist_ok=True)
    with open(os.path.join(OUT, "saturn", "sky.bin"), "wb") as f:
        f.write(cram.tobytes() + pixels.astype(np.uint8).tobytes())
    five = np.stack([cram & 31, cram >> 5 & 31, cram >> 10 & 31], 1)[:256]
    rgb = (five.astype(int) * 255 // 31).astype(np.uint8)
    Image.fromarray(rgb[pixels]).save(os.path.join(OUT, "sky.png"))
    print(f"{len(colors)} colours of {wanted}")


if __name__ == "__main__":
    main()
