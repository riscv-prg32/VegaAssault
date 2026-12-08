#!/usr/bin/env python3
"""Compose Vega Assault's original soundtrack as one 4-channel ProTracker module.

Every melody, chord progression, drum groove and waveform below was written for
this project. Nothing is transcribed from any anime, film, game or recording.

The module holds eight songs that share their patterns and samples. The
cartridge selects a song by rewriting the module's order list (bytes 950..1079)
between `prg32_audio_mod_stop()` and `prg32_audio_mod_play()`, so the eight
songs cost one copy of the instruments instead of eight.

Outputs:
  src/soundtrack.h, src/soundtrack.c   line-commented C data for the cartridge
  build/soundtrack.mod                 the module itself, for any MOD player
  build/soundtrack-preview.wav         an offline stereo render (optional, --wav)

Run: python3 tools/compose_music.py [--wav]
"""
from __future__ import annotations

import argparse
import math
import random
import struct
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

# ---------------------------------------------------------------- periods ---
# ProTracker finetune-0 periods for octaves 1..3 (C-1 .. B-3).
PERIODS = [856, 808, 762, 720, 678, 640, 604, 570, 538, 508, 480, 453,
           428, 404, 381, 360, 339, 320, 302, 285, 269, 254, 240, 226,
           214, 202, 190, 180, 170, 160, 151, 143, 135, 127, 120, 113]
NOTE_NAMES = {'C': 0, 'C#': 1, 'Db': 1, 'D': 2, 'D#': 3, 'Eb': 3, 'E': 4,
              'F': 5, 'F#': 6, 'Gb': 6, 'G': 7, 'G#': 8, 'Ab': 8, 'A': 9,
              'A#': 10, 'Bb': 10, 'B': 11}


def midi(name: str) -> int:
    """'A4' -> 69. Octave numbers follow scientific pitch (C4 = 60)."""
    pitch, octave = name[:-1], int(name[-1])
    return 12 * (octave + 1) + NOTE_NAMES[pitch]


# ---------------------------------------------------------------- samples ---
# Melodic samples are band-limited single cycles. A 32-sample cycle played at
# period 428 (PT C-2) sounds at 3546895/428/32 = 259 Hz, about C4, and a 64-
# sample cycle one octave lower. Finetune +1 (1/8 semitone) corrects the
# remaining 18 cents. So for 32-sample instruments PT C-1..B-3 = MIDI 48..83,
# and for 64-sample instruments PT C-1..B-3 = MIDI 36..71.
RATE_C2 = 3546895 / 428          # 8287 Hz: the playback rate of PT C-2


def clip8(v: float) -> int:
    return max(-127, min(127, int(round(v))))


def cycle(length, harmonics, phase=None):
    """One band-limited cycle from (harmonic, amplitude) pairs, peak 1.0."""
    out = []
    for i in range(length):
        t = i / length
        s = 0.0
        for k, (h, a) in enumerate(harmonics):
            ph = 0.0 if phase is None else phase[k]
            s += a * math.sin(2 * math.pi * (h * t + ph))
        out.append(s)
    peak = max(abs(v) for v in out) or 1.0
    return [v / peak for v in out]


def brass_lead():
    """Bright brass-like attack that mellows into a slowly moving loop."""
    data = []
    attack_cycles, loop_cycles = 14, 8
    for c in range(attack_cycles + loop_cycles):
        if c < attack_cycles:
            bright = 1.0 - 0.45 * c / attack_cycles          # brightness falls
            amp = 0.70 + 0.30 * min(1.0, c / 3)              # quick swell
        else:
            bright = 0.55
            amp = 1.0
        # The loop's 8 cycles sweep a 2nd-harmonic phase once around, so the
        # waveform keeps moving (like a slow chorus) yet loops seamlessly.
        k = c - attack_cycles
        sweep = (k / loop_cycles) if c >= attack_cycles else 0.0
        harm = [(h, (1.0 / h) * (bright ** (h - 1))) for h in range(1, 11)]
        phase = [0.0] * len(harm)
        phase[1] = sweep
        phase[2] = -sweep / 2
        data += [v * amp for v in cycle(32, harm, phase)]
    loop_start = attack_cycles * 32
    return [clip8(v * 104) for v in data], loop_start, loop_cycles * 32


