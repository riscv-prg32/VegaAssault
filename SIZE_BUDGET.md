# PRG32 Cartridge Size Budget

The final package must be **<= 131072 bytes** (one PRG32 cartridge slot). `build.sh` enforces this gate after every build; it must never be weakened.

## Measured portable build (2026-12-08, version 2.0.0)

Built with the sibling PRG32 builder (ABI 1.17) and Espressif GCC 14.2.0 (`esp-14.2.0_20241119`). The build log reports `code=70260 mem=75404 audio=28000`.

| Resource | Bytes |
| --- | ---: |
| Sprite atlas (one palette index per pixel, 28 images) | 19,840 |
| Sprite palette (20 RGB565 entries) | 40 |
| Sprite decode buffer (BSS) | 2,304 |
| MOD module (8 songs, 21 patterns, 6 synthesized samples) | 27,892 |
| Code and initialized data, including atlas and module | 70,260 |
| Executable memory including BSS | 75,404 |
| Packed AUD0 SFX block (9 samples, 8-bit, 11025 Hz) | 28,000 |
| **Final portable package** | **98,360** |

Headroom:
- **Package**: 32,712 bytes below the 131072-byte limit.
- **Executable RAM**: 55,668 bytes below the 131072-byte RAM limit that the builder reports for the current firmware profile. That profile replaced the 32 KiB limit the 1.x releases were designed for. Version 2.0 therefore does **not** fit the 32 KiB classroom firmware profile (`--cart-ram-kib 32`).

The MOD module lives in the code image because `prg32_audio_mod_play` reads it from cartridge memory. The game rewrites its 128-byte order table in place to switch songs, so the module must be writable data, not `const`. The SFX samples live in the AUD0 block that the firmware loads beside the code.

## Design rules

- Sprites are stored as palette indices and expanded into one fixed RGB565 buffer just before each draw.
- Backgrounds are procedural rectangles; there are no tile maps.
- All entity pools (10 enemies, 16 player shots, 18 enemy shots, 28 particles, 3 capsules, 32 stars, 3 wingmen) are fixed arrays.
- Measure the final `.prg32`; host object sizes and ZIP sizes are not substitutes.
