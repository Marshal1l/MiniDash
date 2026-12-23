# MiniDash (Windows Native Port — v2.1.0)

A pure native Windows C++17 port of **Mini Dash**, faithfully reconstructed from the original `lib_mini_dash_ndk.so` game engine and binary level/atlas assets with zero external runtime DLL dependencies (`/MT`). **v2.1.0** upgrades the standalone campaign into the **10-Stage Cyber-Ink Edition** — fusing *Katana ZERO*-inspired neon cyber aesthetics with Song Shan-Shui ink-wash art, **7 Nano Banana backdrops, 4 transparent sprites/VFX, 6 brand-new stages (Stages 5–10) with dedicated mechanisms (`tid 905..913`), a 6-HP Floating Mecha-Shrine Boss #2, a 10-stage scrollable Hub, an isolated 3-tab Cyber-Ink F5 Control Panel, and critical stability fixes** — alongside the complete **Classic MiniDash** campaign (180 levels, D3D11 HDR Shader VFX, Jukebox, 5 UI skins, 102-item PC Level Editor).

![MiniDash Dual-Edition Launcher — Classic & Cyber-Ink Edition](docs/launcher_dual.png)

![MiniDash Main Menu](docs/main_menu.png)

![MiniDash Gameplay — D3D11 CAS HD](docs/gameplay.png)

## What's New in v2.1.0 — Cyber-Ink 10-Stage Expansion

- **Cyber-Ink Art & Audio Overhaul (*Katana ZERO* × Song Sumi-e)**: Refreshed the standalone edition (`retroMode == 7`) with **7 custom `1280×720` Nano Banana backdrops** (`ink_cyber_hub`, `dawn`, `dusk`, `storm`, `bloodmoon`, `facility`, `rooftop`), **4 RGBA transparent sprites/VFX** (`ink_sprite_boss2`, simplified minimalist sentinel drone orb `ink_sprite_turret`, `ink_vfx_portal`, `ink_vfx_burst`), soft muted ambient particles (replacing sharp red shards), and a dark-synth sub-bass audio overlay layered beneath the procedural Guqin/Xiao & war drums.
- **6 New Stages (Stages 5–10) & Dedicated Stage Mechanisms (`tid 905..913`)**: Built purely around the core moveset (Move, Jump/Double-Jump, Wall-Cling/Wall-Jump, Brief Horizontal Dash, Normal Omni-Slash/Parry — zero new player abilities), with all new props strictly isolated from Classic (`tid < 900`):
  - **Stage 5 — *LASER SWITCH*** · **Stage 6 — *CONVEYOR BLITZ*** · **Stage 7 — *ELEVATOR SHAFT*** · **Stage 8 — *PORTAL FOLD*** · **Stage 9 — *PURGE ESCAPE*** · **Stage 10 — *MECHA BOSS***
  - **New Mechanisms**: Floor Pressure Switches (`905`), Switch Gates/Shortcut Bridges (`906`), Periodic Pulse Laser Emitters (`907` with minimalist drone orbs + directional nozzle ticks), Triggered Rising Elevators (`908` with smooth carry), Advancing Laser Purge Walls (`909`), Color-Coded Paired Warp Portals (`911`), Homing Missile Turrets (`912`, parry clears turn-rate to blast turrets/Boss), and Periodic Flame Vents (`913`).
- **Stage 10 Boss #2 — *Mecha-Shrine Core* (`tid=910`, `6 HP`)**: Pure ground/wall/dash duel with **0 bounce lanterns**, 3 telegraphed attacks (3-orb fan + P2 homing missile, sweeping laser, dive slam + stagger stun), and a Phase-2 dormant crow summon.
- **10-Stage Scrollable Cyber-Ink Hub**: Upgraded Hub with 4 visible rows, neon cyan scrollbar, hotkeys `1..9`/`0`, and live Boss #2 preview card, persisting all 10 stage records in `userdata/saves/ink_save.cfg`.
- **Isolated 3-Tab Cyber-Ink F5 Control Panel**: Split `m_inkTuning` from Classic's `m_classicTuning` profile. Inside Cyber-Ink, `F5`/`F6` opens a dedicated obsidian-glass **3-tab panel** (`1. PHYS`, `2. ASSIST`, `3. DISPLAY`) free of Classic-only options (`HERO SIZE`, `INF POWERUPS`, `ACTIVE HERO`, `THEME`, `RETRO FILTER`, `DARK LIGHTING`), with luminous text unaffected by Classic's light Kraft Paper skin.
- **Stability & Isolation Fixes**: Disabled Windows IME during play and added `ReconcileStuckKeys()` to prevent phantom continuous leftward movement; eliminated Cyber-Ink dash screen flicker; fixed Boss #1 parry-execute crash and post-kill respawn failure; decoupled UI skin (`ui_skin=5` Kraft Paper) from Classic gameplay `vfxRetroFilter`.