def soft_square():
    """Mellow hollow square for chord arpeggios (odd harmonics, steep roll-off)."""
    harm = [(1, 1.0), (3, 0.30), (5, 0.12), (7, 0.05)]
    one = cycle(32, harm)
    data = []
    for c in range(8):          # a short attack, then the loop's 4 cycles
        amp = 1.0 if c >= 4 else 0.75 + 0.0625 * c
        data += [v * amp for v in one]
    return [clip8(v * 92) for v in data], 4 * 32, 4 * 32


def synth_bass():
    """Round bass: a sawtooth with a sub sine, brighter on the attack."""
    data = []
    for c in range(6):
        bright = 0.85 if c == 0 else (0.7 if c == 1 else 0.55)
        harm = [(1, 1.3)] + [(h, (1.0 / h) * bright ** (h - 1)) for h in range(2, 9)]
        data += cycle(64, harm)
    return [clip8(v * 112) for v in data], 5 * 64, 64


def kick():
    """A pitch-dropping sine with a short click: 0.21 s at 8287 Hz."""
    n = 1740
    out, phase = [], 0.0
    for i in range(n):
        t = i / RATE_C2
        f = 48 + 135 * math.exp(-t * 28)
        phase += 2 * math.pi * f / RATE_C2
        env = math.exp(-t * 13)
        click = math.exp(-t * 900) * 0.6
        out.append((math.sin(phase) * env + click) * 120)
    return [clip8(v) for v in out]


def snare():
    """Filtered noise with a 190 Hz body: 0.17 s at 8287 Hz."""
    rng = random.Random(1977)
    n = 1400
    out, lp, phase = [], 0.0, 0.0
    for i in range(n):
        t = i / RATE_C2
        noise = rng.uniform(-1, 1)
        lp += (noise - lp) * 0.55
        phase += 2 * math.pi * 190 / RATE_C2
        body = math.sin(phase) * math.exp(-t * 40) * 0.7
        out.append((lp * math.exp(-t * 19) + body) * 110)
    return [clip8(v) for v in out]


def hat():
    """Closed hi-hat: high-passed noise, 0.05 s when played at PT C-3."""
    rng = random.Random(1975)
    n = 820
    out, prev = [], 0.0
    for i in range(n):
        t = i / (RATE_C2 * 2)
        noise = rng.uniform(-1, 1)
        high = noise - prev
        prev = noise
        out.append(high * math.exp(-t * 70) * 70)
    return [clip8(v) for v in out]


def even(data):
    return data + [0] if len(data) % 2 else data


# name, data, finetune, volume, loop_start, loop_length (bytes)
lead_d, lead_ls, lead_ll = brass_lead()
arp_d, arp_ls, arp_ll = soft_square()
bass_d, bass_ls, bass_ll = synth_bass()
SAMPLES = [
    ('brass lead', lead_d, 1, 50, lead_ls, lead_ll),
    ('soft square', arp_d, 1, 30, arp_ls, arp_ll),
    ('synth bass', bass_d, 1, 40, bass_ls, bass_ll),
    ('kick', even(kick()), 0, 46, 0, 0),
    ('snare', even(snare()), 0, 44, 0, 0),
    ('hat', even(hat()), 0, 28, 0, 0),
]
S_LEAD, S_ARP, S_BASS, S_KICK, S_SNARE, S_HAT = range(1, 7)

# ----------------------------------------------------------------- songs ---
# Chord qualities give the arpeggio offsets (semitones above the root).
QUALITY = {'m': (3, 7), 'M': (4, 7), '7': (4, 10), 's': (5, 7)}


def chord(text):
    """'Dm' -> (root MIDI note in octave 3, (third, fifth) offsets)."""
    q = text[-1] if text[-1] in QUALITY else 'M'
    name = text[:-1] if text[-1] in QUALITY else text
    return 48 + NOTE_NAMES[name], QUALITY[q]


def melody(text):
    """'A4:2 -:4' -> [(midi or None, rows)]."""
    out = []
    for token in text.split():
        name, rows = token.split(':')
        out.append((None if name == '-' else midi(name), int(rows)))
    return out


# Each song: speed (ticks per row), tempo (BPM), loop flag, then 4-bar
# patterns as (chords[4], melody bars[4], harmony style, bass style, drums).
SONGS = []


