#!/usr/bin/env python3
"""Generate the VRX sound effects (D-SND-1..4). Pure synthesis, no recordings.

  python tools/gen_sfx.py                 writes assets/sounds/ (pc, saturn, manifest.csv)
  python tools/gen_sfx.py --preview DIR   also writes listening demos, made from the
                                          Saturn data with the SCSP's pitch steps

Needs numpy and scipy. Output is the same on every run (fixed seeds).

Loops are built on a circle: every filter is applied in the frequency domain
over exactly one loop, so the last sample runs into the first one.
"""
import argparse
import csv
import os
import struct
import zlib

import numpy as np
from scipy import signal

SR = 44100
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
OUT = os.path.join(ROOT, "assets", "sounds")
GUARD = 4          # samples after the end, for the SCSP's interpolation
PEAK = 0.94        # full-scale peak of every file

SOUNDS = []        # filled by add()


def rng_for(name):
    return np.random.default_rng(zlib.crc32(name.encode()))


# ---------------------------------------------------------------- helpers

def cfilter(x, gain):
    """Filter a loop with a (complex) response gain(f), circularly."""
    f = np.fft.rfftfreq(len(x), 1 / SR)
    return np.fft.irfft(np.fft.rfft(x) * gain(f), len(x))


def band(lo, hi, order=2):
    """Smooth band-pass magnitude; lo or hi may be None."""
    def g(f):
        r = np.ones_like(f)
        if lo:
            r = r / np.sqrt(1 + (lo / np.maximum(f, 1e-3)) ** (2 * order))
        if hi:
            r = r / np.sqrt(1 + (f / hi) ** (2 * order))
        return r
    return g


def reson(f, f0, q):
    """Resonator response, peak gain 1."""
    s = 1j * f / f0
    return (s / q) / (1 + s / q + s * s)


def noise(n, rng, lo=None, hi=None, order=2):
    """Band-limited noise that loops, RMS 1."""
    x = cfilter(rng.standard_normal(n), band(lo, hi, order))
    x -= x.mean()
    return x / np.sqrt(np.mean(x * x))


def add_at(x, i, g, circular):
    """Mix g into x at sample i, wrapping round when circular."""
    if circular:
        np.add.at(x, (int(i) + np.arange(len(g))) % len(x), g)
    else:
        i = int(i)
        m = min(len(g), len(x) - i)
        if m > 0:
            x[i:i + m] += g[:m]


def ping(freq, decay, amp=1.0, phase=0.0, length=None, attack=0.0003):
    """Decaying sine; decay is the time constant in seconds."""
    t = np.arange(int((length or decay * 7) * SR)) / SR
    return amp * np.sin(2 * np.pi * freq * t + phase) * np.exp(-t / decay) \
        * np.minimum(1, t / attack)


def rms(x):
    return float(np.sqrt(np.mean(x * x)))


def limit(x, target_rms):
    """Scale to target_rms with a soft knee so that peaks stay below PEAK."""
    x = x - x.mean()
    g = target_rms / rms(x)
    for _ in range(30):                     # tanh lowers the RMS: iterate
        y = PEAK * np.tanh(g * x / PEAK)
        g *= target_rms / rms(y)
    y -= y.mean()
    return y * min(1.0, PEAK / np.abs(y).max())


def fade(x, a=0.0005, r=0.02):
    """Start and end at zero."""
    x = x.copy()
    na, nr = max(2, int(a * SR)), max(2, int(r * SR))
    x[:na] *= np.linspace(0, 1, na)
    x[-nr:] *= np.cos(np.linspace(0, np.pi / 2, nr)) ** 2
    x[-1] = 0
    return x


def add(name, x, rate, loop, use, gain_db, base_rpm=None):
    SOUNDS.append(dict(name=name, x=x, rate=rate, loop=loop, use=use,
                       gain_db=gain_db, base_rpm=base_rpm))


# ---------------------------------------------------------------- engines

# The owner wanted lower engines (D-SND-5). The game's rpm is turned into a
# "sound rpm" before anything else: 800 -> 706, 3600 -> 2303, 6500 -> 3957.
# Every engine rpm in this file and in the manifest is a sound rpm. The same
# numbers are in engine/audio/vrx_sound.c.
def sound_rpm(rpm):
    return rpm * 146 / 256 + 250