![Cyber-Ink 10-Stage Scrollable Hub](docs/ink_hub.png)

![Cyber-Ink Stage 5 — Laser Switch](docs/ink_stage5.png)

![Cyber-Ink Stage 8 — Portal Fold](docs/ink_stage8.png)

![Cyber-Ink Stage 9 — Purge Escape](docs/ink_stage9.png)

![Cyber-Ink Stage 10 — Mecha Boss](docs/ink_stage10.png)

![Cyber-Ink Isolated 3-Tab F5 Control Panel](docs/ink_tuning_panel.png)

## Carried Over from v2.0.0 — Standalone Ink Engine Foundation

- **Dual-Edition Split & Strict Isolation**: The unified Launcher routes cleanly between **Classic MiniDash** and the **Standalone Ink Edition** (`InkEdition.{h,cpp}`, `InkEngineRenderer.{h,cpp}`, `InkStageBuilder.{h,cpp}`). Classic physics, shop items, ghosts, campaign stats, `minidash_save.cfg`, and `HgeFont` glyph buckets are 100% isolated — switching editions never contaminates Classic records or blurs the FPS readout (per-`(effectMode, pxH)` bucket caching).
- **Procedural Song Shan-Shui Ink-Wash Art Pipeline (`retroMode == 7`)**: Embedded HLSL Xuan-paper scroll shader supporting **4 distinct moods** (*Dawn Celadon*, *Dusk Vermilion*, *Storm Night*, *Blood-Moon Temple*) with 3-layer karst ridges, drifting mist/cloud ribbons, merged calligraphy cliff contours with ax-cut rock facets and upturned pavilion eaves, interactive ink splatters/trails, and a slamming **Xuan Calligraphy Scroll + Vermilion-Gold Seal** clear celebration.
- **Ink Dash, 360° Omni-Slash & Projectile Parry Reflection**:
  - **Zero-shake lateral Ink Dash** (`Shift` / `X` / `C` / `RMB`) with bamboo-screen shatter and shockwave i-frames.
  - **360° Omni-Directional Slash & Aerial Pogo** (`LMB` / `J`) to cleave screens, pop sky-lanterns, slay monsters, and refresh dash charge.
  - **Parry Reflection**: Slashing enemy cinnabar ink-orbs deflects them along the blade vector (with ±22° / `440 px` soft lock-assist) at `320 px/s` as friendly golden-cinnabar blade orbs that slay Talisman Spirits, Ink Onis, Awakening Crows, and Wisps, shatter screens, and break Boss seals — accompanied by crisp `0.036 s` hitstop, golden sparks, dash refresh, `"ink_parry"` metallic-guqin SFX, and **zero camera shake**.
- **4 Handcrafted Original Stages & Moving Ink Enemies**:
  - **Stage 1 — *Mist Peaks*** (Dawn Celadon), **Stage 2 — *Dusk Bamboo*** (Dusk Vermilion), **Stage 3 — *Storm Tower*** (Storm Night with dynamic 16-light lanterns & lightning), and **Stage 4 — *Blood-Moon Temple*** (Boss Arena).
  - Features patrolling **Ink Onis** (`tid=901`), hovering **Cinnabar Talisman Spirits** (`tid=902`), **Awakening Ink Crows** (`tid=195`), **Winged Wisps** (`tid=173`), **Pendulum Halberds** (`tid=182`), **Bamboo Wind-Springs** (`tid=903`), Lotus Pools, Sinking Slabs, and Frost Slabs.