def song(name, speed, bpm, loop, *patterns):
    SONGS.append({'name': name, 'speed': speed, 'bpm': bpm, 'loop': loop,
                  'patterns': patterns})


# 0 TITLE - "Prince of Fleed": a D-minor call to arms.
song('title', 6, 132, True,
     ('Dm Bb C A', ['A4:2 A4:1 D5:3 E5:2 F5:8', 'F5:2 F5:1 G5:3 F5:2 D5:8',
                    'E5:2 E5:1 F5:3 G5:2 E5:4 C5:4', 'C#5:4 E5:4 A5:8'],
      'stab', 'half', 'march'),
     ('Dm Dm Bb C', ['D5:6 A4:2 D5:2 E5:2 F5:4', 'E5:2 D5:2 C5:2 D5:10',
                     'Bb4:6 D5:2 F5:4 Bb5:4', 'A5:4 G5:2 F5:2 E5:4 C5:4'],
      'gallop', 'octave', 'rock'),
     ('F C Bb A', ['F5:6 A5:2 Bb5:4 A5:4', 'G5:6 E5:2 C5:8',
                   'D5:3 F5:3 Bb5:2 A5:2 G5:2 F5:4', 'E5:4 C#5:4 A4:4 E5:4'],
      'gallop', 'octave', 'rock'),
     ('Gm A Dm A', ['G5:3 G5:1 Bb5:4 A5:2 G5:2 F5:4', 'E5:3 E5:1 A5:4 G5:2 F5:2 E5:4',
                    'F5:4 E5:2 D5:2 A5:8', 'A5:4 G5:2 E5:2 C#5:4 A4:4'],
      'gallop', 'octave', 'fill'))

# 1 STAGE A - "Spazer Squadron": E-minor flight music for Earth and sky.
song('stage_a', 6, 150, True,
     ('Em C D B', ['E5:3 B4:1 E5:2 F#5:2 G5:4 F#5:2 E5:2', 'G5:3 E5:1 C5:4 E5:4 G5:4',
                   'F#5:3 D5:1 A4:4 D5:2 F#5:2 A5:4', 'B5:8 A5:2 G5:2 F#5:4'],
      'gallop', 'octave', 'rock'),
     ('Em C Am B', ['E5:3 B4:1 E5:2 F#5:2 G5:4 A5:2 B5:2', 'G5:4 E5:2 C5:2 G5:4 E5:4',
                    'A5:3 G5:1 E5:4 C5:2 E5:2 A5:4', 'D#5:4 F#5:4 B5:8'],
      'gallop', 'octave', 'fill'),
     ('G D Em C', ['B5:6 A5:2 G5:4 D5:4', 'A5:6 G5:2 F#5:4 D5:4',
                   'G5:3 F#5:1 E5:4 B4:4 E5:4', 'E5:3 D5:1 C5:4 G5:8'],
      'gallop', 'drive', 'rock'),
     ('Am D B B', ['A5:4 B5:2 A5:2 G5:4 E5:4', 'F#5:4 G5:2 F#5:2 D5:4 A4:4',
                   'B4:2 D#5:2 F#5:2 B5:2 A5:4 F#5:4', 'D#5:8 -:8'],
      'gallop', 'drive', 'fill'))

# 2 STAGE B - "Abyss": a darker C-minor groove for the sea and the tunnels.
song('stage_b', 6, 120, True,
     ('Cm Db Cm Bb', ['C5:6 Eb5:2 G5:8', 'Ab5:6 G5:2 F5:4 Db5:4',
                      'Eb5:6 D5:2 C5:8', 'D5:4 F5:4 Bb5:4 Ab5:4'],
      'pad', 'pulse', 'half'),
     ('Ab Bb Cm G', ['C5:6 Eb5:2 Ab5:8', 'Bb5:6 Ab5:2 G5:4 F5:4',
                     'G5:4 Eb5:4 C5:8', 'B4:4 D5:4 G5:8'],
      'pad', 'pulse', 'half'),
     ('Cm Db Cm Bb', ['-:4 G5:2 Ab5:2 G5:4 Eb5:4', 'F5:4 Ab5:4 Db5:8',
                      'Eb5:2 F5:2 G5:8 Eb5:4', 'D5:4 F5:4 Bb4:8'],
      'gallop', 'pulse', 'rock'),
     ('Ab Bb G G', ['C5:4 Eb5:4 Ab5:4 G5:4', 'F5:4 D5:4 Bb4:4 D5:4',
                    'B4:8 D5:8', 'G5:8 -:8'],
      'gallop', 'pulse', 'fill'))

