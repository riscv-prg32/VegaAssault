# Vega Assault

An unofficial, non-commercial, educational PRG32 C fan game inspired by Go Nagai's *UFO Robot Grendizer* (*Goldrake* in Italy). Duke Fleed flies Grendizer from the Space Science Lab against King Vega's saucer fleets through five missions: Earth, sky, sea, an underground tunnel and the Skull Moon base. Koji, Hikaru and Maria join in the Double, Marine and Drill Spazers. Up to four consoles can play together in **network co-op**.

This game is fan made with no business target, just a tribute.

All code, pixel art, synthesized instruments, music and sound effects in this repository are original project material. No anime frames, manga scans, logos, commercial-game sprites, recordings or note-for-note transcriptions are included. Third-party names, characters and trademarks remain the property of their rights holders.

![Vega Assault on the PRG32 ESP32-C3 QEMU host: Grendizer against a Vega saucer formation over the Space Science Lab](assets/qemu-gameplay.png)

*Captured from the PRG32 QEMU host window on 2026-12-08 (2× display scale, host bands included). More captures are in the [screenshot gallery](docs/screenshots.md).*

**[Watch the 60-second preview (video and sound recorded from QEMU)](assets/preview.mp4)** · [how it was recorded](docs/demo.md)

## What is new in 2.0

- **Gameplay**:
  - Saucer formations fly in, hold position and peel off into diving attacks.
  - Every boss has its own movement and attack pattern and becomes enraged below half health.
  - E/P/S capsules restore energy, widen the Screw Crusher spread and raise a shield.
  - Extra lives, screen shake, explosions and hit flashes.
  - A saved high score.
- **Controls**: transformation now responds to a fresh A press while UP or DOWN is held. Holding A to fire no longer blocks vertical movement.
- **Lore**:
  - An attract mode with a typewriter prologue: Planet Fleed, King Vega and the Skull Moon base.
  - An autopilot demo through all five stages, a help page and a scores page.
  - Mission briefings name the pilots, and the bosses are named: Blacky's Sky Beast, Gandal's Borer and the Skull Moon base.
- **Graphics**: Grendizer and the Spazers are redrawn as hand-authored mirrored pixel maps. They show the gold horns, silver face and red chest V, and the Double, Marine and Drill Spazers have recognizable silhouettes. There are five procedural parallax backgrounds and two new bosses.
- **Music**: an original four-channel ProTracker-style module (lead, harmony, bass, drums) plays on PRG32's MOD player. It holds eight songs: title, two stage themes, boss, Moon, fanfare, victory and game over. Nine new stereo-panned sound effects play on the SFX bus.
- **Multiplayer**: NET CO-OP uses the PRG32 multiplayer service. Remote players appear as wingmen (KOJI, HIKARU, MARIA) and their shots are mirrored on every console.
- **Store**: version 2.0.0 bundle with icon, splash and the 60-second QEMU preview.

## Controls

| Input | Action |
| --- | --- |
| D-pad | Move in four directions |
| A | Screw Crusher (wider with Power capsules) |
| B | Double Harken |
| A+B | Space Thunder (costs 3 energy) |
| DOWN + fresh A | Robot form: slower, double weapon damage |
| UP + fresh A | Combine with the stage's Spazer: faster flight |
| START | Start, pause and resume |
| UP/DOWN on the title | Choose 1 PLAYER or NET CO-OP |

The co-op lobby shows linked consoles. START launches; B leaves the room. Without a network the lobby still opens and START plays solo.

## Educational purpose

The repository is a teaching artifact. Every nonblank C line has an adjacent `// EDUCATIONAL:` comment, enforced by `tools/check_educational_comments.py`. The code favours explicit finite-state machines, fixed arrays, deterministic integer logic and the portable PRG32 ABI. See [docs/educational_design.md](docs/educational_design.md).

## Build

Requirements:
- ESP-IDF 5.4 or newer with the `riscv32-esp-elf` toolchain. `build.sh` finds it under `~/.espressif` if `export.sh` was not sourced.
- Python 3 with Pillow.
- A sibling PRG32 checkout, or `PRG32_ROOT` set to one.

```sh
./build.sh                               # ESP32-C6 package: build/grendizer-vega-assault-86.prg32
PRG32_ARCHITECTURE=qemu ./build.sh       # QEMU package: build/grendizer-vega-assault-86-qemu.prg32
```

