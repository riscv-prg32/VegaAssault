# Testing and Verification

Verification is layered:
- Compiling with `-Wall -Wextra -Werror` catches many C defects.
- The comment checker enforces the educational annotation policy.
- The relocation check catches position-dependent code that only fails on target.
- The size gate keeps the package within one slot.
- Host behaviour tests cover every state transition.
- QEMU and hardware runs confirm the relocated binary.

## Automated host checks (version 2.0)

`sh tools/test_game.sh` compiles `tests/game_test.c` with C99, `-Wall -Wextra -Werror`, AddressSanitizer and UndefinedBehaviorSanitizer. The test file includes `src/game.c` directly. `tests/prg32_mock.h` mocks the ABI calls the game makes (input, AUD0 samples, MOD player, buses, saves, multiplayer) and records them in `mock_*` variables.

| Test | Checks |
| --- | --- |
| `test_music` | Title song at init, 4 reserved music voices, order table padded with pattern 20, no restart for the same song, the right song for launch, stages 1/3/5, boss and game over (not looped); music bus muted in pause |
| `test_pause` | Frame, timers, scroll and RNG frozen while paused; boss drawn while paused |
| `test_controls` | Movement limits, combined vs Robot speed, transformation needs a fresh A press, held A does not block UP or DOWN |
| `test_weapons` | All three weapons, power spread, energy cost, atomic use of the shot pool when it is nearly full |
| `test_pickups` | Capsule drops every sixth kill, energy, power and shield effects |
| `test_enemies` | Formation entry, hold and dive; identical positions on replay |
| `test_campaign` | Every stage intro, transform and boss; boss entry and position; Cosmo, ending, victory and saves |
| `test_attract_demo` | Logo → prologue → demo visits all five stages and a boss without losing lives or saving → help; START leaves the demo |
| `test_multiplayer` | Lobby without a network plays solo; join and peer listing; own id ignored; published flags and shot counter; mirrored ally shot only for peers in the same stage; leaving the room on game over |
| `test_save` | High-score record round trip |
| `test_draw_all` | Every state and attract page draws without fault |

Other checks:
- `python3 -m unittest discover -s tests -p 'test_*.py'` covers the audio packer and the Store bundle. For the packer: invalid fields, 9 interpolated 8-bit samples, rejection of 16-bit flags. For the bundle: versioning, deterministic bytes, preview inclusion and omission, `multiplayer` tag, rejection of bad cartridges.
- `python3 tools/check_relocations.py` compiles with the portable builder's flags and fails on any `R_RISCV_32`. It is also run by `build.sh`.

## Version 2.0 target results (2026-12-08)