# 3 BOSS - "Vega Beast": fast A-minor riffs with a driving bass.
song('boss', 5, 150, True,
     ('Am Am Bb Am', ['A4:2 A4:2 C5:2 A4:2 E5:4 D#5:4', 'A4:2 A4:2 C5:2 A4:2 F5:4 E5:4',
                      'Bb4:2 Bb4:2 D5:2 Bb4:2 F5:4 E5:2 D5:2', 'E5:4 C5:4 A4:8'],
      'stab', 'drive', 'fast'),
     ('Am F E E', ['A5:2 G5:2 E5:2 A5:2 G5:2 E5:2 C5:4', 'F5:2 E5:2 C5:2 F5:2 A5:8',
                   'G#5:4 F5:4 E5:4 D5:4', 'B4:4 D5:4 E5:8'],
      'stab', 'drive', 'fill'))

# 4 MOON - "Skull Moon": the final assault.
song('moon', 6, 138, True,
     ('Dm Bb Gm A', ['D5:8 F5:4 A5:4', 'Bb5:8 A5:4 F5:4',
                     'G5:6 A5:2 Bb5:4 G5:4', 'A5:8 E5:4 C#5:4'],
      'gallop', 'octave', 'rock'),
     ('Dm F C A', ['D5:4 E5:2 F5:2 A5:8', 'A5:4 G5:2 F5:2 C5:8',
                   'E5:4 F5:2 G5:2 E5:4 C5:4', 'A4:4 C#5:4 E5:4 A5:4'],
      'gallop', 'octave', 'fill'))

# 5 FANFARE - "Grendizer, Go!": launch and Special Cosmo assembly.
song('fanfare', 6, 120, True,
     ('D D G A', ['A4:2 A4:1 A4:1 D5:4 F#5:4 A5:4', 'A5:6 F#5:2 D5:8',
                  'B4:2 B4:1 B4:1 D5:4 G5:4 B5:4', 'A5:12 E5:4'],
      'stab', 'half', 'march'),
     ('Bm G A D', ['B5:6 A5:2 F#5:4 D5:4', 'G5:6 F#5:2 E5:4 D5:4',
                   'C#5:4 E5:4 A5:4 G5:4', 'F#5:8 D5:8'],
      'gallop', 'octave', 'fill'))

# 6 VICTORY - "Earth Is Safe": a bright F-major send-off.
song('victory', 6, 126, True,
     ('F C Bb C', ['C5:2 F5:2 A5:6 G5:2 F5:4', 'G5:6 E5:2 C5:8',
                   'D5:2 F5:2 Bb5:6 A5:2 G5:4', 'A5:4 G5:4 E5:4 C5:4'],
      'gallop', 'octave', 'rock'),
     ('F Am Bb C', ['F5:6 G5:2 A5:8', 'A5:4 G5:2 E5:2 C5:8',
                    'D5:4 F5:4 Bb5:8', 'A5:4 G5:4 F5:8'],
      'gallop', 'octave', 'fill'))

# 7 GAME OVER - a slow lament that plays once and stops.
song('game_over', 8, 110, False,
     ('Dm Bb Gm A', ['A5:8 F5:8', 'F5:8 D5:8', 'D5:6 C5:2 Bb4:8', 'A4:16'],
      'pad', 'half', 'none'))


# ------------------------------------------------------------ arrangement ---
def empty_pattern():
    return [[[0, None, 0, 0] for _ in range(4)] for _ in range(64)]   # sample, note, fx, param


def put(pat, row, ch, sample=0, note=None, fx=0, param=0):
    cell = pat[row][ch]
    if sample:
        cell[0] = sample
    if note is not None:
        cell[1] = note
    if fx or param:
        cell[2], cell[3] = fx, param


def free_fx(pat, ch, row):
    return pat[row][ch][2] == 0 and pat[row][ch][3] == 0