# angle = firing angle in degrees of the 720-degree cycle, amp = strength of
# that cylinder. The saloon is an even four; the buggy is a flat four with
# unequal, short pipes, which is what makes it burble and rasp.
CARS = {
    "saloon": dict(angle=[0, 180, 360, 540], amp=[1.0, .90, 1.04, .94],
                   jitter=.05, reso=[(70, 1.6, 1.0), (155, 2.2, .9), (350, 2.5, .55),
                                     (780, 3, .26), (1700, 3, .09)],
                   pipe=.0070, refl=-.35, hiss=.12, drive=1.3, top=3600, bark=1600),
    "buggy": dict(angle=[0, 207, 360, 566], amp=[1.0, .62, .92, .70],
                  jitter=.13, reso=[(85, 1.8, 1.0), (195, 2.5, 1.0), (440, 3, .8),
                                    (1000, 3, .48), (2100, 3, .24)],
                  pipe=.0043, refl=-.5, hiss=.24, drive=2.0, top=5500, bark=2300),
}


def engine(car, times, amps, n, rng, load=1.0):
    """Exhaust pulses at `times` (s) through the car's pipe, on a circle of n."""
    c = CARS[car]
    f = np.fft.rfftfreq(n, 1 / SR)
    train = np.zeros(len(f), complex)
    for t, a in zip(times, amps):
        train += a * np.exp(-2j * np.pi * f * t)
    pulse = 1 / ((1 + 1j * f / 260) * (1 + 1j * f / 1800))    # blowdown pulse
    body = sum(g * reson(f, f0, q) for f0, q, g in c["reso"])
    pipe = 1 / (1 - c["refl"] * np.exp(-2j * np.pi * f * c["pipe"]) * band(None, 1500)(f))
    top = band(None, c["top"] * (.55 + .45 * load), 2)(f) * band(45, None, 2)(f)
    bark = (1 + 1j * f / 170) / (1 + 1j * f / c["bark"])      # an open pipe radiates highs better
    x = np.fft.irfft(train * pulse * body * pipe * bark * top, n)
    env = np.fft.irfft(train / (1 + 1j * f / 90), n)          # gas noise follows the pulses
    x /= rms(x)
    env = np.maximum(env, 0) / rms(env)
    x += c["hiss"] * load * env * noise(n, rng, 700, c["top"])
    x = np.tanh(c["drive"] * (x + .15)) / c["drive"]          # hot exhaust, uneven halves
    return cfilter(x, band(30, c["top"] * 1.3, 2))


def firings(car, cycles, rng):
    """Crank position (in cycles) and strength of every firing in the loop."""
    c = CARS[car]
    pos, amp = [], []
    for k in range(cycles):
        for a, s in zip(c["angle"], c["amp"]):
            pos.append(k + a / 720 + rng.normal(0, .02 * c["jitter"]))
            amp.append(s * (1 + rng.normal(0, c["jitter"])))
    return np.array(pos), np.array(amp)


