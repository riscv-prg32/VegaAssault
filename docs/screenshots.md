# Screenshots

## QEMU window captures (version 2.0, 2026-12-08)

These were taken from the PRG32 ESP32-C3 QEMU host running the released QEMU cartridge.
- **Session frames** (attract, title, stage intro, combat, pause): macOS `screencapture` of the SDL window at 2× scale. The panel is cropped to its 320×240 framebuffer, host bands included. Input was sent through the PRG32 device protocol.
- **Demo frames** (sky, tunnel, Skull Moon, help): taken from `assets/preview.mp4` at 22, 33, 45 and 58 s, viewport only, 640×400.

Nothing was composited.

| | |
| --- | --- |
| ![Attract logo](../assets/screenshots/qemu-attract.png) Attract logo | ![Title menu](../assets/screenshots/qemu-title.png) Title with 1 PLAYER / NET CO-OP |
| ![Stage 1 briefing](../assets/screenshots/qemu-stage-intro.png) Stage 1 briefing | ![Combat](../assets/screenshots/qemu-combat.png) Stage 1 combat |
| ![Pause](../assets/screenshots/qemu-pause.png) Pause overlay | ![Sky demo](../assets/screenshots/qemu-demo-sky.png) Demo: sky formation (Robot form) |
| ![Tunnel demo](../assets/screenshots/qemu-demo-tunnel.png) Demo: Drill Spazer tunnel | ![Skull Moon boss](../assets/screenshots/qemu-demo-skull-moon.png) Demo: Skull Moon base with lunar escorts |
| ![Help page](../assets/screenshots/qemu-help.png) Help page | |

## Host-rendered fixtures

![Twenty-one labelled scenes](../assets/campaign-scenes.png)

`python3 tools/capture_campaign.py` compiles the real cartridge on the host and renders 21 harness-selected scenes:
- Attract and prologue, title, and the co-op lobby with a mocked peer.
- Launch, the five stages, and the three dockings.
- Special Cosmo, the five bosses, the flight home and victory.

The renderer mimics PRG32's indexed colour mapping. These are appearance fixtures, not a playthrough. `python3 tools/capture_screen.py` writes `assets/gameplay.png`, a single stage 1 frame reached by real input from power-on. The [sprite sheet](../assets/sprite-sheet.png) shows every sprite at 4×.
