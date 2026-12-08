# Graphics and Sprite Pipeline

## Observed PRG32 behaviour

- The game draws into a 320×200 viewport. Firmware bands fill the rest of the 320×240 panel.
- Current PRG32 firmware keeps an **8-bit indexed** framebuffer. `prg32_gfx_rect`, `prg32_gfx_text8` and `prg32_sprite_draw_frame` take RGB565 colours, and the firmware maps them to palette indices as follows:
  - The eight named colours (black, white, red, green, blue, yellow, cyan, magenta) are exact.
  - Every other colour falls to the nearest-below entry of a 6×6×6 colour cube.
- Consequently a gradient that changes by less than one cube step shows as flat bands, and a near-white like 0xffdf becomes pink (r=5, g=4, b=5 cube entry). Version 2.0 therefore uses 0xe71c (a neutral light grey) for the hit flash.

## Sprites: `tools/generate_assets.py`

- **Hero machines** are hand-authored *mirrored pixel maps*. A string grid is drawn for the left half and mirrored, using a legend of named colours. This makes the silhouettes deliberate and easy to edit:
  - Grendizer: gold horns, silver face, red chest V, blue armour, saucer wings.
  - Spazer (combined and solo), Double Spazer (twin wings), Marine Spazer (hull and fins), Drill Spazer (drill nose).
  - Special Cosmo (the three Spazers combined).
- **Enemies and bosses** (Vega saucers, the five enemy families, the borer, the Skull Moon base) are drawn procedurally from polygons.
- All 28 images are stored in one atlas, `sprite_atlas[19840]`, as one palette index per pixel. `SPR_<NAME>` offsets and `_W`/`_H` sizes are emitted in `src/sprites.h`, along with a 20-entry RGB565 palette.
- At draw time `sprite_draw()` expands one image into a static 48×24 RGB565 buffer and calls `prg32_sprite_draw_frame` with 0xffff as the transparent key.
- **Why offsets, not pointer tables.** The portable package is relocated at load time but carries no relocation records. A table of `const uint8_t *` would hold link-time absolute addresses (`R_RISCV_32`) that point at the wrong memory on QEMU and hardware. Offsets added to one base symbol are PC-relative and safe. `tools/check_relocations.py` enforces this on every build.
- The same script writes `assets/sprite-sheet.png`, `store/icon.png` (128×128) and `store/splash.png` (320×200).

## Backgrounds

Five procedural parallax backgrounds use only `prg32_gfx_rect`:
1. **Earth**: dusk gradient, scrolling ridges, the Space Science Lab dome, fields.
2. **Sky**: blue gradient and clouds at two speeds.
3. **Sea**: light shafts, sea-floor weed, bubbles.
4. **Tunnel**: strata, rock walls, lava floor.
5. **Moon**: star field, Earth in the sky, cratered ground.

Screen shake offsets all drawing through `cam_x`/`cam_y`.

## Host captures

`tools/capture_screen.py` and `tools/capture_campaign.py` compile the real cartridge on the host. A small renderer reproduces the firmware's colour mapping (the named colours plus the 6×6×6 cube). They write `assets/gameplay.png` and `assets/campaign-scenes.png` (21 labelled scenes). Their font table is copied from PRG32 at run time.

These are host renders of real game code with scenes selected by the harness. QEMU window captures are in [screenshots.md](screenshots.md).
