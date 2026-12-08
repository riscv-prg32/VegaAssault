# Performance and Cartridge Budget

PRG32 cartridge slots hold up to 128 KiB (131072 bytes). The package contains executable code and data plus the AUD0 audio block and metadata. Version 2.0 measures **98,360 bytes**: 70,260 bytes of code and data, 28,000 bytes of audio, and the header. The full table is in [SIZE_BUDGET.md](../SIZE_BUDGET.md).

Distinguish three quantities:
- **Package bytes** in flash: limited to 131072 by the slot.
- **Executable memory** including BSS: 75,404 bytes. The current default firmware profile allows 131072. The 32 KiB classroom profile does not fit version 2.0.
- **Per-frame work.** The cartridge redraws the whole viewport every frame (procedural background, up to about 60 sprites, text). The firmware's indexed framebuffer and dirty-rectangle presenter then send it to the panel. No frame-time measurement was made for 2.0, so the effect of this full redraw on frame pacing is unmeasured.

The design choices that keep the package small:
- Indexed sprites decoded into one 2,304-byte buffer.
- Procedural backgrounds.
- One shared MOD module in which songs reuse patterns.
- Short 8-bit 11 kHz effect samples.
