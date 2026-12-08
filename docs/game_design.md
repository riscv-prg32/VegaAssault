# Game and State-Machine Design

The player-facing rules are in [GAME_DESIGN.md](../GAME_DESIGN.md). This chapter explains how `src/game.c` implements them.

## States

| Value | State | Leaves when |
| ---: | --- | --- |
| 0 | `ST_ATTRACT` | Any of A, B or START → `ST_TITLE`. During the demo page the game runs real `ST_PLAY`/`ST_BOSS` frames with `demo=1`. |
| 1 | `ST_TITLE` | A or START → `ST_LAUNCH` (1 PLAYER) or `ST_LOBBY` (NET CO-OP). After 600 idle frames → attract. |
| 12 | `ST_LOBBY` | START or A → launch with `net_mode` set if joined. B → leave the room, back to the title. |
| 9 | `ST_LAUNCH` | 180 frames → stage intro. |
| 2 | `ST_STAGE_INTRO` | 120 frames (or A/START after 20) → `ST_TRANSFORM` on stages 2–4, else `ST_PLAY`. |
| 3 | `ST_TRANSFORM` | 120 frames → `ST_PLAY`. |
| 4 | `ST_PLAY` | 20 stage kills and an empty formation → `ST_BOSS`. |
| 5 | `ST_BOSS` | Boss destroyed and 75 frames of explosions → `next_stage()`. |
| 10 | `ST_COSMO` | Before stage 5, 240 frames → stage intro. |
| 11 | `ST_ENDING` | After the stage 5 boss, 300 frames → `ST_WIN`. |
| 8 | `ST_PAUSE` | START → `previous_state`. Nothing else advances. |
| 6/7 | `ST_OVER` / `ST_WIN` | A, B or START after 60 frames → title (and leave the network room). |

`grendizer_c_update()` reads input once, computes newly pressed buttons, runs `net_update()` if joined, handles pause, then dispatches on `state`. At the end it calls `music_play(song_for_state())`, which restarts the module only when the wanted song changes.

## Attract mode and demo

The demo is real gameplay driven by `demo_input()`, an autopilot that steers under the nearest enemy, fires, and transforms every 200 frames. `demo_start_segment(n)` restarts at stage n+1 with a fixed RNG seed, so the demo is identical every time. In the demo the player cannot lose lives, a boss cannot die, and saves are never written. Segment 4 summons the Skull Moon boss.

## Formation enemies

`fill_wave()` assigns each enemy a formation slot (`tx`, `ty`). The mode moves through three values:
1. `EM_ENTER`: steer toward the slot plus the group sway.
2. `EM_HOLD`: sway with the group and fire on the family's period.
3. `EM_DIVE`: one enemy at a time, chosen by `dive_timer`, chases the player's x position. If it leaves the screen it re-enters from the top.

Everything uses integer arithmetic and a 32-entry sine table.

## Network co-op

This is a project design decision built on the observed PRG32 multiplayer ABI (`prg32_multiplayer_*`, ABI 1.17).

- `net_join()` calls `prg32_multiplayer_init()` once, then `prg32_multiplayer_join("vega-assault-coop-2", PRG32_MP_FLAG_ENABLE)` when `prg32_multiplayer_available()` reports a network.
- Every frame `net_update()` publishes four 16-bit fields through `prg32_multiplayer_set_local_state`:

  | Field | Content |
  | --- | --- |
  | x, y | Player position |
  | sprite | score / 10 |
  | flags | bit 0 alive, bit 1 combined form, bits 4–7 a 4-bit shot counter, bits 8–11 the stage |

- It then reads peers with `prg32_multiplayer_get_peer`. It skips the local id, keeps up to three wingmen (KOJI, HIKARU, MARIA), and smooths their positions.
- When a peer in the same stage changes its shot counter, the game spawns a `W_ALLY` shot at that wingman. A counter is used instead of an event because PRG32 publishes state at about 20 Hz. A change between two samples is still seen, though bursts of more than 15 shots between samples are merged.
- Enemies and bosses are **not** synchronized. Each console keeps its own deterministic battle; co-op is shared presence and firepower, not lockstep.
- `prg32_input_read_player(2)` returns 0 on current hosts, so local two-player on one console is not possible. Co-op is network only.
- With no network, the lobby still opens and START plays solo.

The cartridge is built with `--multiplayer`, which marks multiplayer as a required feature. The firmware therefore advertises the cartridge as a multiplayer game. Single-player is still fully playable.

## Saves

`save_load()` reads slot 0 at init. `save_store()` writes `{magic 'VGA2', hiscore, best_stage, clears}` with schema 1, only when a value improved and never in the demo. The firmware keys saves by the cartridge application id (`name:Vega Assault`).

## Determinism

The run RNG is reset on every new game and every demo segment. Combat uses only integer arithmetic. Host tests replay identical inputs and compare enemy positions.
