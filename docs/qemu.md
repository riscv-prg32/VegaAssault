# QEMU Laboratory Guide

PRG32 desktop emulation runs the ESP32-C3 build of the firmware in Espressif's QEMU, while the physical targets are the ESP32-C6 and ESP32-P4. All three run the same portable cartridge bytes. The framework screen is 320×240; cartridges draw into the centred 320×200 viewport.

## Procedure
1. Install ESP-IDF 5.4 or newer with ESP32-C3 support and Espressif `qemu-riscv32`, or build `espressif-qemu` and set `PRG32_QEMU` to its `qemu-system-riscv32`.
2. In PRG32: `python3 -m prg32 doctor`, then `python3 -m prg32 qemu build`.
3. Here: `PRG32_ARCHITECTURE=qemu ./build.sh`.
4. In PRG32: `python3 -m prg32 qemu upload /path/to/VegaAssault/build/grendizer-vega-assault-86-qemu.prg32`, then `python3 -m prg32 qemu run`.
5. **Observed with the December 2026 firmware:** `CONFIG_PRG32_BOOT_SETUP_MODE=1` opens the PRG32 SETUP menu at boot ("DEFAULT: NONE"). Choose RUN CARTRIDGE, or press B (X or J) to cancel setup, which autoloads `cart0`.
6. Keys, from `prg32_qemu_input.c`:
   - Arrows or WASD: D-pad.
   - Z or H: A.
   - X or J: B.
   - Enter or Space: START (the same bit as SELECT).

Run `python3 tools/check_qemu.py` (or pass `--qemu /path`) to confirm that the selected executable offers the `esp32c3` machine; generic QEMU builds share the executable name. Use the SDL display. Older notes below record that `-display none` stalled the guest.

## Version 2.0 validation (2026-12-08)

**Environment:**
- PRG32 at commit `79428bb`, with the ESP32-C3 QEMU firmware built on 2026-12-07.
- QEMU from the sibling `espressif-qemu` build.
- Cartridge `build/grendizer-vega-assault-86-qemu.prg32`, 98,360 bytes.
- The loader log reported `code=70260 mem=75404 audio=28000`.

**Scripted session.** A temporary flash had the cartridge staged in `cart0`. Keys were sent through the PRG32 device protocol on the console UART, and the QEMU window was captured with `screencapture`. Observed in order:
1. B at setup autoloaded the cartridge.
2. The attract logo.
3. START: the title menu with 1 PLAYER / NET CO-OP.
4. START: launch, then the stage 1 briefing ("VEGA SAUCERS RAID THE SPACE SCIENCE LAB").
5. Combat with the formation, Screw Crusher fire and a rising score.
6. START: the pause overlay. START again: resumed.
7. Repeated A presses until a game over.

The device-protocol `save_list` then returned `name:Vega Assault`, slot 0, 16 bytes, schema 1: the high-score record. This shows that the saves ABI works end to end on this host. Screenshots are in [screenshots.md](screenshots.md). No guest panic or reset was seen.

**Preview recording.** `tools/capture_preview.py` recorded 60 s of the attract loop with no input after the boot key: logo, prologue, the autopilot demo through all five stages including the Skull Moon boss, and the help page. PCM arrived continuously for the full 60.0 s (raw peak 5645, no clipping, no dropouts). See [demo.md](demo.md).

**Not covered by these runs:**
- A full input-driven campaign to victory in QEMU. The host tests cover every transition logically; the demo shows every stage on target.
- NET CO-OP between two emulators or consoles. It has not been run; only the host mocks exercise it.
- Stereo, because the QEMU audio stream is mono.

## Historical 1.x validation records

The records below concern the 1.x cartridges (event-sequenced chiptune, 32 KiB executable profile). They are kept for laboratory citation and do not describe version 2.0.

### Observed validation

On 2026-09-02, PRG32 commit `58dde55ddc37bf23d05d489679f03f6ffce99c62` was used to build an ESP32-C3 host with ESP-IDF 5.4 and Espressif QEMU `esp_develop_9.0.0_20240606`. The normal framework uploader staged the 26368-byte portable cartridge into `cart0`. The emulator logged successful loading of 25404 bytes of code, 29220 bytes of executable memory and 864 bytes of audio.

Framebuffer captures confirmed attract, title, first-stage gameplay with Screw Crusher shots, and the pause overlay, using serial START and A inputs. `assets/qemu-gameplay.png` is the captured 320×240 framebuffer enlarged to 640×480 with nearest-neighbor sampling. No scene elements were added. The README retains the separate native capture workflow for reproducibility without running QEMU.

