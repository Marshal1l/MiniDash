# MiniDash (Windows Native Port — v2.2.0)

A pure native Windows C++17 port of **Mini Dash**, faithfully reconstructed from the original `lib_mini_dash_ndk.so` game engine and binary level/atlas assets with zero external runtime DLL dependencies (`/MT`). **v2.2.0** expands the standalone **Cyber-Ink Edition** to **25 stages, 33 modular mechanisms (`tid 901..933`), 6 new Nano Banana backdrops, an 8-Boss roster (incl. 3 Cuphead-inspired multi-phase Bosses), a standalone Cyber-Ink Level Editor (`.mdink`), bidirectional circular orbit fixes, and unified telegraph-before-damage combat VFX** — alongside the complete **Classic MiniDash** campaign (180 levels, D3D11 HDR Shader VFX, Jukebox, 5 UI skins, 102-item PC Level Editor).

![MiniDash Dual-Edition Launcher — Classic & Cyber-Ink Edition](docs/launcher_dual.png)

![MiniDash Main Menu](docs/main_menu.png)

![MiniDash Gameplay — D3D11 CAS HD](docs/gameplay.png)

---

## Design & Architecture Documentation

The full project architecture is organized into modular cross-linked design documents under `docs/`:

| Document | Contents |
| --- | --- |
| **[docs/DESIGN.md](docs/DESIGN.md)** | Master architecture index, module tree, dual-edition isolation diagram, `userdata/` layout, and version roadmap |
| **[docs/ENGINE_AND_RENDERING.md](docs/ENGINE_AND_RENDERING.md)** | Binary level format, 360 Hz physics & input, D3D11/DXGI Flip Model HLSL shaders, 16-light table, `HgeFont` caching, EN/ZH & UI skins, procedural audio |
| **[docs/CLASSIC_MINIDASH.md](docs/CLASSIC_MINIDASH.md)** | 180-level Classic campaign (528 stars), 8-character physics matrix, NDK parity mechanics, hidden mini-game, and PC Definitive enhancements |
| **[docs/CYBER_INK_EDITION.md](docs/CYBER_INK_EDITION.md)** | 25-stage Cyber-Ink campaign, 33-item mechanism catalog (`tid 901..933`), color grammar, 10 moods / 13 backdrops, and 8-Boss combat & VFX architecture |
| **[docs/LEVEL_EDITORS_AND_TESTING.md](docs/LEVEL_EDITORS_AND_TESTING.md)** | Dual level editors (`.mdlvl` & `.mdink`), circular orbit kinematics, build/packaging scripts, and automated QA test suite |

---

## What's New in v2.2.0 — 25-Stage Cyber-Ink, Standalone Editor & 8 Bosses