def engine_loop(name, car, rpm, cycles, rate, load, use, gain_db, cut=None):
    rng = rng_for(name)
    ns = round(cycles * 120 / rpm * rate)                     # Saturn samples in the loop
    n = ns * (SR // rate)
    real_rpm = cycles * 120 * rate / ns
    pos, amp = firings(car, cycles, rng)
    if cut:                                                   # spark off for part of each group
        group, on = cut
        phase = (pos % group) / group
        amp = np.where(phase < on, amp, .10)
        amp = np.where((phase < .10), amp * 1.35, amp)        # bang as it fires again
    x = engine(car, pos / cycles * n / SR, amp, n, rng, load)
    add(name, limit(x, .30), rate, True, use, gain_db, real_rpm)


def engine_shift(name, car, use, gain_db):
    """Lift, one crackle in the exhaust, then the bark as the drive returns."""
    rng = rng_for(name)
    dur = .32
    n = int(dur * SR)
    t = np.arange(n) / SR
    rpm = np.interp(t, [0, .10, .15, .32], [sound_rpm(v) for v in (5500, 4300, 3950, 3700)])
    load = np.interp(t, [0, .025, .11, .135, .20, .32], [.8, .12, .10, 1.25, .9, .7])
    crank = np.cumsum(rpm / 120) / SR
    pos, amp = firings(car, int(crank[-1]) + 1, rng)
    keep = (pos > crank[0]) & (pos < crank[-1])
    times = np.interp(pos[keep], crank, t)
    pad = n + SR // 4                                         # room for the ring-out
    x = engine(car, times, amp[keep] * np.interp(times, t, load), pad, rng)[:n]
    crackle = noise(n, rng, 300, 3500) * np.exp(-((t - .065) / .008) ** 2)
    x = x / rms(x) + (1.4 if car == "buggy" else .8) * crackle
    add(name, fade(limit(x, .27), .003, .05), 22050, False, use, gain_db)


def engines():
    for car, label in (("saloon", "Saloon"), ("buggy", "Buggy")):
        p = "eng_" + car
        engine_loop(p + "_idle", car, 760, 4, 11025, .35, label + " engine, idle", -9)
        engine_loop(p + "_low", car, 1450, 5, 11025, .7, label + " engine, low revs", -6)
        engine_loop(p + "_mid", car, 2400, 8, 22050, .9, label + " engine, middle revs", -5)
        engine_loop(p + "_high", car, 3500, 11, 22050, 1, label + " engine, high revs", -4)
        engine_loop(p + "_limit", car, 3957, 9, 22050, 1,
                    label + " engine bouncing off the rev limiter", -4, cut=(3, .58))
        engine_shift(p + "_shift", car, label + " gear-shift blip", -6)
        engine_loop("opp_" + car, car, 2400, 6, 11025, .6,
                    "Opponent %s engine, one loop for all revs, Doppler pitch" % car, -8)


# ---------------------------------------------------------------- road surfaces

def grains(n, rng, per_s, flo, fhi, dlo, dhi, spread=1.0):
    """Many small stone knocks scattered round the loop."""
    x = np.zeros(n)
    for _ in range(int(per_s * n / SR)):
        f = flo * (fhi / flo) ** rng.random()
        d = dlo * (dhi / dlo) ** rng.random()
        a = np.exp(rng.normal(0, spread))
        add_at(x, rng.integers(n), ping(f, d, a, rng.uniform(0, 6.28)), True)
    return x / rms(x)


def swell(n, rng, lo, hi, depth):
    """Slow random loudness change, always positive."""
    return np.exp(depth * noise(n, rng, lo, hi))


def surfaces():
    # asphalt squeal: three tyres, each a stick-slip saw with a wandering pitch
    name = "skid_asphalt"
    r = rng_for(name)
    n = int(.8 * SR)
    x = np.zeros(n)
    for f0, a in ((760, 1.0), (905, .75), (1130, .45)):
        wob = 1 + .022 * noise(n, r, 3, 25) + .008 * noise(n, r, 40, 160)
        ph = np.cumsum(wob)
        ph *= round(f0 * n / SR) / ph[-1]                     # whole cycles in the loop
        v = sum(np.sin(2 * np.pi * h * ph + h * h * .7) / h ** 1.15 for h in range(1, 10))
        x += a * v * swell(n, r, 3, 30, .28)
    x = x / rms(x) + .38 * noise(n, r, 900, 6500) * swell(n, r, 5, 40, .3)
    x = cfilter(x, lambda f: band(350, 7500)(f) * (1 + 1.2 * abs(reson(f, 1750, 2))))
    add(name, limit(x, .30), 22050, True, "Tyres sliding on asphalt", -7)

    name = "skid_mud"
    r = rng_for(name)
    n = int(.8 * SR)
    x = noise(n, r, 110, 800) * swell(n, r, 8, 45, .55)
    x += .45 * noise(n, r, 700, 3200) * swell(n, r, 12, 70, .8)
    x += .35 * grains(n, r, 60, 180, 700, .006, .018)
    add(name, limit(x, .29), 11025, True, "Tyres sliding on mud or dirt", -7)

    name = "skid_gravel"
    r = rng_for(name)
    n = int(.8 * SR)
    x = grains(n, r, 900, 1300, 6500, .0012, .005, .8)
    x += .55 * noise(n, r, 900, 6000) * swell(n, r, 10, 60, .5)
    x += .45 * noise(n, r, 90, 420) * swell(n, r, 6, 30, .4)
    add(name, limit(x, .27), 22050, True, "Tyres sliding on loose gravel", -8)

    name = "roll_grass"
    r = rng_for(name)
    n = int(.8 * SR)
    x = noise(n, r, 1400, 6500) * swell(n, r, 14, 60, .55)    # blades brushing the car
    x += .8 * noise(n, r, 70, 260) * swell(n, r, 5, 22, .45)  # bumpy ground
    x += .3 * noise(n, r, 350, 1200)
    add(name, limit(x, .27), 22050, True, "Driving through grass", -9)

    name = "roll_dirt"
    r = rng_for(name)
    n = int(.8 * SR)
    x = noise(n, r, 70, 380) * swell(n, r, 6, 28, .45)
    x += .55 * grains(n, r, 170, 700, 4200, .002, .007, 1.0)  # stones under the floor
    x += .22 * noise(n, r, 800, 4000) * swell(n, r, 10, 50, .4)
    add(name, limit(x, .28), 11025, True, "Driving on gravel or dirt", -9)

    name = "mud_splash"
    r = rng_for(name)
    n = int(.9 * SR)
    x = noise(n, r, 160, 1000) * swell(n, r, 5, 25, .6)
    x += .6 * noise(n, r, 1500, 6000) * swell(n, r, 9, 50, .8)
    b = np.zeros(n)
    for _ in range(50):                                       # bubbles: short rising chirps
        d = r.uniform(.012, .035)
        t = np.arange(int(d * SR)) / SR
        f0 = r.uniform(280, 900)
        g = np.sin(2 * np.pi * (f0 * t + f0 * 18 * t * t)) * np.sin(np.pi * t / d) ** 2
        add_at(b, r.integers(n), g * np.exp(r.normal(0, .5)), True)
    x += .7 * b / rms(b)
    add(name, limit(x, .28), 22050, True, "Driving through the mud patch", -7)


# ---------------------------------------------------------------- hits

def thump(n, f_hi, f_lo, decay, sweep=.03):
    t = np.arange(n) / SR
    f = f_lo + (f_hi - f_lo) * np.exp(-t / sweep)
    return np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / decay)