def arrange_lead(pat, bars):
    for bar, text in enumerate(bars):
        row = bar * 16
        for note, rows in melody(text):
            if row >= 64:
                raise ValueError('melody overflows the pattern')
            if note is None:
                put(pat, row, 0, fx=0xC, param=0)        # a rest: volume 0
            else:
                if not 48 <= note <= 83:
                    raise ValueError(f'lead note {note} outside MIDI 48..83')
                accent = 62 if row % 16 == 0 else (58 if row % 4 == 0 else 54)
                put(pat, row, 0, S_LEAD, note - 48, 0xC, accent)
                # Delayed vibrato on held notes: depth 3, speed 5.
                for r in range(row + 3, row + rows):
                    put(pat, r, 0, fx=0x4, param=0x53)
                if rows >= 8:                              # long notes swell down
                    put(pat, row + rows - 2, 0, fx=0xA, param=0x02)
            row += rows
        if row != (bar + 1) * 16:
            raise ValueError(f'bar {bar} has {row - bar * 16} rows: {text}')


def arrange_harmony(pat, chords, style):
    for bar, text in enumerate(chords.split()):
        root, (third, fifth) = chord(text)
        note = root + 12 - 48                    # octave 4 on the 32-sample square
        arp = (third << 4) | fifth
        base = bar * 16
        if style == 'gallop':
            hits = (0, 3, 4, 6, 8, 11, 12, 14)
        elif style == 'stab':
            hits = (0, 6, 12)
        else:                                    # pad
            hits = (0, 8)
        for r in range(16):
            if r in hits and style == 'stab':
                put(pat, base + r, 1, S_ARP, note, 0xC, 30 if r == 0 else 24)
            elif r in hits:
                put(pat, base + r, 1, S_ARP, note, 0x0, arp)
            elif style == 'stab' and r % 6 in (1, 2):
                put(pat, base + r, 1, fx=0x0, param=arp)
            elif style == 'stab':
                put(pat, base + r, 1, fx=0xA, param=0x04)
            else:
                put(pat, base + r, 1, fx=0x0, param=arp)


def arrange_bass(pat, chords, style):
    for bar, text in enumerate(chords.split()):
        root, (_, fifth) = chord(text)
        low = root - 12 - 36                       # octave 2 on the 64-sample bass
        base = bar * 16
        if style == 'octave':
            for r in range(0, 16, 2):
                put(pat, base + r, 2, S_BASS, low + (12 if r % 4 == 2 else 0))
        elif style == 'drive':
            for r in range(16):
                put(pat, base + r, 2, S_BASS, low + (12 if r in (6, 14) else 0),
                    0xC, 40 if r % 4 == 0 else 30)
        elif style == 'pulse':
            for r in range(0, 16, 2):
                put(pat, base + r, 2, S_BASS, low + (fifth if r == 12 else 0),
                    0xC, 42 if r % 8 == 0 else 32)
        else:                                      # half
            put(pat, base, 2, S_BASS, low)
            put(pat, base + 8, 2, S_BASS, low)
            put(pat, base + 12, 2, S_BASS, low + fifth)


KICK, SNARE, HAT = (S_KICK, 12), (S_SNARE, 12), (S_HAT, 24)   # sample, PT note
GROOVES = {
    'rock':  'K.H.S.H.K.KHS.H.',
    'fill':  'K.H.S.H.K.KHSSSS',
    'march': 'K.SSK.S.K.SSK.SS',
    'half':  'K.H.H.H.S.H.H.HK',
    'fast':  'KHSHKKSHKHSHKKSS',
    'none':  'K...............',
}


def arrange_drums(pat, style, bars=4):
    for bar in range(bars):
        groove = GROOVES[style] if (style != 'fill' or bar == bars - 1) else GROOVES['rock']
        for r, hit in enumerate(groove):
            row = bar * 16 + r
            if hit == 'K':
                put(pat, row, 3, KICK[0], KICK[1])
            elif hit == 'S':
                vol = 44 if groove is not GROOVES['fill'] or r < 12 else 30 + (r - 12) * 5
                put(pat, row, 3, SNARE[0], SNARE[1], 0xC, vol)
            elif hit == 'H':
                put(pat, row, 3, HAT[0], HAT[1], 0xC, 26 if r % 4 == 2 else 18)