- **Stage 4 Boss Duel — *Blood-Moon Blade***:
  - Compact moonlit courtyard with flanking upturned temple pillars, warm dynamic stone lamps, and **0 bounce lanterns** for focused ground, wall, and dash combat space.
  - **5 HP** displayed diegetically as **5 floating cinnabar-gold seals** above the Boss plus a top-center seal tracker; each broken seal accelerates attack cadence.
  - **3 Clear Telegraphed Moves**: *Iai Dash-Slash* (pogo-parryable), *Cinnabar Orb Barrage* (1→2→3 parry-returnable orbs), and *Leap Slam & Dual Ground Shockwaves* (evadable via Ink Dash i-frames or overhead lanterns).
  - **Kill Climax**: Final blow freezes a dramatic `0.44 s` high-contrast black/Xuan-white diagonal calligraphy cleave with shattering seal shards before stamping the ultimate Gold Seal (`BOSS SLAIN!` / `NO-HIT!`).
- **Independent `userdata/saves/ink_save.cfg`**: Physically isolated from `minidash_save.cfg`; persists per-stage clear status, best time, Gold/Jade seal tier, **`NO-HIT`** stamp, and **`ALL PEARLS`** record directly on the 4-card Ink Hub.
- **Zero-Asset Procedural Pentatonic Guqin / Xiao + Phase-Locked War Drums**: Synthesized in-memory at 44.1 kHz stereo inside `AudioSystem` (`ink_bgm_guqin`, `ink_bgm_storm`, sample-locked 120 BPM `ink_bgm_drums` war drums + bamboo clapper, `ink_parry`, `ink_boss_wave`, and full Ink SFX suite). Combat intensity dynamically ramps the war-drum stem up during Crow awakenings, Talisman Spirit encounters, slash combos, and Boss phases — muting seamlessly when exploring or returning to Classic.

![Ink Edition Stage 1 — Mist Peaks (Dawn Celadon)](docs/ink_stage1_dawn.png)

![Ink Edition Stage 4 — Blood-Moon Blade Boss Duel](docs/ink_boss_arena.png)

![Ink Edition Boss Kill Climax — Negative-Space Cleave](docs/ink_boss_kill.png)

![Ink-Wash Clear Celebration — Xuan Scroll & Gold Seal](docs/ink_seal_clear.png)

## What's New in v1.3.1 — Audio-Reactive VFX, Jukebox, 5 UI Skins & Advanced Editor

- **Audio-Reactive World & Jukebox / In-Game Mini Jukebox (`[J]`)**: Real-time 16-band Goertzel spectrum drives dynamic bloom, lighting, and shader pulsing. Includes a full **Jukebox / Sound Test** room (10 BGM tracks + categorized SFX auditioning with live spectrum bars) plus a compact in-game BGM switcher that defaults to each level's original soundtrack.
- **2 Stylized HLSL Art Filters & Extreme Weather**:
  - **Synthwave / Cyber-Neon**: Sobel edge extraction with glowing cyan/magenta HDR outlines and scrolling perspective grid.
  - **Sketchbook & Halftone**: Watercolor paper tooth, low-framerate hand-drawn pencil boil, and comic halftone shading.
  - **Thunderstorm Night Rain** (slanted rain, splashes, lightning flash + procedural thunder rumble) and **Volcanic Heat Haze** (localized fire/lava refraction shader distortion).
- **5 Switchable UI Skins (`[F8]`) & Borderless Gameplay HUD**: *Classic Arcade Blue-Gold*, *Kraft Paper* (tuned dark-brown ink contrast), *Industrial Hazard*, *Cyber-Neon Purple*, and *MiniBoy Pixel Green*, paired with a clean borderless in-game HUD.
- **16-Light Expanded Prop System & Level Editor Upgrades**: Decorative lamps (`tid=70/74`), fireballs, lasers, mushrooms, portals, and shields all participate in the 16-light table. Level Editor adds **parent-child visual linking (`parentUid`)**, per-rect **layer / passable / RGBA tint** editing, **`Alt+Click` multi-select** with crisp deep-red selection outlines, **canvas mouse-wheel zoom**, and **Play From Cursor (`Shift+F5`)**.

![MiniDash Jukebox & Sound Test — Live 16-Band Spectrum](docs/jukebox.png)

![MiniDash Synthwave / Cyber-Neon HLSL Shader](docs/vfx_synthwave.png)

