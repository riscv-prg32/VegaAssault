# Software Architecture

## Abstract
The cartridge is one freestanding RV32 C translation unit (`src/game.c`). It `#include`s the generated `sprites.c` and `soundtrack.c` and is hosted by the resident PRG32 firmware. The firmware owns display, input, audio mixing, the MOD player, saves, networking and cartridge loading. The cartridge owns only game state and calls the portable ABI table (ABI 1.17). It exports exactly `grendizer_c_init`, `grendizer_c_update` and `grendizer_c_draw`.

## State and memory
- All state is static and bounded: 10 enemies, 16 player shots, 18 enemy shots, 28 particles, 3 capsules, 32 stars and 3 wingmen.
- No heap is used, so there is no fragmentation and no allocation failure.
- A 13-state machine (see [game_design.md](game_design.md)) separates attract, title, lobby, launch, briefing, docking, play, boss, Cosmo, ending, pause, game over and victory.
- Text that GCC could turn into pointer tables (mission names, lore, boss names, prologue, pilot names) is stored as fixed `char` matrices.

## Frame transaction
`grendizer_c_update()`:
1. Reads input once and computes the newly pressed buttons.
2. Exchanges network state if joined.
3. Handles pause before any clock advances.
4. Advances the frame and timers.
5. Runs exactly one state handler.
6. Finally selects the music.

`grendizer_c_draw()` projects the resulting state. It touches nothing but the framebuffer and the static sprite buffer. A student can trace one frame from input to update to draw without leaving the file.

## ABI usage

| Area | Calls |
| --- | --- |
| Graphics | `prg32_gfx_clear`, `prg32_gfx_rect`, `prg32_gfx_text8`, `prg32_sprite_draw_frame` |
| Input | `prg32_input_read` |
| Audio | `prg32_audio_reserve_voices`, `prg32_audio_set_bus_volume`, `prg32_audio_mod_play`, `prg32_audio_mod_stop`, `prg32_audio_play_sample_pan` |
| Saves | `prg32_save_read`, `prg32_save_write` |
| Multiplayer | `prg32_multiplayer_init`, `_available`, `_join`, `_leave`, `_tick`, `_local_player_id`, `_set_local_state`, `_set_input`, `_get_peer_count`, `_get_peer` |

No ESP-IDF symbol is referenced. The build declares `--multiplayer` and the required features `audio_mod`, `audio_buses`, `audio_voices` and `saves`. A host without them refuses the cartridge instead of running it badly.

## Position independence
The portable package is loaded at a host-dependent address and carries no relocation records. The PRG32 builder compiles with `-mcmodel=medany -fno-jump-tables -fno-tree-switch-conversion`. The project adds three rules of its own:
- Sprites are offsets into one atlas, not a pointer table.
- Strings are fixed matrices.
- `tools/check_relocations.py` fails the build on any `R_RISCV_32`.

The 1.x history in [qemu.md](qemu.md#five-mission-campaign-smoke-test-2026-09-03) records the bug this prevents. Native host tests cannot detect it.

## Generated sources
- `tools/generate_assets.py` writes `src/sprites.[ch]`, the sprite sheet, the icon and the splash.
- `tools/compose_music.py` writes `src/soundtrack.[ch]`.
- `tools/generate_sfx.py` writes `audio/*.raw` and `audio/audio.json`.

`build.sh` regenerates all of them before every build. The output is deterministic, so a clean checkout rebuilds to the same 98,360-byte package.