- All host tests, Python tests, the comment checker and the relocation check pass.
- Both packages are 98,360 bytes.
- **QEMU** (ESP32-C3 firmware): attract, title, launch, briefing, combat, pause and resume, game over and the high-score save were all observed. The 60 s attract recording shows all five stages and a boss. See [qemu.md](qemu.md#version-20-validation-2026-12-08).
- **ESP32-P4 board**: the cartridge uploaded over USB, the firmware logged a clean load, and the board kept running without reset. A scripted game-over save was not observed there. See [esp32c6.md](esp32c6.md#hardware-run-2026-12-08-esp32-p4-dev-kit).
- **Not yet verified:**
  - Physical ESP32-C6.
  - Hardware stereo listening.
  - Co-op between two real consoles.
  - A full input-driven campaign on target.

## Earlier records (1.x)

### Observed validation results (2026-09-02)

- Host regression suite and educational checker passed.
- Portable RV32 build passed: 26368-byte package; 29220-byte code/data/BSS requirement.
- All 24 palette-decoded sprite arrays and preview pixels matched the original RGB565 artwork.
- Packed audio matched the current upstream audio packer's output byte for byte.
- Generated Store ZIP passed CRC checks; its manifest and cartridge parsed with current PRG32 tooling and the bundled cartridge matched the build output.

Validation used ESP-IDF 5.4 and the compatible Espressif QEMU build. The ESP32-C3 host builds and boots; framebuffer captures verify attract/title, first-stage gameplay, firing, and pause. See [QEMU results](qemu.md#observed-validation) for framework revision, capture provenance, and audio transport observations. Physical-board playthroughs, stereo listening, full target gameplay coverage and frame timing remain unverified.

### Second review regression checks

The added full-pool weapon test failed on the previous implementation: attacks still consumed energy/cooldowns without adding shots. It now passes under sanitizers, together with tests for a single free slot, two nonadjacent free slots, no SFX on rejection, all five enemy families, gunner firing, and blade boundary recovery.

After building, run `python3 -m unittest discover -s tests -p 'test_*.py'`. Five integration tests cover default/explicit versions, both target labels, cartridge byte preservation, deterministic ZIP bytes after changing source timestamps, checksum verification, rejection of malformed/truncated/oversized cartridges, preservation of existing bundles on validation failure, and protection against overwriting input cartridges. They use a temporary directory and the real built cartridge. Passing both target-label checks does not imply either host was executed.

### Audio input validation

The Python suite now includes five audio-packer tests, for ten Python test methods overall. Tests verify byte-for-byte preservation of the existing 864-byte AUD0 block, rejection of bad loops/references/pan values, unknown commands, overflowing or noninteger timing/arguments, signed pan encoding, and preservation of previous output after invalid input. The valid cartridge and Store ZIP remain byte-identical to the previous build because runtime audio and C code did not change.


### Soundtrack revision validation (2026-09-02)

The subsequent soundtrack revision changes the cartridge and pan descriptors; earlier byte-identical claims above describe the earlier packer-only change. The new portable package is 26520 bytes (104552 bytes below the unchanged 131072-byte limit), with 29372 bytes of executable memory and an 864-byte audio block. C99 warning checks, educational comments, sanitizer gameplay regressions and Python packer/Store tests are rerun for this revision.

Soundtrack regressions cover all three complete phrases, deterministic replay, distinct accompaniment rhythms, held lead and bass, explicit rests, reduced attract volumes and game-over silence. Existing pause tests check frozen sequencing. These are event-level checks, not a listening test. QEMU observations above refer to the previous cartridge. The revised cartridge subsequently passed the [updated soundtrack QEMU smoke test](qemu.md#updated-soundtrack-smoke-test-2026-09-02), including mono PCM capture, firing, pause silence and resumed output. Stereo listening, complete target playthroughs and physical ESP32-C6 remain unverified.

### Sprite refinement validation (2026-09-02)

The refined 24-frame artwork passed the educational-comment checker, C99 warnings-as-errors build, sanitizer gameplay regressions, native renderer capture and all ten Python tests. Two consecutive generator runs produced identical C, headers, sprite-sheet, icon and splash bytes. Frame envelopes, transparent pixels, distinct two-frame enemy animations and equality of the final transformation/flight frame were checked. The regenerated header is unchanged because exported names, dimensions and palette length are unchanged.

The portable package remains 26520 bytes, with 29372 bytes of executable memory; the 15040-byte index data and 28-byte palette do not grow. Store ZIP CRC, manifest parsing, cartridge bytes and refreshed artwork were verified. The native gameplay capture and all sprite/Store previews were visually inspected. These checks do not establish physical ESP32-C6 rendering, full target playthrough coverage, stereo quality or frame timing.

The subsequent [sprite QEMU smoke test](qemu.md#sprite-refinement-smoke-test-2026-09-02) also passed, with captured title, gameplay, firing, pause and resume screens. The README gameplay image was refreshed from that actual ESP32-C3 framebuffer.


### Heroic soundtrack validation (2026-09-03)

The C99 warnings-as-errors build, educational checker, sanitizer gameplay tests and all ten Python audio/Store tests passed. The phrase checks now expect 48 accompaniment notes and explicitly verify its opening rest alongside held bass. Repeated sample generation preserved bytes. The cartridge is 26812 bytes, executable memory 29420 bytes, and audio block 1108 bytes. Store ZIP CRC and embedded cartridge equality passed.

The software preview captured three full phrases from the C sequencer: stereo peak 6418 and mono peak 7061 at master volume 255, with distinct channels and no full-scale clipping. This does not test target audio hardware. The fresh ESP32-C3 QEMU run loaded 25604 code bytes, 29420 memory bytes and 1108 audio bytes. Its mono capture contained 1224216 bytes (about 27.76 seconds), peak 13936, and no full-scale clipping. The last second of pause was silent; the last second after resume had peak 6525. Framebuffer inspection confirmed gameplay, pause and resumed play. See `build/qemu-heroic/` for local logs, WAV, marks and framebuffer evidence. Hardware stereo listening, full target stage/boss playthroughs and physical ESP32-C6 remain unverified.


### Opening-theme refinement validation (2026-09-03)

C99 warnings-as-errors, educational comments, sanitizer gameplay regressions and all ten Python tests passed. Updated music tests cover repeated-note articulation, holds, breath/pickup events, 24 bass notes, phrase wrap and deterministic replay for all three stages. Sample regeneration preserved bytes. Store ZIP CRC, manifest JSON and embedded cartridge equality passed. Package size is 28036 bytes; executable memory is 29468 bytes and audio is 2284 bytes.

The updated software preview respects attack/sustain loop offsets and covers all three complete phrases. Stereo peak was 5696, mono peak 5987, with distinct stereo channels and no full-scale clipping. A fresh ESP32-C3 QEMU run loaded this revision and captured 1225098 mono PCM bytes, peak 10685, without full-scale clipping. The final paused second was silent; the final resumed second peaked at 5945. Local evidence is in `build/qemu-opening/`. Hardware stereo listening, full target playthroughs and ESP32-C6 remain unverified.

### Five-stage campaign validation (2026-09-03)

C99 warnings-as-errors, educational comments, ASan/UBSan gameplay regressions and all ten Python audio/Store tests pass. The extended suite checks the exact launch duration, support introductions/docking, distinct craft selection, all five music phrases (including wrapped indices), bounded bosses, stationary Moon base, lethal final-hit precedence and every boss-to-stage/victory transition. Native visual fixtures cover all terrain/form combinations and the opening/finale; these explicitly set state and do not constitute an input-only campaign playthrough.

The portable builder reports 26624 code/data bytes, 30440 total executable bytes (limit 32768), 2284 audio bytes and a 29008-byte package (limit 131072). Physical ESP32-C6 verification and full target campaign playtesting remain outstanding; no USB serial board was present during this run. QEMU observations are recorded separately in `docs/qemu.md`. Existing stereo/mono software-model and packer tests cover reused audio; hardware stereo listening is still pending.

The first QEMU pass exposed a load-access fault on entering the Earth introduction: a compiler-generated text pointer table retained the link address. The fixed character matrix and explicit support selection remove absolute data-pointer relocations. An additional RV32 GCC C99 `-Wall -Wextra -Werror -Os -mcmodel=medany -msmall-data-limit=0` compile passed; `readelf -r` found no `R_RISCV_32` entries in the game object. The final Store ZIP passed CRC checks and its cartridge matched the build byte-for-byte; metadata describes version 1.3.0 and five missions.

### Special Cosmo revision (2026-09-03)

Host sanitizer tests cover the full 240-tick Cosmo and ending boundaries, ignored action input during the ending, Drill-to-Cosmo transition, direct Moon-introduction-to-play transition, escort projectile creation without energy cost, and paused lunar form timing. RV32 C99 warnings-as-errors and absolute-relocation inspection pass. The final cartridge is 30264 bytes, with 31696 executable bytes and 2284 audio bytes. Physical ESP32-C6 and an input-only full campaign playthrough remain unverified. Video scene selection and QEMU scene fixtures are explicitly separate from playthrough evidence.

### Manual transformation revision

The sanitizer suite checks every stage's DOWN+A / UP+A behavior, held-chord idempotence, consumed movement/fire, both speed axes, damage for all weapons, detached NPC rendering/fire, recombination, A+B precedence, pause and full-pool safety. The portable release measures 30412 bytes with 31844 executable bytes. The video is 30 seconds with one independent continuous soundtrack; its sequencer event grid is asserted across scene boundaries. Physical ESP32-C6 testing remains unavailable.