![MiniDash Sketchbook & Halftone HLSL Shader](docs/vfx_sketch.png)

> **Carried over from v1.3.0 & v1.2.0**: Direct3D 11 + DXGI Flip Model HDR/Bloom/CAS pipeline (with WARP software fallback), **WYSIWYG 10-world tileset skinning** with live 5-tile sample strip, **5-tab Control Panel (`[F5]`/`[F6]`)**, **official mouse-wheel camera zoom (`60%–180%`)**, **5-tab / 102-item PC Level Editor**, **180-level Template Picker (`[T]`)**, **69-Background Gallery (`[B]`)**, **霞鹜文楷 (`LXGWWenKaiLite-Medium.ttf`) & EN/ZH bilingual UI (`[F9]`/`[F8]`)**, **3-Stage Giant Mode**, **UFO interior boarding**, and **multi-death / Checkpoint rolling-log stability hardening**.

![MiniDash D3D11 HDR Bloom & 16-Light Dynamic Dark Lighting](docs/vfx_dark_bloom.png)

![MiniDash 5-Tab Control Panel — Tab 5 Shader VFX](docs/tuning_panel.png)

![MiniDash 5-Tab Control Panel — Tab 4 Theme & Live Tileset Preview](docs/tuning_theme.png)

![MiniDash Language & Font Settings — LXGW WenKai](docs/font_settings.png)

![MiniDash World Select](docs/world_select.png)

![MiniDash Level Select — 4-Tier GOLD, Mushroom Badges & Secret Radar](docs/level_select.png)

## Built-in PC Level Editor & Self-Managed Library

Launch directly from the Classic Main Menu (**`E`** or **`LEVEL EDITOR`**):

- **5-Tab Object Palette (102 Items) & 10 Live World Tilesets**: `TERRAIN` (33), `HAZARDS` (29), `GIZMOS` (14), `GOALS` (6), and `DECOR` (20) with `< 1/3 >` pagination, proportional thumbnails, real-time WYSIWYG tileset skinning across 10 mixable world palettes (`W1`–`W3`, `B1`–`B6`, `TUT`), and synchronized BGM/footsteps/weather on playtest.
- **Fine Grid Snap, Parent-Child Links, Track Previews & Property Inspector**: Snap sizes (`5 / 10 / 20 / 40 / OFF`), visual linear/orbit motion paths & **`parentUid` linkage lines**, free `W×H` resizing (`10..400px`), per-rect **`layer` / `isPassable` / RGBA tint**, **canvas mouse-wheel zoom**, 64-step Undo/Redo, and 180-level Official Template Picker (`[T]`).
- **69-Background Visual Gallery (`[B]`)**: Browse 6 categorized tabs (`W1`, `W2`, `W3`, `BONUS`, `VAULT`, `WEB`) with live `3×2` thumbnails and mix any background freely with any tileset style.
- **Batch Editing Suite**: Marquee box multi-select (`MOVE` mode or `Shift+Drag`), **`Alt+Click` additive multi-select** with high-contrast deep-red outlines, batch drag-move, **Flip (`F`)**, **Clone (`Ctrl+D`)**, **Delete (`Del`)**, **Select All (`Ctrl+A`)**, left-click hold flush grid-paint, right-click hold erase, and 2-click **Clear (`CLEAR`/`SURE?`)** — every batch action is single-step `Ctrl+Z` undoable.
- **Live Playtest (`F5` / `Shift+F5`) & Self-Managed Library (`userdata/levels/`)**: Playtest from spawn (`F5`) or **Play From Cursor (`Shift+F5`)**. Press **`L`**, **`Tab`**, or click **`LIB(N)`** to manage, inline-rename (`F2`), clone, export (`.mdlvl`/`.txt`), or delete custom levels. **`SAVE` (`Ctrl+S`)** saves automatically, and **`IMPORT` (`Ctrl+O`)** validates and copies external files into `userdata/levels/`.

![MiniDash PC Level Editor — 5 Tabs / 102 Items](docs/level_editor.png)

![MiniDash Official Level Template Picker (180 Levels)](docs/editor_templates.png)

![MiniDash Background & Theme Gallery (69 Backgrounds)](docs/editor_backgrounds.png)

