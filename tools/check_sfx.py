#!/usr/bin/env python3
"""Check the files in assets/sounds against manifest.csv (D-SND-4).

Reads the written files only, shares no code with gen_sfx.py. Prints one line
per sound and exits 1 on a failure. It measures; it cannot tell whether a
sound is a good one.

  seam   jump from the last loop sample to the first, against the 99.9 %
         largest jump inside the loop: about 1 or less means no click
  snr    8-bit data against the 16-bit PC file brought to the same rate
  cent   spectral centroid, the "brightness" in Hz
"""
import csv
import os
import sys
import wave

import numpy as np
from scipy import signal

D = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "sounds")
SOUND_RAM = 512 * 1024


def seam(x):
    inside = np.abs(np.diff(x))
    return abs(x[0] - x[-1]) / max(np.percentile(inside, 99.9), 1e-9)


def main():
    bad, total = [], 0
    rows = list(csv.DictReader(open(os.path.join(D, "manifest.csv"))))
    print("%-18s %7s %6s %6s %5s %5s %6s %6s %5s %6s  %s" % (
        "name", "ms", "bytes", "peak", "clip", "rms", "seamPC", "seamSS", "snr", "cent", "note"))
    for r in rows:
        name, loop = r["name"], r["type"] == "loop"
        fail = lambda why: bad.append("%s: %s" % (name, why))
        with wave.open(os.path.join(D, "pc", name + ".wav")) as w:
            if (w.getnchannels(), w.getsampwidth(), w.getframerate()) != (1, 2, 44100):
                fail("PC format")
            pc = np.frombuffer(w.readframes(w.getnframes()), "<i2") / 32768
        raw = np.fromfile(os.path.join(D, "saturn", name + ".pcm"), np.int8)
        n, rate = int(r["saturn_samples"]), int(r["saturn_rate_hz"])
        ss, guard = raw[:n] / 128, raw[n:n + 4]
        total += len(raw)

        if len(raw) != int(r["saturn_bytes"]) or len(raw) % 4 or n > 65535:
            fail("Saturn size")
        if len(pc) != int(r["pc_samples"]) or abs(len(pc) / 44100 - n / rate) > 1e-3:
            fail("length")
        clip = max(np.sum(np.abs(pc) >= .999), np.sum(np.abs(raw.astype(int)) >= 127))
        if clip:
            fail("clipping")
        if abs(pc.mean()) > .01 or abs(ss.mean()) > .012:
            fail("DC offset")
        if loop:
            a, b = seam(pc), seam(ss)
            if a > 1.2 or b > 1.2:
                fail("loop seam")
            if not np.array_equal(guard, raw[:4]):
                fail("guard samples")
        else:
            a = b = float("nan")
            if abs(pc[0]) > .01 or abs(pc[-1]) > .001 or raw[n - 1] or guard.any():
                fail("does not start and end at zero")

        k = 44100 // rate
        ref = np.tile(pc, 3) if loop else pc
        ref = signal.resample_poly(ref, 1, k)
        ref = ref[n:2 * n] if loop else ref[:n]
        m = min(len(ref), n)
        f0 = np.fft.rfft(ref[:m]); f1 = np.fft.rfft(ss[:m])
        low = slice(1, int(m * .42))                 # below the converter's top roll-off
        g = np.real(np.vdot(f0[low], f1[low])) / np.sum(abs(f0[low]) ** 2)
        snr = 10 * np.log10(np.sum(abs(g * f0[low]) ** 2) / np.sum(abs(f1[low] - g * f0[low]) ** 2))
        if snr < 25:
            fail("8-bit version differs from the PC file")

        p = abs(np.fft.rfft(ss)) ** 2
        f = np.fft.rfftfreq(n, 1 / rate)
        cent = np.sum(p * f) / np.sum(p)
        note = ""
        if r["base_rpm"] and loop:                   # crank rate from the file against the manifest
            rpm = float(r["base_rpm"])
            cyc = n / rate * rpm / 120
            if abs(cyc - round(cyc)) > 1e-3:
                fail("not a whole number of engine cycles")
            fire = rpm / 30
            i = np.arange(1, len(p))
            on = np.abs(f[i] / (fire / 4) - np.round(f[i] / (fire / 4))) < .05
            note = "fires at %.1f Hz, %.0f%% of energy on engine orders" % (
                fire, 100 * p[1:][on].sum() / p[1:].sum())
            if p[1:][on].sum() < .5 * p[1:].sum():
                fail("engine pitch does not match base_rpm")
        print("%-18s %7s %6d %6.2f %5d %5.2f %6.2f %6.2f %5.1f %6.0f  %s" % (
            name, r["length_ms"], len(raw), abs(pc).max(), clip, np.sqrt(np.mean(ss ** 2)),
            a, b, snr, cent, note))
    print("Saturn total %d bytes, %.1f KB; %.1f KB of 512 KB free" % (
        total, total / 1024, (SOUND_RAM - total) / 1024))
    for b in bad:
        print("FAIL", b)
    print("%d sounds, %d failures" % (len(rows), len(bad)))
    return bool(bad)


if __name__ == "__main__":
    sys.exit(main())