The smoke run collected 364266 bytes of mono UART PCM while acknowledging 882-byte chunks at approximately 20 ms intervals to provide audio flow control. This confirms audio transport, not audible quality or stereo/mono equivalence. Full three-stage playthroughs, boss patterns, resume, game-over/victory, stereo listening, frame-time measurements, and physical ESP32-C6 remain outside this QEMU smoke check. Host regression tests cover several of these logical transitions but cannot substitute for target playtesting.


### Updated soundtrack smoke test (2026-09-02)

The revised 26520-byte cartridge was staged through `python3 -m prg32 qemu upload` into the existing ESP32-C3 host. Espressif QEMU `esp_develop_9.0.0_20240606` passed the machine probe. The loader reported 25556 bytes of code, 29372 bytes of executable memory and 864 bytes of audio, confirming this run used the revised build.

SDL framebuffer captures confirmed the attract/title presentation, first-stage gameplay, Screw Crusher firing with an increased score, pause overlay and resumed gameplay. Serial input used SELECT to reach the cartridge list, A to launch, then START for title/start/pause/resume. No guest panic or reset was observed during the approximately 28-second smoke run; QEMU was terminated by the test afterward.

The existing host configuration is 22050 Hz, signed 16-bit **mono**, with stereo mode disabled. The run captured 1225980 PCM bytes (27.8 seconds), paced by 882-byte UART chunks and credit acknowledgments. Absolute peak was 13467; no samples reached the signed 16-bit clipping boundary. The last second of the paused interval was all zero; the last second after resume was nonzero (peak 6117). These measurements verify mono transport, pause silence and resumed output, not subjective sound quality or stereo separation.

Local evidence is under `build/qemu-soundtrack/`: `serial.log`, `marks.json`, framebuffer dumps/PNGs, `mono.wav` and the shorter `gameplay-mono.wav`. Dumps used `g_fb` at 0x3fc9fe7c, resolved from this host ELF with `riscv32-esp-elf-nm`; resolve it again for any rebuilt host. These generated files are not committed. Full stage/boss coverage, stereo listening and physical ESP32-C6 remain separate validation obligations.

### Sprite refinement smoke test (2026-09-02)

The 26520-byte sprite revision was staged through the normal QEMU uploader into the existing ESP32-C3 host. The loader reported 25556 bytes of code, 29372 bytes of executable memory and 864 bytes of audio. The framebuffer address was checked again against that host ELF before capture. SDL framebuffer inspection confirmed the refined title/player artwork, first-stage enemies, firing, pause overlay and resumed gameplay. `assets/qemu-gameplay.png` now shows this revision's first-stage enemy-wave capture, enlarged 2× with nearest-neighbor sampling.

Local evidence is in `build/qemu-sprites/` (serial log, raw framebuffer dumps, PNGs, contact sheet and mono WAV). The run collected 1184526 bytes of mono PCM, peak 13874, with no full-scale clipped samples; this is a transport observation, not a listening or stereo test. No guest panic or reset was observed. The sheet and native capture cover visual inspection separately; complete target stage/boss playthroughs and physical ESP32-C6 validation remain outstanding.

Those 1.x gallery frames were replaced by the version 2.0 captures in [screenshots.md](screenshots.md).


### Heroic soundtrack smoke test (2026-09-03)

The 26812-byte revision was staged with the framework uploader into the existing ESP32-C3 host. The loader confirmed 25604 code bytes, 29420 executable-memory bytes and 1108 audio bytes. The host ELF still resolved `g_fb` to 0x3fc9fe7c before capture. Gameplay, pause and resume framebuffers were inspected. The approximately 27.76-second mono capture peaked at 13936 without full-scale clipping; the last second of pause was silent and resumed output was nonzero. No guest panic was observed. Evidence is in `build/qemu-heroic/`. This host remains mono; stereo previews are separate software-model output, and ESP32-C6 listening is still pending.


### Opening-theme refinement smoke test (2026-09-03)

The current 28036-byte cartridge was staged through the framework uploader. The loader confirmed 25652 code bytes, 29468 executable-memory bytes and 2284 audio bytes. `g_fb` was resolved again from the unchanged host ELF before capture. The mono run collected 1225098 PCM bytes, peak 10685 and no full-scale clipping. Pause silence and resumed audio were measured. Evidence is under `build/qemu-opening/`; software stereo previews remain separate from target hardware validation.

### Five-mission campaign smoke test (2026-09-03)