![MiniDash Self-Managed Custom Level Library](docs/level_library.png)

## Features

- **Complete Classic Campaign, Bonus Worlds & Hidden Mini-Game (180 Levels, 528 Max Earnable Stars)**
  - **Main Worlds 1 – 3** (Doodle Land, Industrial Zone, Clay Town — Casual & Hardcore modes)
  - **Tutorial (7)** & **Extra Secret Levels (11)** (`EXTRA` includes 4 dev sandboxes without Exit Doors; exact cap is `176 × 3 = 528`)
  - **Bonus Worlds 1 – 6** (Retro City, Mini Boy, 8 Bit, Black & White, Pocket ZX, Only One — 54 levels)
  - **Hidden Mini-Game**: *The Possible Game* (`level20`, accessible from Classic Main Menu via **`H`** or **EXTRA** pack), unlocking **Possible Guy**
- **8 Playable Characters, Power-Ups, Secrets & Missions**: *Mini Dash*, *Demon*, *Mr. Jario*, *Slicker*, *Superstar*, *Stickman*, *Zombie Boy*, and *Possible Guy*; Shield (`[E]`), Slow-Mo (`[F]`), Shroom Magnet, 3-Mushroom Skip; **32 Secret Items** and **18 Missions**.
- **PC Enhancements**: 4-tier **GOLD** rating & mushroom collection badges, Secret Item Radar, 30 Hz **PB Ghost Replay**, **World Rush (`[G]`)**, **Practice Checkpoints (`[K]`/`[L]`)**, **Quick-Switch Hero (`[Q]`)**, **Jukebox (`[J]`)**, **5 UI Skins (`[F8]`)**, and **1:1 pixel-snapped TrueType fonts** (incl. *Nunito*, *Outfit*, *Fredoka*, *JetBrains Mono*, *Silkscreen*, *Bahnschrift*, *YaHei*, *LXGW WenKai*, and user-imported `.ttf`/`.otf` in `userdata/fonts/`).
- **True Portable Distribution**: Statically linked (`/MT`) x64 executable using only built-in Windows OS DLLs (`USER32`, `GDI32`, `D3D11`, `DXGI`, `D3DCOMPILER`, `gdiplus`, `WINMM`, `OLE32`, `COMDLG32`, `KERNEL32`). Runs from any directory (including spaces or non-ASCII paths).

## Controls

| Action | Keyboard / Mouse | Gamepad (XInput) |
| --- | --- | --- |
| Move Left / Right | `A` / `D` or `Left` / `Right` (SOCD last-input priority) | D-Pad / Left Stick |
| Jump / Double Jump / Ceiling Cling | `Space`, `W`, `Up`, `Z` (Left Click in Mini-Game) | `A` |
| **Ink Edition**: Dash / 360° Slash & Parry | `Shift` / `X` / `C` / `RMB` (Dash) · `LMB` / `J` (Aimed Slash & Parry) | `X`/`Y`/`B`/`RT` (Dash) |
| **Classic**: Character Special Ability | `X`, `Shift`, `C` | `X`, `Y`, `B`, `RT` |
| Activate Shield / Slow Motion (Classic) | `E` (Shield) / `F` (Slow-Mo, locked in Rush) | `LB`/`LT` (Shield), `RB` (Slow-Mo) |
| Quick-Switch Hero (Classic) | `Q` (locked in Rush) | — |
| Practice Checkpoint (Place / Clear) | `K` / `L` | — |
| Jukebox / In-Game Mini Jukebox | `J` (Launcher / InkHub / Classic Menu / In-Game) | — |
| Launch World Rush (Classic) | `G` (on Level Select) | — |
| Camera Zoom (Gameplay / Editor) | `Mouse Wheel` (`±5%`) / `Middle Click` (`100%` reset) | — |
| Control & Debug Panel | `F5` / `F6` (Classic: 5-Tab Physics/Assist/Debug/Theme/VFX · Cyber-Ink: Isolated 3-Tab Phys/Assist/Display) | — |
| UI Skin, Language & Font Settings | `F8` (anywhere) · `F9` (quick EN / 简体中文 toggle) | — |
| Level Editor (Classic Main Menu) | `E` (Open) · `F5` (Playtest) · `Shift+F5` (Play From Cursor) | — |
| Level Editor Tools (5 Tabs / 102 Items) | `T` (Templates), `B` (69 Backgrounds), `L`/`Tab` (Library), `Alt+Click` (Multi-Select), `Shift+Drag` (Box Select), `Ctrl+S` (Save), `Ctrl+Shift+S` (Export), `Ctrl+O` (Import), `F2` (Rename), `G` (Grid), `Ctrl+A`/`D`/`Z`/`Y`, `F` (Flip), `Del` | — |
| Pause / Restart / Map / Debug | `Esc`/`P` (Pause), `R` (Restart), `M`/`Tab` (Map), `F1` (Hitboxes & FPS) | `Start` / `Back` |
| Widescreen / Fullscreen | `F10` (16:9 Widescreen) · `F11` / `Alt+Enter` (Fullscreen) | — |