def thud(n, r, hi, decay):
    """Dull knock without a pitch: a short burst of low noise."""
    t = np.arange(n) / SR
    x = noise(n, r, 70, hi) * np.minimum(1, t / .002) * np.exp(-t / decay)
    return x / np.abs(x).max()


def crunch(n, r, lo, hi, decay, bursts, span):
    """Folding metal: noise broken into a few irregular bursts."""
    t = np.arange(n) / SR
    env = np.exp(-t / decay)
    for _ in range(bursts):
        t0 = span * r.random() ** 1.5
        env += r.uniform(.3, .9) * np.where(t >= t0, np.exp(-(t - t0) / (decay * .35)), 0) \
            * np.exp(-t0 / span)
    x = noise(n, r, lo, hi) * env
    return x / np.abs(x).max()


def modes(n, r, freqs, decay, tilt=.5, start=0.0):
    """Ringing sheet metal: inharmonic modes, the high ones die first."""
    x = np.zeros(n)
    for i, f in enumerate(freqs):
        g = ping(f * r.uniform(.985, 1.015), decay * (freqs[0] / f) ** .5,
                 (freqs[0] / f) ** tilt, r.uniform(0, 6.28))
        add_at(x, start * SR, g, False)
    return x / np.abs(x).max()


PANEL = [185, 297, 431, 610, 884, 1230, 1790, 2440]
RAIL = [342, 561, 835, 1190, 1665, 2290, 3120, 4050]


