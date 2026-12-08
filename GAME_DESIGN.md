# Game Design — Vega Assault 2.0

## Design target

A PRG32 vertical shooter with the feel of an early-1980s Japanese arcade game:
- Saucer formations swoop in and dive at the player.
- Bosses telegraph their attacks.
- A score chase is kept across power cycles.
- An attract loop sells the game.

It is set in the *UFO Robot Grendizer* story. The tribute shows in the lore and in the look of the hero machines; every asset is original.

## Story frame (shown in the prologue and briefings)

Planet Fleed fell to King Vega. Prince Duke Fleed escaped with the robot Grendizer and found refuge at the Space Science Lab on Earth. Vega now attacks from the Skull Moon base. Each mission briefing names who flies with Duke:
1. **Earth Defense**: Vega saucers raid the Space Science Lab.
2. **Double Spazer**: Koji Kabuto joins in the sky.
3. **Marine Spazer**: Hikaru Makiba dives to the sea floor.
4. **Drill Spazer**: Maria Grace Fleed drills toward Vega's mine.
5. **Skull Moon**: the three Spazers combine into Special Cosmo and launch to the Moon.

Bosses: Vega Beast, Blacky's Sky Beast, Sea Tyrant, Gandal's Borer, Skull Moon Base.

## Player systems

| System | Rule |
| --- | --- |
| Screw Crusher (A) | Reload 6 frames. Power 0/1/2 fires 1/2/3 shots in a spread. Damage 1 combined, 2 Robot. |
| Double Harken (B) | Two blades fly outward and swing back. Reload 18 frames. Damage 2 combined, 4 Robot. |
| Space Thunder (A+B) | Two bolts with screen shake. Reload 44 frames; costs 3 of 9 energy. Damage 4 combined, 8 Robot. |
| Transformation | A fresh A press with UP (combine, speed 4) or DOWN (Robot, speed 2) held. Holding A fires without changing form. |
| Energy | +1 per kill, +3 from an E capsule, maximum 9. |
| Capsules | Every sixth kill drops E (energy), P (power) or S (240-frame shield) in rotation. P beyond level 2 is worth 1,000 points. |
| Lives | 3 at start, an extra one every 30,000 points (maximum 5). A hit costs a life and a power level and gives 90 frames of invulnerability. |
| Score | 120 + 55×kind + 15×combo per kill (combo up to 9, reset on hit). 30×damage per boss hit. 1,500×stage per boss. |

## Enemies

Five families (BLADE, CRAWLER, BEAST, GUNNER, MINIFO), each with its own shot pattern. They fly in from above to formation slots, sway as a group, and periodically one dives at the player. Dives aim at the player once, at mid-screen. Attack and dive intervals shorten with each stage. Twenty kills bring on the boss.

## Bosses

Each boss enters with a WARNING message and an alarm. Each has its own pattern:
- Fan shots.
- A sweeping arc.
- Crossing streams.
- A five-way spread.
- The Moon base's rotating spiral.

Below half health the boss fires faster and adds aimed shots. Destroying it plays a 75-frame explosion sequence before the next stage.

## Flow

```
ATTRACT (logo → prologue → autopilot demo of 5 stages + boss → help → scores) ⟲
   └─ any button → TITLE (1 PLAYER | NET CO-OP → LOBBY)
        └─ LAUNCH → STAGE INTRO → [TRANSFORM docking, stages 2–4] → PLAY → BOSS → next stage
             stage 5: COSMO assembly → INTRO → PLAY → BOSS → ENDING → WIN
             lives = 0 → OVER (saves high score) → TITLE
```

START pauses during play and boss fights. The music bus is muted while paused, and frame, timers and RNG are frozen.

## Network co-op

See [docs/game_design.md](docs/game_design.md#network-co-op). Each console runs its own deterministic game. Remote players are drawn as wingmen, and their shots are mirrored as allied shots. Enemies are not synchronized, so every console has its own battle with the same squadron beside it.
