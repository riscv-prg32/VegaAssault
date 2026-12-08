#!/usr/bin/env python3
"""Synthesize Vega Assault's original sound effects into audio/*.raw.

Each effect is computed from oscillators, noise and envelopes written for this
project (no recordings). Samples are unsigned 8-bit at 11025 Hz; the cartridge
plays them at pitch 512 (half the engine's 22050 Hz rate) and flags them for
the engine's linear interpolation, which smooths the 2x upsampling.

Run: python3 tools/generate_sfx.py   (then ./build.sh repacks build/audio.block)
"""
from __future__ import annotations

import json
import math
import random
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RATE = 11025
INTERPOLATE = 4          # PRG32_AUDIO_SAMPLE_INTERPOLATE


def to_u8(values, gain=1.0):
    peak = max(abs(v) for v in values) or 1.0
    scale = 118 * gain / peak
    return bytes(max(0, min(255, int(round(128 + v * scale)))) for v in values)


def fade(values, ms=6):
    """Short linear fade-out so a one-shot sample never ends with a click."""
    n = min(len(values), int(RATE * ms / 1000))
    for i in range(n):
        values[-1 - i] *= i / n
    return values


def screw_crusher():
    """A spinning, downward-chirping blast: square + ring modulation."""
    out, ph, ring = [], 0.0, 0.0
    n = int(RATE * 0.16)
    for i in range(n):
        t = i / RATE
        f = 1500 * math.exp(-t * 9) + 260
        ph += f / RATE
        ring += 55 / RATE
        sq = 1.0 if (ph % 1.0) < 0.5 else -1.0
        tri = 4 * abs((ph % 1.0) - 0.5) - 1
        env = math.exp(-t * 22) * min(1.0, t * 900)
        out.append((0.6 * sq + 0.4 * tri) * (0.65 + 0.35 * math.sin(2 * math.pi * ring)) * env)
    return to_u8(fade(out), 0.9)


def double_harken():
    """Two metallic blades: a noisy swish with inharmonic ringing partials."""
    rng = random.Random(7)
    out, lp = [], 0.0
    n = int(RATE * 0.2)
    partials = (1180, 1710, 2630)
    for i in range(n):
        t = i / RATE
        noise = rng.uniform(-1, 1)
        lp += (noise - lp) * (0.15 + 0.5 * min(1.0, t * 8))
        sweep = math.sin(math.pi * min(1.0, t / 0.2)) ** 2
        ring = sum(math.sin(2 * math.pi * p * t) for p in partials) / 3
        out.append(lp * sweep * 0.7 + ring * math.exp(-t * 11) * 0.5)
    return to_u8(fade(out), 0.85)


def space_thunder():
    """An electric discharge: buzzy saw bursts, crackle and a falling zap."""
    rng = random.Random(1975)
    out, ph = [], 0.0
    n = int(RATE * 0.42)
    for i in range(n):
        t = i / RATE
        f = 95 + 900 * math.exp(-t * 6)
        ph += f / RATE
        saw = 2 * (ph % 1.0) - 1
        crackle = rng.uniform(-1, 1) if rng.random() < 0.35 else 0.0
        gate = 1.0 if (int(t * 38) % 3) else 0.55
        env = math.exp(-t * 5.5) * min(1.0, t * 400)
        out.append((0.65 * saw + 0.5 * crackle) * gate * env)
    return to_u8(fade(out, 15), 1.0)


def explosion():
    """Low rumble plus a decaying burst of brown noise."""
    rng = random.Random(1978)
    out, brown, lp, ph = [], 0.0, 0.0, 0.0
    n = int(RATE * 0.46)
    for i in range(n):
        t = i / RATE
        brown = max(-1.0, min(1.0, brown + rng.uniform(-0.18, 0.18)))
        lp += (rng.uniform(-1, 1) - lp) * max(0.05, 0.6 * math.exp(-t * 6))
        ph += (60 + 70 * math.exp(-t * 12)) / RATE
        thump = math.sin(2 * math.pi * ph) * math.exp(-t * 9)
        env = math.exp(-t * 6.5) * min(1.0, t * 600)
        out.append((0.55 * brown + 0.45 * lp) * env + 0.7 * thump)
    return to_u8(fade(out, 20), 1.0)