The final 29008-byte portable cartridge was staged into the existing ESP32-C3 QEMU flash with the normal framework uploader. Its loader reported 26624 code bytes, 30440 executable-memory bytes and 2284 audio bytes. `g_fb` was resolved again from the host ELF at `0x3fc9fe7c`. Framebuffer inspection confirmed attract/title, the mountain/waterfall takeoff, subsequent Earth combat, Screw Crusher shots, pause and resumed gameplay. No guest panic or reset occurred in the final smoke run.

The first candidate failed at the stage-introduction text lookup because GCC emitted a table containing absolute link-time pointers. The corrected source uses a fixed character matrix and prevents pointer-table conversion for support selection; the rebuilt game object contains no `R_RISCV_32` relocations. This demonstrates why native sanitizer tests complement rather than replace relocated target execution.

The final run captured 1501164 mono PCM bytes (about 34 seconds), peak 11909, with no full-scale clipping. The last second before the pause capture was silent; the last second before the resume capture peaked at 11909. Evidence is under `build/qemu-campaign/`: serial log, marks, framebuffers, inspected PNGs and `mono.wav`. The final cartridge SHA-256 is `d43c45949573108f6352908564235d64179a4454b390b15fe25f3173992150d8`.

This remains a first-stage target smoke test, not a complete five-stage QEMU playthrough. All five stage/boss transitions, docking and music indices pass native sanitizer tests; the campaign gallery is explicitly state-injected renderer evidence. Physical ESP32-C6, full target campaign playtesting and hardware stereo listening remain outstanding.

### Special Cosmo target fixtures (2026-09-03)

`tests/qemu_campaign.c` (removed in 2.0) wrapped the real cartridge with timed scene selection. It was built separately as **Cosmo QA fixture** (28128 code bytes, 31948 executable bytes, 2284 audio bytes), staged into the ESP32-C3 QEMU host, and observed through open-sky, underwater and underground combat, Cosmo assembly and launch, all three lunar player forms with NPC escorts, animated destruction/flight home, and victory. Framebuffers were inspected; no guest panic occurred. This is target execution of injected scenes, not a completed input-only campaign.

The fixture's approximately 54-second mono capture contained 2378754 PCM bytes, peak 5987, with no clipped samples. Local evidence is in `build/qemu-cosmo/`. To reproduce the fixture build, pass `tests/qemu_campaign.c` to `python3 -m prg32 cartridge build` with `--portable --entry-prefix grendizer_c --audio-block build/audio.block` and a separate output filename, resolving paths from the PRG32 checkout. Never distribute the fixture as the playable release. The normal 30264-byte release was restored to QEMU flash afterward.

The final release smoke run loaded 27880 code bytes, 31696 executable bytes and 2284 audio bytes without a guest panic. It captured 1455300 mono PCM bytes, peak 12249, with no clipping. Its SHA-256 is `d25000091078bafedc4ba7d6d46d3589fb2dc9c5b287eab5f2a2716ad9b2aa6a`. Native regressions additionally verify that player damage blinking never hides the independent NPC escorts. The 30.00-second stereo MP4 was decoded and visually inspected. Physical ESP32-C6 and a complete input-only target playthrough remain outstanding.

### Manual forms and continuous-video revision (2026-09-03)

The updated scene fixture (`Manual forms QA`, 28456 code bytes / 32276 executable bytes) exercised DOWN+A detachment and UP+A recombination in the sky, water, tunnel and Moon environments. Inspected framebuffers show detached craft, robots and recombined flight; the Moon retains its three extra escorts. The approximately 50-second mono capture contained 2216466 PCM bytes, peak 8177, without clipping or a guest panic. Evidence is under `build/qemu-manual/`. This remains injected target-scene evidence, not an input-only playthrough.

The restored playable release loaded 28028 code bytes, 31844 executable bytes and 2284 audio bytes; its package is 30412 bytes. Its launch/combat/pause/resume smoke run completed without a guest panic (1502928 mono PCM bytes, peak 10816, no clipping). Release SHA-256: `34f49f8eb5250895bf5bddabfbd66756cb3b17edc9fe13b8ced28a8c059f55af`. Native tests cover both chords, speed, all weapon damage, detached support, pause and full pools in every stage. Physical ESP32-C6 testing remains outstanding.

The revised 30.00-second video has a separate uninterrupted stage-one soundtrack, peak 5696 before encoding. The music event grid remains continuous and audio is present around every scene cut. Video and audio provenance are documented in `demo.md`; game stage music is unchanged.