`build.sh` runs these steps in order:
1. Regenerates the sprites, music module and sound effects (`SKIP_GENERATE=1` skips this).
2. Checks the educational comments.
3. Compiles C99 with `-Wall -Wextra -Werror`.
4. Checks the RV32 object for absolute `R_RISCV_32` relocations.
5. Packs the AUD0 sample block.
6. Builds a portable cartridge with `--multiplayer` and the required features `audio_mod`, `audio_buses`, `audio_voices` and `saves`.
7. Rejects any package larger than **131072 bytes**.

The current package is **98,360 bytes** (see [SIZE_BUDGET.md](SIZE_BUDGET.md)).

## Run on QEMU

```sh
cd ../PRG32 && python3 -m prg32 qemu build          # once
python3 -m prg32 qemu upload ../VegaAssault/build/grendizer-vega-assault-86-qemu.prg32
python3 -m prg32 qemu run
```

The current PRG32 firmware opens its setup menu at boot. Choose RUN CARTRIDGE, or press B to autoload the cartridge in slot 0.

QEMU keys:
- Arrows or WASD: D-pad.
- Z or H: A.
- X or J: B.
- Enter or Space: START.

Details: [docs/qemu.md](docs/qemu.md).

## Run on hardware

Portable cartridges built for `esp32c6` run unchanged on the ESP32-C6 and on the ESP32-P4 DEV-KIT. Over USB:

```sh
cd ../PRG32
python3 -m prg32 esp32c6 upload ../VegaAssault/build/grendizer-vega-assault-86.prg32 --command run
python3 -m prg32 esp32p4 upload ../VegaAssault/build/grendizer-vega-assault-86.prg32 --port /dev/cu.usbmodemXXXX --command run
```

Over Wi-Fi, use `--url http://<board-ip>`. On 2026-12-08 the cartridge loaded and ran on an ESP32-P4 (firmware v1.9.0) without faults. See [docs/esp32c6.md](docs/esp32c6.md) for that record and for what still needs a person in front of the screen.

## Tests

```sh
sh tools/test_game.sh                                       # C99 + ASan/UBSan gameplay regressions
python3 -m unittest discover -s tests -p 'test_*.py'        # audio packer and Store bundle
python3 tools/capture_screen.py && python3 tools/capture_campaign.py   # host-rendered stills
```

The gameplay tests cover the following:
- Music selection and the MOD pad pattern.
- Pause, controls and transformation edges.
- Weapons, capsules and enemy formations.
- All stage, boss and Cosmo transitions.
- The attract demo.
- Multiplayer join, publish, mirrored shots and leave.
- The save round trip.
- Drawing every state.

See [docs/testing.md](docs/testing.md).

## Preview video

`python3 tools/capture_preview.py` records `assets/preview.mp4` from a real QEMU run:
- **Video**: the macOS window capture of QEMU's SDL display.
- **Audio**: the firmware's PCM stream.
- **Encoding**: 960×600 H.264, 48 kHz AAC at 192 kbit/s.

The only post-processing is a crop, a nearest-neighbour scale, resampling and one linear gain. See [docs/demo.md](docs/demo.md).

## Publish on the Cartridge Store

```sh
./publish-store.sh     # dist/grendizer-vega-assault-86-store-2.0.0.zip + .sha256
```

The bundle contains `manifest.json` (version 2.0.0), `icon.png`, `splash.png`, `preview.mp4`, and the ESP32-C6 and QEMU cartridges. Upload it with:

```sh
curl -X POST https://YOUR-STORE/api/publish/bundle \
  -H "Authorization: Bearer $PRG32_STORE_TOKEN" \
  -F bundle=@dist/grendizer-vega-assault-86-store-2.0.0.zip
```

See [STORE_PUBLISHING.md](STORE_PUBLISHING.md) and [docs/cartridge_store.md](docs/cartridge_store.md).

## Repository map

```text
src/game.c               the cartridge (line-by-line commented)
src/sprites.[ch]         generated sprite atlas (tools/generate_assets.py)
src/soundtrack.[ch]      generated MOD module (tools/compose_music.py)
audio/                   generated SFX samples and AUD0 description (tools/generate_sfx.py)
assets/                  sprite sheet, captures, preview.mp4
store/                   Store manifest template, icon, splash
tests/                   host regression tests and PRG32 mocks
tools/                   generators, checks, capture and Store tooling
docs/                    laboratory documentation
```

## Documentation

Start at [docs/index.md](docs/index.md). [CHANGELOG.md](CHANGELOG.md) lists release history.

## License and attribution

The MIT license covers only original code and project assets in this repository. See [docs/ip_ethics.md](docs/ip_ethics.md) before redistribution.