def hit():
    """A short metallic clank for damaged armour."""
    out = []
    n = int(RATE * 0.09)
    for i in range(n):
        t = i / RATE
        s = (math.sin(2 * math.pi * 820 * t) + 0.7 * math.sin(2 * math.pi * 1347 * t)
             + 0.4 * math.sin(2 * math.pi * 2210 * t))
        out.append(s * math.exp(-t * 45))
    return to_u8(fade(out), 0.8)


def docking():
    """Transformation: a mechanical clunk, then a rising servo whir and lock chime."""
    out, ph = [], 0.0
    n = int(RATE * 0.42)
    for i in range(n):
        t = i / RATE
        clunk = math.sin(2 * math.pi * 110 * t) * math.exp(-t * 30)
        f = 300 + 900 * min(1.0, t / 0.28)
        ph += f / RATE
        whir = (1.0 if (ph % 1.0) < 0.3 else -0.6) * 0.35 * (1 if t < 0.29 else 0)
        chime = 0.0
        if t > 0.27:
            u = t - 0.27
            chime = (math.sin(2 * math.pi * 1568 * u) + 0.5 * math.sin(2 * math.pi * 2093 * u)) * math.exp(-u * 18)
        out.append(clunk + whir + 0.6 * chime)
    return to_u8(fade(out, 10), 0.9)


def power_up():
    """Rising major arpeggio (C-E-G-C) with soft square tones."""
    out = []
    notes = (523.25, 659.25, 783.99, 1046.5)
    step = int(RATE * 0.05)
    for k, f in enumerate(notes):
        for i in range(step if k < 3 else step * 2):
            t = i / RATE
            sq = 1.0 if (f * t) % 1.0 < 0.5 else -1.0
            sine = math.sin(2 * math.pi * f * t)
            out.append((0.45 * sq + 0.55 * sine) * math.exp(-t * (8 if k == 3 else 14)))
    return to_u8(fade(out, 10), 0.75)


def alarm():
    """Boss warning: two alternating tones, like a base klaxon."""
    out = []
    n = int(RATE * 0.45)
    for i in range(n):
        t = i / RATE
        f = 660 if int(t / 0.11) % 2 == 0 else 494
        tri = 4 * abs((f * t) % 1.0 - 0.5) - 1
        env = min(1.0, t * 200) * (1.0 if t < 0.4 else (0.45 - t) / 0.05)
        out.append(tri * env)
    return to_u8(fade(out), 0.7)


def enemy_shot():
    """A soft, quick laser blip for hostile fire."""
    out, ph = [], 0.0
    n = int(RATE * 0.07)
    for i in range(n):
        t = i / RATE
        ph += (900 - 5000 * t) / RATE
        out.append(math.sin(2 * math.pi * ph) * math.exp(-t * 30))
    return to_u8(fade(out), 0.55)


EFFECTS = [
    ('shot.raw', screw_crusher),
    ('harken.raw', double_harken),
    ('thunder.raw', space_thunder),
    ('boom.raw', explosion),
    ('hit.raw', hit),
    ('dock.raw', docking),
    ('power.raw', power_up),
    ('alarm.raw', alarm),
    ('eshot.raw', enemy_shot),
]


def main():
    audio = ROOT / 'audio'
    for old in audio.glob('*.raw'):
        old.unlink()
    samples = []
    total = 0
    for name, make in EFFECTS:
        data = make()
        (audio / name).write_bytes(data)
        samples.append({'file': name, 'base_note': 60, 'loop': False, 'flags': INTERPOLATE})
        total += len(data)
    config = {'_comment': 'Generated by tools/generate_sfx.py: original 11025 Hz unsigned 8-bit sound '
                          'effects, played at pitch 512 with engine interpolation. Music is the MOD '
                          'module in src/soundtrack.c.',
              'samples': samples, 'instruments': [], 'tracks': []}
    (audio / 'audio.json').write_text(json.dumps(config, indent=2) + '\n')
    print(f'effects={len(EFFECTS)} bytes={total}')


if __name__ == '__main__':
    main()