def hits():
    def shot(name, dur, rate, use, gain, build, level):
        r = rng_for(name)
        n = int(dur * rate) * (SR // rate)
        add(name, fade(limit(build(n, r), level), .0004, dur * .25), rate, False, use, gain)

    shot("hit_car_light", .24, 22050, "Car against car, light", -6, lambda n, r:
         .6 * thump(n, 210, 120, .03) + .5 * thud(n, r, 500, .035) + .9 * crunch(n, r, 400, 4500, .022, 2, .05)
         + .45 * modes(n, r, PANEL[1:], .05), .19)
    shot("hit_car_heavy", .60, 22050, "Car against car, heavy", -2, lambda n, r:
         .7 * thump(n, 170, 68, .08) + .6 * thud(n, r, 450, .09) + 1.5 * crunch(n, r, 250, 5500, .075, 9, .24)
         + .55 * modes(n, r, PANEL, .13) + .3 * modes(n, r, PANEL[2:], .08, start=.09), .20)
    shot("hit_wall_light", .32, 22050, "Car against the barrier, light", -6, lambda n, r:
         .5 * thump(n, 190, 110, .03) + .6 * crunch(n, r, 700, 6000, .018, 2, .05)
         + .8 * modes(n, r, RAIL, .085), .17)
    shot("hit_wall_heavy", .75, 22050, "Car against the barrier, heavy", -2, lambda n, r:
         .7 * thump(n, 150, 60, .09) + .6 * thud(n, r, 400, .09) + 1.2 * crunch(n, r, 300, 6500, .07, 7, .2)
         + .85 * modes(n, r, RAIL, .20) + .4 * modes(n, r, RAIL[1:], .10, start=.11)
         + .4 * modes(n, r, PANEL, .12), .19)

    shot("land_soft", .28, 11025, "Landing after a small jump", -7, lambda n, r:
         .5 * thump(n, 180, 82, .04) + .9 * thud(n, r, 380, .045) + .45 * crunch(n, r, 150, 1500, .03, 1, .04), .22)
    shot("land_hard", .48, 11025, "Landing after a big jump", -3, lambda n, r:
         .7 * thump(n, 200, 62, .07) + .9 * thud(n, r, 420, .07) + .8 * crunch(n, r, 150, 2600, .05, 4, .12)
         + .3 * modes(n, r, PANEL[1:6], .06, start=.02)
         + .4 * np.roll(thump(n, 140, 75, .05), int(.13 * SR))
         * (np.arange(n) >= int(.13 * SR)), .22)

    def bottom(n, r):
        t = np.arange(n) / SR
        scrape = noise(n, r, 900, 5000) * swell(n, r, 40, 160, .5) \
            * np.minimum(1, t / .015) * np.exp(-t / .07)
        return .8 * thump(n, 260, 130, .03) + .9 * modes(n, r, [236, 418, 743, 1270, 2110], .05) \
            + .5 * modes(n, r, [310, 655, 1120, 1890], .035, start=.035) + .16 * scrape
    shot("bottom_out", .28, 22050, "Suspension hitting its stop", -4, bottom, .18)


# ---------------------------------------------------------------- tones

def tone(freq, dur, harm, attack=.003, release=.02, decay=None, vib=0.0):
    t = np.arange(int(dur * SR)) / SR
    ph = 2 * np.pi * freq * t + vib * np.sin(2 * np.pi * 5.5 * t) * np.minimum(1, t / .3)
    x = sum(a * np.sin(h * ph) for h, a in harm.items() if h * freq < 9500)
    e = np.minimum(1, t / attack) * np.minimum(1, (dur - t) / release)
    return x * e * (np.exp(-t / decay) if decay else 1)


def midi(m):
    return 440 * 2 ** ((m - 69) / 12)


BEEP = {1: 1, 2: .25, 3: .3, 5: .1}
BRASS = {h: 1 / h ** 1.1 for h in range(1, 13)}
BELL = {1: 1, 2: .35, 3: .12, 4.01: .22, 6.8: .06}
SQUARE = {h: 1 / h for h in range(1, 20, 2)}


def tones():
    def seq(name, dur, rate, use, gain, notes, level):
        """notes: (start s, length s, midi note, harmonics, amp, decay)"""
        x = np.zeros(int(dur * rate) * (SR // rate))
        for t0, d, m, h, a, dec in notes:
            add_at(x, t0 * SR, a * tone(midi(m), d, h, decay=dec), False)
        add(name, fade(limit(x, level), .001, .01), rate, False, use, gain)

    seq("count_beep", .20, 11025, "3, 2 and 1", -6, [(0, .19, 79, BEEP, 1, None)], .42)
    seq("count_go", .60, 11025, "GO", -4, [(0, .59, 91, BEEP, 1, .45)], .36)

    # finish: G C E G, then a held C major with a leading turn
    n = []
    for t0, d, m in ((0, .11, 67), (.12, .11, 72), (.24, .11, 76), (.36, .26, 79),
                     (.64, .11, 77), (.76, .11, 79), (.88, .80, 84)):
        n += [(t0, d, m, BRASS, 1, None), (t0, d, m - 12, BRASS, .45, None)]
    n += [(.88, .80, m, BRASS, .5, None) for m in (76, 79)] + [(.88, .80, 48, BRASS, .6, None)]
    seq("finish_jingle", 1.7, 22050, "Crossing the finish line", -4, n, .27)

    seq("best_lap", .75, 22050, "New best lap", -5,
        [(0, .3, 83, BELL, .8, .10), (.08, .3, 88, BELL, .9, .12),
         (.16, .58, 91, BELL, .9, .20), (.24, .50, 95, BELL, 1, .20)], .24)

    seq("menu_move", .045, 22050, "Menu cursor moves", -10, [(0, .044, 86, BEEP, 1, .012)], .24)
    seq("menu_select", .17, 22050, "Menu choice taken", -7,
        [(0, .06, 79, BEEP, 1, .05), (.055, .11, 86, BEEP, 1, .05)], .28)
    seq("menu_back", .16, 22050, "Menu back", -8,
        [(0, .06, 81, BEEP, 1, .05), (.055, .10, 74, BEEP, 1, .045)], .28)
    seq("menu_locked", .24, 11025, "Locked menu entry", -8,
        [(0, .09, 45, SQUARE, 1, None), (0, .09, 46, SQUARE, .6, None),
         (.12, .115, 45, SQUARE, 1, None), (.12, .115, 46, SQUARE, .6, None)], .40)


# ---------------------------------------------------------------- weather

def weather():
    """Last in the bank, so that every older sample keeps its place."""
    name = "rain"
    r = rng_for(name)
    n = int(.78 * SR)
    x = noise(n, r, 500, 5200, 1)                             # the hiss of all the far drops
    x += .30 * noise(n, r, 120, 500)                          # and their weight
    x += .55 * grains(n, r, 420, 1500, 6500, .0008, .003, .7)  # near ones, on the car
    add(name, limit(x, .24), 22050, True, "Rain falling, while it rains", -13)


# ---------------------------------------------------------------- output

def to_rate(x, rate, loop):
    if rate == SR:
        return x
    k = SR // rate
    if loop:                                                  # exact: drop the high bins
        ns = len(x) // k
        X = np.fft.rfft(x)[:ns // 2 + 1] / k
        f = np.arange(len(X)) / (ns / 2)
        X *= np.clip((1 - f) / .08, 0, 1)                     # gentle top, no ringing
        return np.fft.irfft(X, ns)
    return signal.resample_poly(x, 1, k)[:len(x) // k]


def write_wav(path, x, rate, loop):
    d = np.round(np.clip(x, -1, 1) * 32767).astype("<i2").tobytes()
    body = b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 1, 1, rate, rate * 2, 2, 16)
    body += b"data" + struct.pack("<I", len(d)) + d
    if loop:                                                  # loop points for samplers
        body += b"smpl" + struct.pack("<I9I", 60, 0, 0, 10 ** 9 // rate, 60, 0, 0, 0, 1, 0)
        body += struct.pack("<6I", 0, 0, 0, len(x) - 1, 0, 0)
    with open(path, "wb") as f:
        f.write(b"RIFF" + struct.pack("<I", len(body)) + body)


def scsp_pitch(rate):
    """SCSP pitch register (OCT << 11 | FNS) for a playback rate in Hz."""
    octave = int(np.floor(np.log2(rate / SR)))
    fns = int(round((rate / SR / 2.0 ** octave - 1) * 1024))
    if fns == 1024:
        octave, fns = octave + 1, 0
    return (octave & 15) << 11 | fns


BANK_NOTE = "/* Written by tools/gen_sfx.py; do not edit. */\n"


def write_bank(rows):
    """The C side: sample numbers, the table, and the list of data files."""
    d = os.path.join(ROOT, "engine", "audio")
    os.makedirs(d, exist_ok=True)
    offset, table, files = 0, "", ""
    for r in rows:
        k = r["saturn_rpm_k"] or 0
        table += "    { %6du, %5du, %5du, %5du, %5du, %3du }, /* %s */\n" % (
            offset, r["saturn_lsa"], r["saturn_lea"], r["saturn_rate_hz"] * 65536 // SR,
            k, round(-r["mix_gain_db"] * 8 / 3), r["name"])
        files += '    ".incbin \\"" VRX_SOUND_DIR "/%s.pcm\\"\\n" \\\n' % r["name"]
        offset += r["saturn_bytes"]
    with open(os.path.join(d, "vrx_sound_bank.h"), "w", newline="\n") as f:
        f.write("#ifndef VRX_AUDIO_VRX_SOUND_BANK_H\n#define VRX_AUDIO_VRX_SOUND_BANK_H\n\n" + BANK_NOTE)
        f.write("""
/* The Saturn samples (signed 8-bit mono), one after the other. Both
 * platforms play these (D-SND-6). */

#include <stdint.h>

typedef enum vrx_sfx {
""")
        f.write("".join("    VRX_SFX_%s,\n" % r["name"].upper() for r in rows))
        f.write("""    VRX_SFX_COUNT
} vrx_sfx;

typedef struct vrx_sound_sample {
    uint32_t offset;   /* bytes into the bank, a multiple of 4 */
    uint16_t lsa, lea; /* loop start and end (samples; end not played). A
                        * one-shot loops on its silent last samples */
    uint32_t inc;      /* natural speed, 0x10000 = 44100 Hz */
    uint32_t rpm_k;    /* engines: speed = (sound rpm * rpm_k) >> 12 */
    uint8_t atten;     /* mix level, SCSP steps of 0.375 dB */
} vrx_sound_sample;

""")
        f.write("#define VRX_SOUND_BANK_BYTES %du\n\n" % offset)
        f.write("extern const vrx_sound_sample vrx_sound_samples[VRX_SFX_COUNT];\n")
        f.write("extern const int8_t vrx_sound_bank[]; /* vrx_sound_data.c */\n\n#endif\n")
    with open(os.path.join(d, "vrx_sound_bank.c"), "w", newline="\n") as f:
        f.write(BANK_NOTE + '\n#include "audio/vrx_sound_bank.h"\n\n')
        f.write("const vrx_sound_sample vrx_sound_samples[VRX_SFX_COUNT] = {\n" + table + "};\n")
    with open(os.path.join(d, "vrx_sound_files.h"), "w", newline="\n") as f:
        f.write(BANK_NOTE + "#define VRX_SOUND_FILES \\\n" + files.rstrip(" \\\n") + "\n")


def build():
    for d in ("pc", "saturn"):
        os.makedirs(os.path.join(OUT, d), exist_ok=True)
        for old in os.listdir(os.path.join(OUT, d)):
            os.remove(os.path.join(OUT, d, old))
    engines(); surfaces(); hits(); tones(); weather()
    rows = []
    for s in SOUNDS:
        y = to_rate(s["x"], s["rate"], s["loop"])
        y = y * min(1.0, PEAK / np.abs(y).max())
        q = np.round(y * 127).astype(np.int8)
        if not s["loop"]:
            q[-1] = 0
        s["pcm"] = q
        tail = q[:GUARD] if s["loop"] else np.zeros(GUARD, np.int8)
        raw = np.concatenate([q, tail])
        raw = np.concatenate([raw, np.zeros(-len(raw) % 4, np.int8)])
        write_wav(os.path.join(OUT, "pc", s["name"] + ".wav"), s["x"], SR, s["loop"])
        raw.tofile(os.path.join(OUT, "saturn", s["name"] + ".pcm"))
        rows.append(dict(
            name=s["name"], use=s["use"], type="loop" if s["loop"] else "one-shot",
            length_ms=round(1000 * len(q) / s["rate"], 1),
            saturn_rate_hz=s["rate"], saturn_bits=8, saturn_samples=len(q),
            saturn_lsa=0 if s["loop"] else len(q) - 1,
            saturn_lea=len(q) if s["loop"] else len(q) + 3, saturn_pitch_reg="0x%04X" % scsp_pitch(s["rate"]),
            saturn_bytes=len(raw),
            base_rpm=round(s["base_rpm"], 2) if s["base_rpm"] else "",
            saturn_rpm_k=round(s["rate"] / SR / s["base_rpm"] * 2 ** 28) if s["base_rpm"] else "",
            mix_gain_db=s["gain_db"],
            pc_rate_hz=SR, pc_bits=16, pc_samples=len(s["x"]),
            pc_loop_start=0 if s["loop"] else "", pc_loop_end=len(s["x"]) if s["loop"] else "",
            pc_bytes=os.path.getsize(os.path.join(OUT, "pc", s["name"] + ".wav"))))
    with open(os.path.join(OUT, "manifest.csv"), "w", newline="") as f:
        w = csv.DictWriter(f, rows[0].keys(), lineterminator="\n")
        w.writeheader()
        w.writerows(rows)
    write_bank(rows)
    total = sum(r["saturn_bytes"] for r in rows)
    print("%d sounds, Saturn total %d bytes (%.1f KB) of 524288" % (len(rows), total, total / 1024))


# ---------------------------------------------------------------- listening demos

PREV_FPS = 60


def scsp_play(name, rate, gain):
    """Play Saturn data like an SCSP slot: rate and gain hold one value per
    1/60 s, pitch is rounded to OCT/FNS steps, linear interpolation."""
    s = next(s for s in SOUNDS if s["name"] == name)
    q = s["pcm"].astype(float) / 128
    spf = SR // PREV_FPS
    reg = [scsp_pitch(max(200.0, v)) for v in rate]
    hz = np.array([SR * 2.0 ** (((g >> 11) ^ 8) - 8) * (1 + (g & 1023) / 1024) for g in reg])
    pos = np.concatenate([[0], np.cumsum(np.repeat(hz / SR, spf))[:-1]])
    g = np.interp(np.arange(len(pos)) / spf, np.arange(len(gain)), gain)
    n = len(q)
    if s["loop"]:
        i = np.floor(pos).astype(int)
        a, b = q[i % n], q[(i + 1) % n]
    else:
        qq = np.concatenate([q, [0, 0]])
        i = np.minimum(np.floor(pos).astype(int), n)
        a, b = qq[i], qq[i + 1]
    return (a + (b - a) * (pos - np.floor(pos))) * g


# Crossfade corners, the same numbers as in engine/audio/vrx_sound.c
XFADE = [(950, 1250), (1700, 2050), (2700, 3100)]   # sound rpm


def engine_weights(rpm):
    w = np.zeros((4, len(rpm)))
    k = [np.clip((rpm - a) / (b - a), 0, 1) for a, b in XFADE]
    up = [np.sin(v * np.pi / 2) for v in k]
    dn = [np.cos(v * np.pi / 2) for v in k]
    w[0], w[1], w[2], w[3] = dn[0], up[0] * dn[1], up[1] * dn[2], up[2]
    return w


def db(x):
    return 10 ** (x / 20)


def info(name):
    return next(s for s in SOUNDS if s["name"] == name)


def engine_mix(car, rpm, vol):
    rpm = sound_rpm(rpm)
    out = 0
    for part, w in zip(("idle", "low", "mid", "high"), engine_weights(rpm)):
        s = info("eng_%s_%s" % (car, part))
        out = out + scsp_play(s["name"], s["rate"] * rpm / s["base_rpm"], w * vol * db(s["gain_db"]))
    return out


def shot(name, gain=1.0):
    s = info(name)
    k = int(np.ceil(len(s["pcm"]) / s["rate"] * PREV_FPS)) + 2
    return scsp_play(name, np.full(k, float(s["rate"])), np.full(k, db(s["gain_db"]) * gain))


def drive(car):
    """Idle, two revs, then 1st to 4th gear with shifts, then the limiter."""
    rpm, vol, shifts, limit_at = [], [], [], None
    for r0, r1, sec, v in ((900, 900, 1.5, .8), (900, 4500, .5, 1), (4500, 1000, .9, .55),
                           (1000, 5200, .5, 1), (5200, 900, 1.1, .55), (900, 900, .7, .8)):
        rpm += list(np.linspace(r0, r1, int(sec * PREV_FPS))); vol += [v] * int(sec * PREV_FPS)
    r0 = 1200.0
    for ratio, nxt, sec in ((10.5, 7.0, 1.7), (7.0, 5.25, 2.2), (5.25, 3.5, 2.6)):
        rpm += list(np.linspace(r0, 5500, int(sec * PREV_FPS))); vol += [1] * int(sec * PREV_FPS)
        r0 = 5500 * nxt / ratio
        shifts.append(len(rpm))
        rpm += list(np.linspace(5500, r0, 8)); vol += [1] * 8
    rpm += list(np.linspace(r0, 6500, 210)); vol += [1] * 210
    limit_at = len(rpm)
    for k in shifts:                                          # the loops duck under the blip
        vol[k:k + 18] = np.interp(range(18), [0, 11, 17], [.2, .2, 1])
    x = engine_mix(car, np.array(rpm), np.array(vol, float))
    x = np.concatenate([x, np.zeros(SR * 2)])
    spf = SR // PREV_FPS
    for k in shifts:
        add_at(x, k * spf, shot("eng_%s_shift" % car), False)
    s = info("eng_%s_limit" % car)
    add_at(x, limit_at * spf, scsp_play(s["name"], np.full(90, float(s["rate"])),
                                        np.full(90, db(s["gain_db"]))), False)
    return np.stack([x, x])


def pass_by(car, v_rel, k_doppler=1 / 128):
    """An opponent going past at v_rel m/s, 3 m to the side, stereo."""
    t = np.arange(-2.5, 2.5, 1 / PREV_FPS)
    z = v_rel * t
    d = np.sqrt(z * z + 9)
    closing = -np.gradient(d, t)
    s = info("opp_" + car)
    rate = s["rate"] * sound_rpm(4600) / s["base_rpm"] * (1 + closing * k_doppler)
    gain = db(s["gain_db"]) * 1.6 * np.minimum(1, 4 / d)
    pan = .5 + .5 * 3 / d * .8
    x = scsp_play(s["name"], rate, gain)
    p = np.interp(np.arange(len(x)) / (SR // PREV_FPS), np.arange(len(pan)), pan)
    return np.stack([x * np.sqrt(1 - p), x * np.sqrt(p)])


def preview(path):
    os.makedirs(path, exist_ok=True)
    gap = np.zeros((2, SR // 3))

    def save(name, parts):
        x = np.concatenate([p if p.ndim == 2 else np.stack([p, p]) for q in parts for p in (q, gap)], 1)
        x = np.clip(x * min(1, .95 / np.abs(x).max()), -1, 1)
        d = np.round(x.T * 32767).astype("<i2").tobytes()
        with open(os.path.join(path, name + ".wav"), "wb") as f:
            f.write(b"RIFF" + struct.pack("<I", 36 + len(d)) + b"WAVEfmt "
                    + struct.pack("<IHHIIHH", 16, 1, 2, SR, SR * 4, 4, 16)
                    + b"data" + struct.pack("<I", len(d)) + d)

    save("1_engine_saloon", [drive("saloon")])
    save("2_engine_buggy", [drive("buggy")])
    save("3_opponents_passing", [pass_by(c, v) for c in ("saloon", "buggy") for v in (12, 45)])
    tour = []
    for s in SOUNDS:
        if s["name"].startswith(("eng_", "opp_")):
            continue
        if s["loop"]:
            k = 90
            tour.append(scsp_play(s["name"], np.full(k, float(s["rate"])),
                                  db(s["gain_db"]) * np.interp(np.arange(k), [0, 8, 80, 89], [0, 1, 1, 0])))
        elif s["name"] == "count_beep":
            tour += [np.concatenate([shot(s["name"]), np.zeros(int(.4 * SR))]) for _ in range(3)]
        else:
            tour.append(shot(s["name"]))
    save("4_all_other_effects", tour)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--preview", metavar="DIR")
    a = ap.parse_args()
    build()
    if a.preview:
        preview(a.preview)
