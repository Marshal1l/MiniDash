# Classic MiniDash Campaign & PC Definitive Features

This document covers the faithful 180-level **Classic MiniDash** campaign, all 8 playable characters, reverse-engineered NDK mechanics, hidden mini-game, and PC Definitive Edition features.

Back to [Master Design Document](DESIGN.md).

---

## 1. Campaign Structure & Star Cap (180 Levels, 528 Max Stars)

| Pack | Levels | Modes / Notes |
| --- | --- | --- |
| **Tutorial** | 7 | Core mechanics onboarding |
| **World 1 — Doodle Land** | Casual & Hardcore | Bouncing platforms, spikes, springs, early secrets |
| **World 2 — Industrial Zone** | Casual & Hardcore | Rockets, lasers, conveyors, crushers, portals |
| **World 3 — Clay Town** | Casual & Hardcore | Ice, sand, water, HeroCannon, chainsaws, UFO |
| **Bonus 1–6** | 54 | *Retro City*, *Mini Boy*, *8 Bit*, *Black & White*, *Pocket ZX*, *Only One* |
| **Extra Secret Pack** | 11 | Includes 4 dev sandboxes without Exit Doors + *The Possible Game* (`level20`) |
| **Total** | **180** | **176 exit-bearing levels × 3 stars = 528 max earnable stars** (plus 4-tier **GOLD**) |

---

## 2. Playable Characters (0–7) & Power-Ups

| ID | Character | Hitbox (Normal) | Gravity | Jump Vel | Special / Trait |
| --- | --- | --- | --- | --- | --- |
| 0 | **Mini Dash** | `13×23` (mini `8×15`) | `1600` | `-300` | Baseline (`~85.2 px` single / `~170.3 px` double jump) |
| 1 | **Demon** | `12×19` | `1600` | `-300` | `1.1×` speed, horizontal fire dash (`±1000 px/s`, `2.5s` CD) |
| 2 | **Mr. Jario** | `12×18` | `2400` | `-350` | Hold-jump flutter hover (`vy <= 100`) |
| 3 | **Slicker** | `13×19` | `1400` | `-300` | `0.9×` speed, sky-rocket upward burst (`-2000 px/s`, `2.0s` CD) |
| 4 | **Superstar** | `13×23` | `800` | `-200` | Low-gravity float + instant slam dive (`+2000 px/s`) |
| 5 | **Stickman** | `13×19` | `1700` | `-300` | `1.4×` speed, wall-phasing blink up to `204 px` (`1.0s` CD) |
| 6 | **Zombie Boy** | `13×20` | `4000` | `-300` | `0.9×` speed, instant gravity inversion on jump/special |
| 7 | **Possible Guy** | `20×15` (`13×15` MG) | `3900` (`3500`) | `-300` | Unlocked by clearing *The Possible Game* or Shop |

- **Power-Ups**: **Shield (`[E]`)** absorbs 1 lethal hit with `2.0 s` invulnerability & cyan flash; **Slow Motion (`[F]`)** runs simulation at `0.5×` dt (`0.78×` BGM pitch) for `8.0 s`; **Shroom Magnet** pulls nearby mushrooms; companion spring-lag Shield/Time Pixies orbit the hero.
- **3-Stage Size System**: Standard, Mini (`tid=652` red portal), and Giant (`tid=653` green portal).
- **Meta Progression**: **32 Secret Items**, **18 Missions**, 3-Mushroom Skip, and 4-tier **GOLD** rating (auto-upgraded from legacy `stars == 3` when `bestTime <= goldTime`).

---

## 3. Reverse-Engineered NDK Mechanics & Hardening