def build_patterns():
    patterns, orders = [], []
    for spec in SONGS:
        first = len(patterns)
        for index, (chords, bars, harmony, bass, drums) in enumerate(spec['patterns']):
            pat = empty_pattern()
            arrange_lead(pat, bars)
            arrange_harmony(pat, chords, harmony)
            arrange_bass(pat, chords, bass)
            arrange_drums(pat, drums)
            if index == 0:
                # Song start: speed and tempo on row 0 (bass and drums have no
                # row-0 effects), then pans at the first free rows:
                # lead slightly left, chords right, bass and drums centred.
                pat[0][2][2:] = [0xF, spec['speed']]
                pat[0][3][2:] = [0xF, spec['bpm']]
                for ch, pan in ((0, 0x60), (1, 0xB0), (2, 0x80), (3, 0x88)):
                    rows = [r for r in range(1, 64) if free_fx(pat, ch, r)]
                    # A busy chord channel gives up one arpeggio tick on row 1.
                    pat[rows[0] if rows else 1][ch][2:] = [0x8, pan]
            patterns.append(pat)
        spec['orders'] = list(range(first, len(patterns)))
        orders.append(spec['orders'])
    return patterns


# ---------------------------------------------------------------- writing ---
def encode_cell(sample, note, fx, param):
    period = 0 if note is None else PERIODS[note]
    return bytes([(sample & 0xF0) | ((period >> 8) & 0x0F), period & 0xFF,
                  ((sample & 0x0F) << 4) | (fx & 0x0F), param & 0xFF])


