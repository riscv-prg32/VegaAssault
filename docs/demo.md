# Preview Video

[Watch or download the 60-second preview](../assets/preview.mp4). It is also bundled in the Store ZIP as `preview.mp4` and named in the manifest as `assets.preview`.

## What it shows

The cartridge's own attract loop, with no input after boot:

| Time | Content |
| --- | --- |
| 0–6 s | Logo |
| 6–16 s | Typewriter prologue (Planet Fleed, King Vega, Skull Moon base) |
| 16–55 s | Autopilot demo through Earth, sky, sea, tunnel and Moon, with transformations, then the Skull Moon base boss |
| 55–60 s | Help page with controls, capsules, enemy file and the co-op note |

## How it was recorded

`tools/capture_preview.py` (2026-12-08) does the following:
1. Copies PRG32's built ESP32-C3 QEMU flash and stages the QEMU cartridge into `cart0` with `python3 -m prg32 qemu upload`.
2. Starts Espressif QEMU with the same machine options PRG32 uses for its own previews: SDL display, console on TCP 4322, PCM audio on TCP 4321.
3. Sends B at 3 s to leave the PRG32 setup menu, which autoloads the cartridge, and starts recording at 6 s.
4. Records the QEMU window with macOS `screencapture -v -l<window>` for 60 s. At the same time it reads the firmware's PCM stream through PRG32's credit-based audio reader, imported from `PRG32/tools/capture_cartridge_previews.py`.
5. Fails, rather than substituting a second run, if less than 60 s ± 0.25 s of PCM arrived. Picture and sound therefore always come from the same emulator run.
6. Applies one linear gain that brings the peak to -1 dBFS. There is no compression, limiting or equalization.
7. Encodes with ffmpeg:
   - Crop the 200-line game viewport out of the scaled window.
   - Scale it to 960×600 with nearest-neighbour sampling.
   - Resample 22050 → 48000 Hz with a 128-tap windowed-sinc filter.
   - H.264 CRF 16, AAC 192 kbit/s, fast-start MP4.

## Measured properties

| Property | Value |
| --- | --- |
| Duration | 60.000 s |
| Video | H.264, 960×600, 30 fps |
| Audio | AAC, 48 kHz, mono, 192 kbit/s |
| File size | 5,795,491 bytes |
| Raw PCM | 60.0 s, peak 5645/32767, no dropouts |
| After gain | About -14 dBFS RMS, -1 dBFS peak |

The audio is mono because the QEMU host emits mono PCM. Stereo panning of music and effects exists in the cartridge but can only be heard on hardware. PRG32's own `tools/validate_cartridge_media.py` expects 30-second previews; this project deliberately records 60 s, as requested for the Store listing.

## Reproduce

```sh
PRG32_ARCHITECTURE=qemu ./build.sh
PRG32_QEMU=/path/to/qemu-system-riscv32 python3 tools/capture_preview.py --keep-wav
```

This needs macOS with Screen Recording permission for the terminal, PRG32's QEMU firmware (`python3 -m prg32 qemu build`), and ffmpeg. `--keep-wav` also writes the post-gain PCM to `build/preview-audio.wav`.
