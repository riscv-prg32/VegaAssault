# Audio Architecture

Version 2.0 uses two PRG32 audio facilities side by side:
- **Music**: one original ProTracker-format module played by the firmware's MOD player on the music bus.
- **Sound effects**: nine original one-shot samples in the cartridge's AUD0 block, played on the SFX bus with stereo pan.

Everything is generated from source by two scripts. No recording, sampled instrument or transcription is used.

## Observed PRG32 behaviour (ABI 1.17, December 2026)

- `prg32_audio_mod_play(data, size, flags)` plays a 4-channel `M.K.` module from cartridge memory. `PRG32_AUDIO_MOD_LOOP` restarts it at the end; without the flag it stops. Supported effects include 0xy arpeggio, 4xy vibrato, Axy volume slide, Cxx volume, Fxx speed/tempo and 8xx pan. Periods follow the PAL clock (3546895 / period Hz).
- `prg32_audio_reserve_voices(PRG32_AUDIO_BUS_MUSIC, 4)` keeps four mixer voices for the module, so sound effects never steal a music channel. `prg32_audio_set_bus_volume(bus, 0..255)` scales a bus.
- `prg32_audio_play_sample_pan(id, volume, pitch, pan)` plays AUD0 sample `id`. Pitch 512 is the recorded rate, and pan runs from -64 (left) to 63 (right).
- The ESP32-C3 QEMU host streams **mono** 16-bit PCM at 22050 Hz over a UART. The ESP32-P4 DEV-KIT mixes at 48 kHz into its ES8311 codec.

## Music: `tools/compose_music.py`

The script writes three files:
- `src/soundtrack.c` and `src/soundtrack.h`: a 27,892-byte module plus song tables.
- `build/soundtrack.mod`: the same module, openable in any tracker.
- With `--wav`, an approximate offline render, `build/soundtrack-preview.wav`, for quick listening only. The authoritative sound is the console's.

**Instruments**, all synthesized from additive harmonics or filtered noise:

| Sample | Description |
| --- | --- |
| Brass lead | Bright attack, then a slowly moving loop |
| Soft square | Used for harmony |
| Synth bass | Sawtooth plus a sub sine |
| Kick, snare, hat | Drums |

**Channel roles and pan.** Set with 8xx on the first free row:

| Channel | Role | Pan |
| --- | --- | --- |
| 0 | Lead | 0x60, slightly left |
| 1 | Harmony arpeggios and stabs | 0xB0, right |
| 2 | Bass | 0x80, centre |
| 3 | Drums | 0x88, centre |

Separation is moderate so that a mono sum keeps every part.

**Songs.** Eight songs share 21 patterns:

| # | Song | Key, tempo | Used for |
| --- | --- | --- | --- |
| 0 | *Prince of Fleed* | D minor, 132 BPM | Attract, title, lobby |
| 1 | *Spazer Squadron* | E minor, 150 BPM | Stages 1–2 |
| 2 | *Abyss* | C minor, 120 BPM | Stages 3–4 |
| 3 | *Vega Beast* | A minor, 150 BPM, speed 5 | Bosses |
| 4 | *Skull Moon* | 138 BPM | Stage 5 |
| 5 | *Grendizer, Go!* | Fanfare, 120 BPM | Launch, briefings, docking, Cosmo |
| 6 | *Earth Is Safe* | F major, 126 BPM | Ending, victory |
| 7 | Game over | Lament, 110 BPM, plays once | Game over |

**Song switching** is a project design decision. The PRG32 MOD player always starts at order 0, so `music_play()` works as follows:
1. Stop the module.
2. Copy the chosen song's order list into the module's 128-byte order table (bytes 952–1079).
3. Write the song length at byte 950.
4. Restart the module.

Unused order slots point at an empty pad pattern (20). That is why `soundtrack_mod` is writable data and not `const`. `song_for_state()` maps every state to a song, and `music_play()` does nothing when the song is unchanged.

**Levels.** The music bus runs at 205/255 and is set to 0 while paused. The lead sits at volume 50 with accents up to 62. The offline preview peaks at -3.1 dBFS.

## Sound effects: `tools/generate_sfx.py`

| Id | File | Sound |
| ---: | --- | --- |
| 0 | `shot.raw` | Screw Crusher |
| 1 | `harken.raw` | Double Harken |
| 2 | `thunder.raw` | Space Thunder |
| 3 | `boom.raw` | Explosion |
| 4 | `hit.raw` | Hit |
| 5 | `dock.raw` | Docking / transformation |
| 6 | `power.raw` | Capsule / extra life |
| 7 | `alarm.raw` | Boss warning |
| 8 | `eshot.raw` | Enemy shot |

- Samples are 8-bit unsigned at 11025 Hz, with a short fade-out so none ends with a click.
- The script regenerates `audio/audio.json` with flag 4 (interpolate) on every sample. `tools/pack_audio.py` accepts flags 0–7 but rejects bit 1 (16-bit PCM), because these files are 8-bit.
- The packed block is 28,000 bytes.
- `sfx(id, volume, pitch%, x)` turns the screen x into a pan with `panx()`. The pan is clamped to ±56, so no effect is ever fully in one ear and a mono sum loses nothing.

## Measured on QEMU (2026-12-08)

The 60-second preview recording (see [demo.md](demo.md)) received continuous PCM from the console: 60.0 s at 22050 Hz with no dropouts. The raw peak was 5645/32767 (-15.3 dBFS), so the music and effects mix leaves the mixer about 15 dB of headroom and never clips. After the recorder's single linear gain the track sits at about -14 dBFS RMS with a -1 dBFS peak in every 5-second window.

The QEMU host is mono, so this measurement cannot show stereo separation. Stereo listening on hardware is still outstanding (see [esp32c6.md](esp32c6.md)).