- **Cyber-Ink 25-Stage Expansion & 33-Item Mechanism Catalog (`InkMechanismCatalog.h`)**: Added **Stages 11–25** and **6 new high-contrast Nano Banana backdrops** (*Sky Palace*, *Sakura Day*, *Jade Crystal*, *Aurora Peak*, *Golden Citadel*, *Crystal Cavern*). New modular parkour & hazard mechanics (`tid 914..927`) include **Pogo Saw / Orbit Saw**, **Armored Pogo Drone**, **Break-on-Pogo Node**, **Crumble Wall**, **Updraft Vent**, **Slash Lever**, **Domino Collapse Bridge**, **Stage Checkpoint**, **Retracting Spikes**, **Dash Crystal**, **Rhythm Block**, **Kinetic Bumper**, **Parry Seal Target**, and **Crystal Flip-Slab** — built purely around the core moveset.
- **Standalone Cyber-Ink Level Editor (`InkLevelEditor`, `.mdink`)**: Open directly from the Cyber-Ink Hub (**`E`** or **`LEVEL EDITOR`**). Includes a **5-tab palette** (`TERRAIN`, `PARKOUR`, `HAZARDS`, `GIZMOS`, `FOES` with all 8 Boss procedural icons & live previews), **25 official stage templates**, **10 moods × 13 backdrops** scene picker, `parentUid` links, localized 3-tab inspector, `Alt+Click` multi-select, 64-step Undo/Redo, self-managed `userdata/ink_levels/*.mdink` library, **`F5` Playtest**, and **`Shift+F5` Play From Cursor**.
- **Bidirectional Circular Orbit Speed Fix (Both Editors & Engine)**: Replaced `orbitSpeed > 0.001f` checks with `std::fabs` across `World.cpp` and `InkEngineRenderer.cpp` so negative speeds rotate counter-clockwise smoothly. Calibrated `ORBIT SAW` default speed to `34.0`, editor steps to **`±5` (`Shift ±20`)** within **`[-200, 200]`**, auto-init `30.0` from radius `0`, and added a **live orbiting golden preview dot & spoke** on the canvas.
- **8-Boss Roster & Unified Telegraph-Before-Damage VFX**:
  - **Redesigned Boss #2 — *Shrine Archon* (`6 HP`)**: Full procedural Cyber-Ink silhouette (zero raster PNG).
  - **Boss #3 — *Gale Fan-Master* (`7 HP`)**, **Boss #4 — *Ink Weaver* (`9 HP`)**, **Boss #5 — *Astral Shogun* (`8 HP`, with `WarpTelegraph` pre-arrival beacon)**.
  - **3 Cuphead-Inspired Multi-Phase Bosses**:
    - **Boss #6 — *Roulette Dice-Fiend* (`9 HP`, Stage 23)**: Extended **8/10-card `DiceParade`** with cyan parryable cards, *SlotRoulette*, true symmetric **`MagicianClap`** pair collision (materializes, winds up, collides simultaneously to burst 4 parryable orbs), and P2 *JackpotFrenzy*.
    - **Boss #7 — *Iron-Drake Express* (`11 HP`, Stage 24)**: Horned dragon-locomotive with rail-track `SteamCharge` telegraph, in-place `BoilerMortar` (landing ember markers), staggered `FurnaceVent` amber-cyan steam plumes, and a **5-HP unchained P3 floating Cyber-Drake skull + flaming spine tail**.
    - **Boss #8 — *Puppetmaster Opera* (`12 HP`, Stage 25)**: 3-Act theatre with crisscross `PlumeWhip`, sweeping `MaskCarousel` (`5.0 s` orbiting masks, exact `±22 px` slash hitbox), `CurtainDrop` (**5 lingering bells** — 3 reusable gold pogo Bronze Bells + 2 shockwave-emitting cyan Jade Chime Bells), and Act II/III pendulum swoop finale.
  - **Unified Combat Fairness**: Capped smooth boss steering (`moveBossToward`, zero un-telegraphed snaps), layered dark-backdrop contrast helpers (`DrawBossHazardLineAnim`, `DrawBossPillarAnim`), and animation-first / non-lethal fade-out windows on all lines, pillars, shockwaves, cards, masks, and gloves.

![Cyber-Ink 25-Stage Scrollable Hub with Level Editor](docs/ink_hub.png)