## Download & Portable Usage

Pre-built portable Windows binaries (`MiniDash_Windows_Portable.zip`) are available on the [Releases](https://github.com/Marshal1l/MiniDash/releases) page.

Extract the archive anywhere (including folders with spaces or non-ASCII characters) and run `MiniDash.exe` directly — no runtime installers or external DLLs required.

## Building & Packaging from Source

### Prerequisites
- Windows with **Visual Studio 2019** (or newer MSVC Build Tools with Windows SDK)

### Build (`build.bat`) & Portable Package (`package_portable.bat`)
```bat
cd win_client
build.bat              # Outputs win_client\build\MiniDash.exe (.obj isolated in build\obj\)
package_portable.bat   # Builds and zips release\MiniDash_Windows_Portable.zip
```

### Automated Verification
```bat
win_client\build\MiniDash.exe --test-all-levels
win_client\build\MiniDash.exe --test-play
win_client\build\MiniDash.exe --test-p0-p1
```
Optional English screenshot capture helpers:
```bat
win_client\build\MiniDash.exe --screenshot-screen launcher launcher.bmp --en
win_client\build\MiniDash.exe --screenshot-screen ink_hub_4stages ink_hub.bmp --en
win_client\build\MiniDash.exe --screenshot-screen ink_boss_arena ink_boss.bmp --en
win_client\build\MiniDash.exe --screenshot-screen jukebox jukebox.bmp --en
win_client\build\MiniDash.exe --screenshot-screen vfx_synthwave synthwave.bmp --en
win_client\build\MiniDash.exe --screenshot-screen vfx_sketch sketch.bmp --en
```

## Project Structure

- `win_client/` — Native C++ source (`engine/`, `game/`, `platform/`, `third_party/`), bundled `assets/` (`fonts/`, `backgrounds/`), `build.bat`, `package_portable.bat`, and `CMakeLists.txt`
- `win_client/build/` — Compiled output (`MiniDash.exe`), isolated MSVC objects (`obj/`), and EXE-anchored runtime data (`userdata/`)
- `analysis/` — Reverse-engineering & asset/level audit scripts
- `docs/DESIGN.md` — [Architecture & Reverse-Engineering Design Document](docs/DESIGN.md)
- `docs/portable_README.txt` — UTF-8 README template bundled into portable releases

### Runtime Data Layout (`MiniDash.exe` directory)

```text
MiniDash.exe
assets/game/                    # Read-only game assets (portable package; dev builds read extracted/assets/game)
  fonts/                        # Bundled SIL OFL 1.1 fonts (incl. LXGWWenKaiLite-Medium.ttf + OFL_LICENSES.txt)
  backgrounds/                  # Curated CC0 / OGA-BY 3.0 web backgrounds + 11 Cyber-Ink Nano Banana assets
userdata/                       # All player data, anchored beside MiniDash.exe regardless of working directory
  saves/minidash_save.cfg       # Classic campaign progress, settings, UI skin, font config, VFX, Rush PBs
  saves/ink_save.cfg            # Standalone Ink Edition progress (cleared, bestTime, stars, NO-HIT, ALL PEARLS)
  ghosts/lvl_<id>.gho           # 30 Hz Classic PB ghost replays
  levels/*.mdlvl                # Level Editor self-managed custom levels (imports copy here automatically)
  fonts/*.ttf|*.otf             # Optional user-imported custom UI fonts (selectable in [F8] Font Settings)
```