def write_module(patterns):
    header = bytearray(b'VEGA ASSAULT OST'.ljust(20, b'\0'))
    for name, data, finetune, volume, loop_start, loop_len in SAMPLES:
        if loop_len == 0:
            ls, ll = 0, 1
        else:
            ls, ll = loop_start // 2, loop_len // 2
        header += name.encode().ljust(22, b'\0')
        header += struct.pack('>HBBHH', len(data) // 2, finetune & 0x0F, volume, ls, ll)
    for _ in range(31 - len(SAMPLES)):
        header += bytes(22) + struct.pack('>HBBHH', 0, 0, 0, 0, 1)
    first = SONGS[0]['orders']
    highest = len(patterns) - 1
    header += bytes([len(first), 0])
    # Unused order entries name the highest pattern so that every song keeps
    # the same pattern count, and therefore the same sample offsets.
    header += bytes(first + [highest] * (128 - len(first)))
    header += b'M.K.'
    assert len(header) == 1084
    body = bytearray()
    for pat in patterns:
        for row in pat:
            for sample, note, fx, param in row:
                body += encode_cell(sample, note, fx, param)
    samples = bytearray()
    for _, data, *_ in SAMPLES:
        samples += bytes((v + 256) % 256 for v in data)
    return bytes(header + body + samples)


def write_c(module: bytes, patterns):
    h = ['// EDUCATIONAL: Generated by tools/compose_music.py; declares the original ProTracker soundtrack.',
         '#pragma once',
         '// EDUCATIONAL: Generated by tools/compose_music.py; fixed-width integers describe module bytes.',
         '#include <stdint.h>']
    def hed(comment, line):
        h.extend([f'// EDUCATIONAL: {comment}', line])
    hed('Total module size in bytes: header, all patterns and all samples.',
        f'#define SOUNDTRACK_SIZE {len(module)}u')
    hed('Number of songs that share this module through order-list rewriting.',
        f'#define SOUNDTRACK_SONGS {len(SONGS)}')
    hed('Longest order list of any song; each row of soundtrack_orders has this width.',
        f'#define SOUNDTRACK_MAX_ORDERS {max(len(s["orders"]) for s in SONGS)}')
    hed('Pattern used to pad unused order entries so the pattern count never changes.',
        f'#define SOUNDTRACK_PAD_PATTERN {len(patterns) - 1}')
    for i, s in enumerate(SONGS):
        hed(f'Song {i} ({s["name"]}) index for music_play().', f'#define SONG_{s["name"].upper()} {i}')
    hed('Mutable module bytes: the cartridge rewrites bytes 950..1079 to choose a song.',
        'extern uint8_t soundtrack_mod[SOUNDTRACK_SIZE];')
    hed('Per-song order lists (pattern numbers), padded with SOUNDTRACK_PAD_PATTERN.',
        'extern const uint8_t soundtrack_orders[SOUNDTRACK_SONGS][SOUNDTRACK_MAX_ORDERS];')
    hed('Per-song order-list lengths written to module byte 950.',
        'extern const uint8_t soundtrack_lengths[SOUNDTRACK_SONGS];')
    hed('Per-song loop flags: 1 restarts the song, 0 plays it once (game over).',
        'extern const uint8_t soundtrack_loops[SOUNDTRACK_SONGS];')
    width = max(len(s['orders']) for s in SONGS)
    c = []
    def ced(comment, line):
        c.extend([f'// EDUCATIONAL: {comment}', line])
    ced('Generated by tools/compose_music.py: original melodies and synthesized instruments.',
        '#include "soundtrack.h"')
    rows = []
    for s in SONGS:
        rows.append('{' + ','.join(str(v) for v in s['orders'] + [len(patterns) - 1] * (width - len(s['orders']))) + '}')
    ced('Each row lists one song\'s patterns in play order.',
        'const uint8_t soundtrack_orders[SOUNDTRACK_SONGS][SOUNDTRACK_MAX_ORDERS]={' + ','.join(rows) + '};')
    ced('Song lengths in orders.',
        'const uint8_t soundtrack_lengths[SOUNDTRACK_SONGS]={' + ','.join(str(len(s['orders'])) for s in SONGS) + '};')
    ced('Loop flags passed as PRG32_AUDIO_MOD_LOOP.',
        'const uint8_t soundtrack_loops[SOUNDTRACK_SONGS]={' + ','.join('1' if s['loop'] else '0' for s in SONGS) + '};')
    ced('Not const: the order list is rewritten while no song plays; the engine only reads it.',
        'uint8_t soundtrack_mod[SOUNDTRACK_SIZE]={')
    pattern_end = 1084 + 1024 * len(patterns)
    for i in range(0, len(module), 32):
        if i < 1084:
            what = 'Module header: title, 31 sample headers, song length, order list and M.K. tag.'
        elif i < pattern_end:
            what = f'Pattern {(i - 1084) // 1024} data: 64 rows x 4 channels x 4 bytes (sample, period, effect).'
        else:
            what = 'Signed 8-bit instrument samples synthesized by tools/compose_music.py.'
        ced(what, ' ' + ','.join(str(b) for b in module[i:i + 32]) + ',')
    ced('Close the module initializer.', '};')
    (ROOT / 'src/soundtrack.h').write_text('\n'.join(h) + '\n')
    (ROOT / 'src/soundtrack.c').write_text('\n'.join(c) + '\n')


# --------------------------------------------------------- offline render ---
def render(module: bytes, song_index: int, seconds: float, rate=22050):
    """A small reference renderer of the effects this soundtrack uses.

    It follows docs/software/audio_engine.md#mod-playback (PAL periods,
    nearest-sample reads, 8xx pans) closely enough to check levels and
    balance; it is not the firmware player.
    """
    spec = SONGS[song_index]
    orders = spec['orders']
    npat = SOUNDTRACK_PATTERNS
    sample_base = 1084 + 1024 * npat
    heads, offset = [], sample_base
    for i in range(31):
        h = module[20 + i * 30: 50 + i * 30]
        length, fine, vol, ls, ll = struct.unpack('>HBBHH', h[22:30])
        heads.append((offset, length * 2, fine, vol, ls * 2, ll * 2))
        offset += length * 2
    sine = [0, 24, 49, 74, 97, 120, 141, 161, 180, 197, 212, 224, 235, 244, 250, 253,
            255, 253, 250, 244, 235, 224, 212, 197, 180, 161, 141, 120, 97, 74, 49, 24]
    ch = [dict(s=0, pos=0.0, per=0, base=0, vol=0, pan=(-32 if c in (0, 3) else 32),
               vpos=0, vib=0, arp=0, slide=0) for c in range(4)]
    speed, bpm = 6, 125
    out = []
    order, row, tick = 0, 0, 0
    total = int(seconds * rate)
    acc = 0.0
    while len(out) < total:
        if tick == 0:
            pat = orders[order]
            for c in range(4):
                o = 1084 + pat * 1024 + row * 16 + c * 4
                b0, b1, b2, b3 = module[o:o + 4]
                smp = (b0 & 0xF0) | (b2 >> 4)
                per = ((b0 & 0x0F) << 8) | b1
                fx, prm = b2 & 0x0F, b3
                st = ch[c]
                st['arp'] = st['slide'] = st['vib'] = 0
                if smp:
                    st['s'] = smp
                    st['vol'] = heads[smp - 1][3]
                if per:
                    fine = heads[st['s'] - 1][2] if st['s'] else 0
                    fine = fine - 16 if fine > 7 else fine
                    st['base'] = per * 2 ** (-fine / 96)
                    st['per'] = st['base']
                    st['pos'] = 0.0
                    st['vpos'] = 0
                if fx == 0xC:
                    st['vol'] = min(64, prm)
                elif fx == 0xF and prm:
                    if prm < 32:
                        speed = prm
                    else:
                        bpm = prm
                elif fx == 0x8:
                    st['pan'] = prm // 2 - 64
                elif fx == 0x0 and prm:
                    st['arp'] = prm
                elif fx == 0xA:
                    st['slide'] = (prm >> 4) or -(prm & 0x0F)
                elif fx == 0x4:
                    st['vib'] = prm
        else:
            for st in ch:
                if st['slide']:
                    st['vol'] = max(0, min(64, st['vol'] + st['slide']))
                if st['vib']:
                    depth, spd = st['vib'] & 0x0F, st['vib'] >> 4
                    st['vpos'] = (st['vpos'] + 4 * spd) & 255
                    mag = sine[(st['vpos'] // 4) % 32] * depth / 128
                    st['per'] = st['base'] + (mag if st['vpos'] < 128 else -mag)
        for st in ch:
            if st['arp']:
                k = tick % 3
                semis = 0 if k == 0 else (st['arp'] >> 4 if k == 1 else st['arp'] & 0x0F)
                st['per'] = st['base'] * 2 ** (-semis / 12)
            elif not st['vib']:
                st['per'] = st['base']
        tick_len = 2.5 / bpm
        acc += tick_len * rate
        n = int(acc)
        acc -= n
        for _ in range(n):
            left = right = 0.0
            for st in ch:
                if not st['s'] or not st['per']:
                    continue
                off, length, _, _, ls, ll = heads[st['s'] - 1]
                p = int(st['pos'])
                if p >= length:
                    if ll > 2:
                        st['pos'] = ls + (st['pos'] - ls) % ll
                        p = int(st['pos'])
                    else:
                        continue
                v = module[off + p]
                v = v - 256 if v > 127 else v
                v = v * 256 * st['vol'] / 64
                lg = (64 - st['pan']) / 128
                rg = (64 + st['pan']) / 128
                left += v * lg
                right += v * rg
                st['pos'] += 3546895 / st['per'] / rate
                if ll > 2 and st['pos'] >= ls + ll:
                    st['pos'] -= ll
            out.append((left * 0.55, right * 0.55))
        tick += 1
        if tick >= speed:
            tick = 0
            row += 1
            if row >= 64:
                row = 0
                order += 1
                if order >= len(orders):
                    if not spec['loop']:
                        break
                    order = 0
    return out


SOUNDTRACK_PATTERNS = 0


def main():
    global SOUNDTRACK_PATTERNS
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--wav', action='store_true', help='also render build/soundtrack-preview.wav')
    args = parser.parse_args()
    patterns = build_patterns()
    SOUNDTRACK_PATTERNS = len(patterns)
    module = write_module(patterns)
    (ROOT / 'build').mkdir(exist_ok=True)
    (ROOT / 'build/soundtrack.mod').write_bytes(module)
    write_c(module, patterns)
    sample_bytes = sum(len(s[1]) for s in SAMPLES)
    print(f'songs={len(SONGS)} patterns={len(patterns)} sample_bytes={sample_bytes} module_bytes={len(module)}')
    if args.wav:
        frames = []
        for index in range(len(SONGS)):
            frames += render(module, index, 12.0)
            frames += [(0.0, 0.0)] * 5512
        peak = max(max(abs(l), abs(r)) for l, r in frames) or 1
        print(f'preview peak={peak:.0f} of 32767')
        with wave.open(str(ROOT / 'build/soundtrack-preview.wav'), 'wb') as w:
            w.setnchannels(2)
            w.setsampwidth(2)
            w.setframerate(22050)
            w.writeframes(b''.join(struct.pack('<hh', max(-32767, min(32767, int(l))),
                                               max(-32767, min(32767, int(r)))) for l, r in frames))


if __name__ == '__main__':
    main()