![Cyber-Ink Standalone Level Editor — Boss #6–#8 & Live Orbit Preview](docs/ink_editor.png)

![Cyber-Ink Stage 10 — Redesigned Procedural Shrine Archon](docs/ink_stage10.png)

![Cyber-Ink Boss #6 — Roulette Dice-Fiend (Extended Card Parade)](docs/ink_boss6_dice.png)

![Cyber-Ink Boss #6 — MagicianClap Symmetric Pair Telegraph](docs/ink_boss6_clap.png)

![Cyber-Ink Boss #7 — Iron-Drake Express (FurnaceVent Steam Plumes & Grate Telegraph)](docs/ink_boss7_vent.png)

![Cyber-Ink Boss #8 — Puppetmaster Opera (12-HP Act II Mask Carousel)](docs/ink_boss8_opera.png)

---

## Classic MiniDash & Previous Milestones

- **v2.1.0 & v2.0.0 Foundations**: Dual-edition Launcher, 7 core Cyber-Ink backdrops + 4 transparent sprites/VFX, zero-shake Ink Dash, 360° Omni-Slash & Parry reflection, Boss #1 *Blood-Moon Blade* (`5 HP`), isolated `userdata/saves/ink_save.cfg`, isolated 3-tab Cyber-Ink `F5` Control Panel, zero-asset procedural Guqin/Xiao + phase-locked war drums & dark-synth overlay, IME disable & `ReconcileStuckKeys()`, and per-`(effectMode, pxH)` `HgeFont` caching.
- **v1.3.1 & v1.3.0 Engine**: Direct3D 11 + DXGI Flip Model HDR/Bloom/CAS shader pipeline (WARP fallback), 16-band Audio-Reactive **Jukebox / Mini Jukebox (`[J]`)**, **Synthwave** & **Sketchbook & Halftone** HLSL filters, **Thunderstorm Night Rain** & **Volcanic Heat Haze**, **5 UI Skins (`[F8]`)** + borderless HUD, **16-light dynamic props**, **10-world WYSIWYG tileset skinning**, **official mouse-wheel zoom (`60%–180%`)**, and **LXGW WenKai EN/ZH localization (`[F9]`)**.
- **Classic Campaign (180 Levels, 528 Max Earnable Stars)**: Worlds 1–3 (Casual & Hardcore), Tutorial (7), Extra (11), Bonus 1–6 (54), hidden mini-game *The Possible Game*, **8 playable characters**, 32 Secret Items, 18 Missions, 30 Hz **PB Ghost Replay**, **World Rush (`[G]`)**, **Practice Checkpoints (`[K]`/`[L]`)**, **Quick-Switch Hero (`[Q]`)**, UFO interior boarding, and 3-Stage Giant Mode.

![MiniDash Jukebox & Sound Test — Live 16-Band Spectrum](docs/jukebox.png)

![MiniDash Synthwave / Cyber-Neon HLSL Shader](docs/vfx_synthwave.png)

![MiniDash Sketchbook & Halftone HLSL Shader](docs/vfx_sketch.png)

![MiniDash D3D11 HDR Bloom & 16-Light Dynamic Dark Lighting](docs/vfx_dark_bloom.png)

![MiniDash 5-Tab Control Panel — Tab 5 Shader VFX](docs/tuning_panel.png)

![MiniDash Classic PC Level Editor — 5 Tabs / 102 Items](docs/level_editor.png)

![MiniDash Level Select — 4-Tier GOLD, Mushroom Badges & Secret Radar](docs/level_select.png)

---

## Controls

| Action | Keyboard / Mouse | Gamepad (XInput) |
| --- | --- | --- |
| Move Left / Right | `A` / `D` or `Left` / `Right` (SOCD last-input priority) | D-Pad / Left Stick |
| Jump / Double Jump / Ceiling Cling | `Space`, `W`, `Up`, `Z` (Left Click in Mini-Game) | `A` |
| **Cyber-Ink**: Dash / 360° Slash & Parry | `Shift` / `X` / `C` / `RMB` (Dash) · `LMB` / `J` (Aimed Slash & Parry) | `X`/`Y`/`B`/`RT` (Dash) |
| **Classic**: Character Special Ability | `X`, `Shift`, `C` | `X`, `Y`, `B`, `RT` |
| Activate Shield / Slow Motion (Classic) | `E` (Shield) / `F` (Slow-Mo, locked in Rush) | `LB`/`LT` (Shield), `RB` (Slow-Mo) |
| Quick-Switch Hero (Classic) | `Q` (locked in Rush) | — |
| Practice Checkpoint (Place / Clear) | `K` / `L` | — |
| Jukebox / In-Game Mini Jukebox | `J` (Launcher / InkHub / Classic Menu / In-Game) | — |
| Launch World Rush (Classic) | `G` (on Level Select) | — |
| Camera Zoom (Gameplay / Editor) | `Mouse Wheel` (`±5%`) / `Middle Click` (`100%` reset) | — |
| Control & Debug Panel | `F5` / `F6` (Classic: 5-Tab · Cyber-Ink: Isolated 3-Tab) | — |
| UI Skin, Language & Font Settings | `F8` (anywhere) · `F9` (quick EN / 简体中文 toggle) | — |
| Level Editors (Classic & Cyber-Ink) | `E` from Classic Menu (`.mdlvl`) or Cyber-Ink Hub (`.mdink`) · `F5` (Playtest) · `Shift+F5` (Play From Cursor) | — |
| Level Editor Tools | `T` (Templates), `B` (Backdrops/Scene), `L`/`Tab` (Library), `Alt+Click` (Multi-Select), `Shift+Drag` (Box Select), `Ctrl+S` (Save), `Ctrl+Shift+S` (Export), `Ctrl+O` (Import), `F2` (Rename), `G` (Grid), `Ctrl+A`/`D`/`Z`/`Y`, `F` (Flip), `Del` | — |
| Pause / Restart / Map / Debug | `Esc`/`P` (Pause), `R` (Restart), `M`/`Tab` (Map), `F1` (Hitboxes & FPS) | `Start` / `Back` |
| Widescreen / Fullscreen | `F10` (16:9 Widescreen) · `F11` / `Alt+Enter` (Fullscreen) | — |

---

## Building, Packaging & Automated Verification

### Prerequisites
- Windows with **Visual Studio 2019** (or newer MSVC Build Tools with Windows SDK)

### Build & Package
```bat
cd win_client
build.bat              # Outputs win_client\build\MiniDash.exe (.obj isolated in build\obj\)
package_portable.bat   # Builds and zips release\MiniDash_Windows_Portable.zip
```
`win_client/CMakeLists.txt` is also synchronized with all native sources (including `InkLevelEditor.cpp`).

### Automated Verification
```bat
win_client\build\MiniDash.exe --test-all-levels
win_client\build\MiniDash.exe --test-play
win_client\build\MiniDash.exe --test-p0-p1
```
Pre-built portable Windows binaries (`MiniDash_Windows_Portable.zip`) are available on the [Releases](https://github.com/Marshal1l/MiniDash/releases) page.

---

## Project Structure & Runtime Data Layout

```text
MiniDash/
├── README.md
├── docs/                             # Modular design suite (DESIGN, ENGINE_AND_RENDERING, CLASSIC_MINIDASH,
│                                     # CYBER_INK_EDITION, LEVEL_EDITORS_AND_TESTING), portable_README.txt, EN PNGs
├── win_client/                       # C++17 source (engine/, game/, platform/, third_party/), assets/, build.bat, CMakeLists.txt
├── win_client/build/                 # Compiled MiniDash.exe, build/obj/, and EXE-anchored userdata/
└── analysis/                         # Reverse-engineering & asset/level audit scripts
```

```text
MiniDash.exe
assets/game/                          # Read-only game assets (fonts/, backgrounds/ incl. 17 Cyber-Ink assets)
userdata/                             # Mutable runtime player data anchored beside MiniDash.exe
  saves/minidash_save.cfg             # Classic campaign progress, settings, UI skin, font config, VFX, Rush PBs
  saves/ink_save.cfg                  # Cyber-Ink progress (cleared, bestTime, stars, NO-HIT, ALL PEARLS)
  ghosts/lvl_<id>.gho                 # 30 Hz Classic PB ghost replays
  levels/*.mdlvl                      # Classic Level Editor self-managed library
  ink_levels/*.mdink                  # Cyber-Ink Level Editor self-managed library
  fonts/*.ttf|*.otf                   # Optional user-imported custom UI fonts ([F8])
```