- **Per-Rect Authored RGBA & Hidden Colliders**: `colorA == 0` entities (e.g., Bonus 6 off-cliff deathballs `tid=488`, slope colliders `tid=677`) remain physically active and visible only under `[F1]` debug hitboxes.
- **UFO Interior Boarding (`tid=179`)**: Smooth `0.12 s` open-hatch dive-in, hero concealment during closed-hatch flight, ghost/afterimage suppression inside the cabin, and clean open-hatch dismount.
- **Portals & Tracks**: Pre-sort adjacency pairing on multi-portals (`tid=654`, `param1 >= 0 → i+1`, `< 0 → i-1`, `r² <= 440`, `0.70 s` cooldown), 4-pass parent offset sync (`parentUid`), `HeroCannon` (`tid=739`), capsule `Chainsaw` (`tid=736`), cylindrical `CrusherRoller` (`tid=197/501`), `BearTrap` (`tid=196`), `ChasingEnemy` (`tid=195/467`), `ToggleBlock` (`tid=420`), `SwitchButton` (`tid=485`), `BreakBrick` (`tid=15/440/481`), `Conveyor` (`tid=116`), `IceBlock` (`tid=679..681`), `Water` (`tid=22`), `Quicksand` (`tid=118`), `Balloon` (`tid=177`), `Bubble` (`tid=205`), `Bird` (`tid=204`), `FireflySwarm` (`tid=220`), and `ExitDoor` (`tid=58`).
- **Orientation Parity**: Native left-facing sprites (monsters, turrets, homing rockets) match NDK `CustomDrawPre` (`+180°` + vertical flip).
- **Multi-Death Rolling-Log Stability**: Checkpoints snapshot `SwitchButton`, `BreakBrick`, `ToggleBlock`, `tid=488`, `CrumbleBlock`, `m_cpFacingRight`, `baseX1/Y1`, parented child anchors, and clamp `renderPrev` on loop snaps, preventing rolling-log (`tid=197/501`) drift across repeated deaths.

---

## 4. Hidden Mini-Game (*The Possible Game*, `level20.txt`)

- Accessed from Classic Main Menu (`[H]`) or `EXTRA` pack (`level20`).
- `World::ApplyMiniGameOverrides()` re-applies `2x_hidgame_*` sprites on `tid=472..478`, maps hazards to `476/477`, disables `tid=58`, synthesizes the `y = 5040..5080` floor, sets `vx = 290`, `g = 3500`, `13×15` hitbox, double-jump (`jumpsRemaining = 1`), and full `0.20 s` jump hold.
- Reaching `m_miniGameMaxX + 200` triggers `VICTORY!`, completes mission #18, and unlocks **Possible Guy**.

---

## 5. PC Definitive Edition Features

- **30 Hz PB Ghost Replay**: Binary `MDGH` v1 files at `userdata/ghosts/lvl_<id>.gho`; holographic cyan ghost with `"PB"` badge, Level Select `"G"` cache, live pace HUD, and `+/-X.XXs` delta splits.
- **World Rush (`[G]`)**: Chains all levels in a pack back-to-back with cumulative timer, death count, locked `[Q]`/`[F]` for integrity, and per-pack Rush PBs.
- **Practice Checkpoints (`[K]` / `[L]`)**: Saves full mechanic + track state; locks star/PB/ghost overwrites (`PRACTICE CLEAR!`).
- **Quick-Switch Hero (`[Q]`) & Secret Item Radar**: Seamless mid-level hero swap + Level Select `?` / gold `S` badges.
- **Jukebox & In-Game Mini Jukebox (`[J]`)**: Full Sound Test (10 BGM tracks + categorized SFX + live 16-band spectrum) and compact in-game BGM switcher defaulting to the level's soundtrack.
- **5-Tab Live Control Panel (`[F5]` / `[F6]`, `m_classicTuning`)**:
  1. `PHYS` (speed, air jumps, run/jump/gravity multipliers)
  2. `ASSIST` (god mode, no cooldown, size override, mirror controls, infinite powerups)
  3. `DEBUG` (telemetry HUD, official camera zoom)
  4. `THEME` (WYSIWYG 10-world tileset skinning, 69 backgrounds, BGM, weather + live 5-tile preview strip)
  5. `SHADER` (master FX, HDR Bloom, retro/art filter, dark lighting, distortion, audio reactivity)
- **Official Camera Zoom**: `60%–180%` (`0.42..1.26`, default `0.70`), persisted in `SaveSystem`, exposed in Pause & Control Panel, adjustable live with **Mouse Wheel (`±5%`)** / **Middle Click (`100%`)** with `0.60 s` debounced saving.
- **Dynamic Juice & Borderless HUD**: Visual-only squash/stretch, afterimage trails, interactive micro-hitstop, session death markers, and clean skin-aware borderless in-game HUD.
