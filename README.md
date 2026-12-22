# MiniDash (Windows Native Port — v1.2.0)

A pure native Windows C++17 port of **Mini Dash**, faithfully reconstructed from the original `lib_mini_dash_ndk.so` game engine and binary level/atlas assets with zero external runtime DLL dependencies (`/MT`), featuring a **major v1.2.0 UI & typography overhaul**, **built-in 霞鹜文楷 (LXGW WenKai)**, **EN/ZH bilingual support**, an upgraded **PC Level Editor** with **180 official templates & 69 backgrounds**, a live **Control & Debug Panel (`[F5]`/`[F6]`)**, and **3-Stage Giant Mode**.

![MiniDash Main Menu](docs/main_menu.png)

![MiniDash Gameplay](docs/gameplay.png)

## What's New in v1.2.0 — Major UI & Typography Overhaul

- **Beveled Arcade Gradient UI & Box-to-Font Proportions**: Complete visual redesign across the Main Menu (clean, iconic `MINIDASH` hero title without clutter), World Select, Level Select, Character & Power-Up Shop, Secrets Gallery, Missions, Pause Menu, Level Complete overlay, modals, and the entire Level Editor. Upgraded `emPx` glyph rasterization and dynamic `GetLineHeight()` centering ensure crisp, balanced, dead-centered text inside every button and card across both EN and ZH at `85%–125%` font scales.
- **Built-in 霞鹜文楷 (`WENKAI / 霞鹜文楷`, SIL OFL 1.1) & EN/ZH Bilingual Support (`[F9]` / `[F8]`)**: Bundles `LXGWWenKaiLite-Medium.ttf` (v1.530) with dynamic CJK glyph shelf caching and zero external DLLs. Switch instantaneously between **English** and **简体中文** with **`F9`** (or via the Main Menu toggle / **`F8`** Language & Font Settings modal).
- **Level Editor Major Upgrade**:
  - **Intuitive Naming & Widened `164px` Inspector**: Eliminates cryptic single-character abbreviations across the top toolbar, inspector rows, all 37 palette items, canvas spawn beacon, and library modal.
  - **180-Level Official Template Picker (`[T]`)**: Create a new editable level from **any** of the 180 official levels across all 11 packs (Tutorial, Worlds 1–3 Casual/Hardcore, Extra, Bonus 1–6) with lossless footer theme tagging (`MDTH`) across edit, undo/redo, save/reload, and playtest.
  - **69-Background Visual Gallery (`[B]`)**: Excavates all **57 original APK backgrounds** (including unused `bgId=35` and 17 previously unexposed map/hardcore/mini-game/UI panoramas) plus **12 curated CC0 / OGA-BY 3.0 web backgrounds** (`960×640` JPEG), with `3×2` live thumbnail previews, independent tileset-style mixing, and seamless alternating mirror-wrap tiling in both Editor and Gameplay.
- **Live Control & Debug Panel (`[F5]` / `[F6]`) & 3-Stage Giant Mode**: Adjust game speed, air jumps, movement speed, jump power, gravity, invincibility, zero-cooldown, camera zoom, telemetry HUD, presets, and one-click reset. Green Grow Portals (`tid=653`) now step `Mini → Normal → Giant` (`1.45×` scale, heavy landings, instant brick smashing) and match the Control Panel's `GIANT / 巨大` size override.
- **HDMI / DWM / OpenGL Freeze Hardening**: Exports Hybrid GPU preference symbols (`NvOptimusEnablement`, `AmdPowerXpressRequestHighPerformance`), plus font-cache anti-thrash protection, scale preservation across resize, and per-frame bake budgeting.

![MiniDash Language & Font Settings — LXGW WenKai](docs/font_settings.png)

![MiniDash World Select](docs/world_select.png)

![MiniDash Level Select — 4-Tier GOLD, Mushroom Badges & Secret Radar](docs/level_select.png)

## Built-in PC Level Editor & Self-Managed Library

Launch directly from the Main Menu (**`E`** or **`LEVEL EDITOR`**):

- **4-Tab Object Palette & 10 Visual Themes**: `TERRAIN` (`地形`), `HAZARDS` (`陷阱`), `GIZMOS` (`机关`), and `GOALS` (`目标`) with clear localized names for all 37 placeable objects and 10 mixable world tilesets (`W1`–`W3`, `B1`–`B6`, `TUT`).
- **Grid Snap, Track Previews & `164px` Property Inspector**: Snap sizes (`20 / 40 / 10 / OFF`), visual linear/orbit motion path arrows, full parameter editing (`FLIP X`, `ROT 90°`, `AIM DEG`, `MOVE VX/VY`, `TIME X/Y`, `PAUSE`, `ORBIT R/W`, `SWING`, `P1`, `CLONE`, `DELETE`), 64-step Undo/Redo, and 180-level Official Template Picker (`[T]`).
- **69-Background Visual Gallery (`[B]`)**: Browse 6 categorized tabs (`W1`, `W2`, `W3`, `BONUS`, `VAULT`, `WEB`) with live `3×2` thumbnails and mix any background freely with any tileset style.
- **Batch Editing Suite**: Marquee box multi-select (`MOVE` mode or `Shift+Drag`), batch drag-move (zero grid drift), batch **Flip (`F`)**, **Clone (`Ctrl+D`)**, **Delete (`Del`)**, **Select All (`Ctrl+A`)**, left-click hold flush grid-paint, right-click hold continuous paint-erase, and 2-click **Clear (`CLEAR`/`SURE?`)** — every batch action is single-step `Ctrl+Z` undoable.
- **One-Click Live Playtest (`F5`) & Self-Managed Library (`userdata/levels/`)**: Press **`L`**, **`Tab`**, or click **`LIB(N)`** to manage, inline-rename (`F2`), clone, export (`.mdlvl`/`.txt`), or delete custom levels. **`SAVE` (`Ctrl+S`)** saves automatically, and **`IMPORT` (`Ctrl+O`)** validates and copies external files into `userdata/levels/`.

![MiniDash PC Level Editor](docs/level_editor.png)

![MiniDash Official Level Template Picker (180 Levels)](docs/editor_templates.png)

![MiniDash Background & Theme Gallery (69 Backgrounds)](docs/editor_backgrounds.png)

![MiniDash Self-Managed Custom Level Library](docs/level_library.png)

![MiniDash Control & Debug Panel (F5/F6)](docs/tuning_panel.png)

## Features

- **Complete Campaign, Bonus Worlds & Hidden Mini-Game (180 Levels, 528 Max Earnable Stars)**
  - **Main Worlds 1 – 3** (Doodle Land, Industrial Zone, Clay Town — Casual & Hardcore modes)
  - **Tutorial (7)** & **Extra Secret Levels (11)** (`EXTRA` includes 4 dev sandboxes without Exit Doors; exact cap is `176 × 3 = 528`)
  - **Bonus Worlds 1 – 6** (Retro City, Mini Boy, 8 Bit, Black & White, Pocket ZX, Only One — 54 levels)
  - **Hidden Mini-Game**: *The Possible Game* (`level20`, accessible from the Main Menu via **`H`** or from the **EXTRA** pack), with its own dedicated victory screen and **Possible Guy** unlock
- **8 Playable Characters, Power-Ups, Secrets & Missions**
  - **8 Playable Heroes** with NDK-accurate hitboxes, gravity, animations, and active abilities: *Mini Dash*, *Demon* (fire dash), *Mr. Jario* (hover float + high jump), *Slicker* (sky-rocket burst), *Superstar* (half-gravity + instant dive), *Stickman* (wall-phase blink), *Zombie Boy* (gravity flip), and *Possible Guy* (high-G mini-game cube hero)
  - **In-Game Shop & Power-Ups**: *Shield* (`[E]`, survives 1 hazard hit + 2.0 s invulnerability with companion pixie), *Slow Motion* (`[F]`, 0.5× time scale for 8 s with companion pixie), *Shroom Magnet*, and 3-Mushroom Level Skip
  - **32 Collectible Secret Items Gallery** and **18 Tracked Missions / Achievements** with unlock toast notifications
- **PC Enhancements**
  - **4-Tier Rating & Level Select Indicators**: Official **GOLD** (*Golden Gamepad / PERFECT TIME!!*) vs 1/2/3 green stars, automatic legacy save upgrade to GOLD when `bestTime <= goldTime`, bright/dim mushroom collection badges, and **Secret Item Radar** (`?` uncollected / gold `S` collected across all 32 secrets)
  - **Speedrun PB Ghost Replay**: 30 Hz binary ghost recording (`userdata/ghosts/lvl_<id>.gho`), interpolated cyan PB ghost with cannon-interior hiding, Giant/Mini state sync, and exit-frame capture
  - **WORLD RUSH Speedrun Gauntlet (`[G]`)**: Continuous per-pack speedrun mode with cumulative timer, death counter, Rush PBs, and pure speedrun rules
  - **Practice Mode Checkpoints (`[K]` / `[L]`)**: Full state snapshot/restore including `SwitchButton`, `BreakBrick`, `ToggleBlock`, deathballs, size state, and moving/orbiting platform phases
  - **Quick-Switch Hero (`[Q]`) & Game Feel / Juice**: Instant mid-level hero switching, procedural squash & stretch, kinetic additive afterimages, tactile micro-hitstop, session death markers, and BGM time-dilation during Slow-Mo
- **Faithful Physics, Rendering & Cross-PC Portability**
  - **360 Hz Substep Physics** with smooth high-refresh render interpolation (per-monitor refresh rate detection up to 240 Hz+)
  - **Dynamic TrueType Font Engine & Live Customizer (`[F8]`)**: Renders crisp 1:1 physical-pixel-snapped TrueType fonts natively via GDI+ (zero extra DLLs). Default **`NUNITO`**, plus **`OUTFIT`**, **`BAHNSCHRIFT`**, **`YAHEI / 微软雅黑`**, **`WENKAI / 霞鹜文楷`** (`LXGWWenKaiLite-Medium.ttf`, SIL OFL 1.1), **`FREDOKA`**, **`JETBRAINS MONO`**, **`PIXEL ARCADE`** (`GL_NEAREST`), **`CLASSIC ORIG`**, and user-imported `.ttf`/`.otf` fonts in `userdata/fonts/`
  - **True Portable Distribution**: Statically linked (`/MT`) x64 executable using only built-in Windows OS DLLs (`USER32`, `GDI32`, `OPENGL32`, `gdiplus`, `WINMM`, `COMDLG32`, `KERNEL32`). Runs from **any directory including Chinese/non-ASCII paths and spaces**, with automatic non-destructive migration of legacy saves/ghosts/levels into `userdata/`

## Controls

| Action | Keyboard / Mouse | Gamepad (XInput) |
| --- | --- | --- |
| Move Left / Right | `A` / `D` or `Left` / `Right` (SOCD last-input priority) | D-Pad / Left Stick |
| Jump / Double Jump / Ceiling Cling | `Space`, `W`, `Up`, `Z` (Left Click in Mini-Game) | `A` |
| Character Special Ability | `X`, `Shift`, `C` | `X`, `Y`, `B`, `RT` |
| Activate Shield / Slow Motion | `E` (Shield) / `F` (Slow-Mo, locked in Rush) | `LB` / `LT` (Shield), `RB` (Slow-Mo) |
| Quick-Switch Hero | `Q` (locked in Rush) | — |
| Practice Checkpoint (Place / Clear) | `K` / `L` | — |
| Launch World Rush | `G` (on Level Select) | — |
| Control & Debug Panel (`WorldTuning`) | `F5` / `F6` (in-game) | — |
| Language & Font Settings | `F8` (anywhere, or Main Menu / Pause Menu) | — |
| Quick Toggle Language (EN / 简体中文) | `F9` (anywhere) | — |
| Level Editor (Main Menu / Playtest) | `E` (Open) / `F5` (Playtest ↔ Edit) | — |
| Level Editor Tools | `T` (180 Official Templates), `B` (69 Backgrounds Gallery), `L`/`Tab` (Library), `Ctrl+S` (Save), `Ctrl+Shift+S` (Export), `Ctrl+O` (Import), `F2` (Rename), `V` (Place/Move), `G` (Grid), `Ctrl+A` (Select All), `Ctrl+D` (Clone), `F` (Flip), `Del` (Delete), `Shift+Drag` (Box Select), `LMB/RMB Drag` (Paint/Erase), `Ctrl+Z`/`Y` (Undo/Redo) | — |
| Pause / Options | `Esc` or `P` | `Start` |
| Restart Level | `R` | `Back` |
| World / Level Select | `M` or `Tab` | `B` (Back in menus) |
| Menu Navigation | Arrows / `WASD` / Mouse Click / **Mouse Wheel** | D-Pad / Left Stick / `A` / `B` |
| Previous / Next Level | `[` / `]` (or `PageUp` / `PageDown`) | — |
| Quick Jump to Packs | `1`–`4` (Main/Tutorial), `5`–`0` (Bonus 1–6) | — |
| Launch Hidden Mini-Game | `H` (on Main Menu) | — |
| Toggle 16:9 Widescreen | `F10` (or Pause Menu) | — |
| Toggle Fullscreen | `F11` or `Alt+Enter` (or Pause Menu) | — |
| Toggle Debug Hitboxes & FPS | `F1` | — |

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
Optional screenshot capture helpers:
```bat
win_client\build\MiniDash.exe --zh --font wenkai --screenshot 1 out.bmp
win_client\build\MiniDash.exe --en --font wenkai --screenshot-screen mainmenu menu.bmp
win_client\build\MiniDash.exe --zh --font wenkai --screenshot-screen editor_template tmpl.bmp
win_client\build\MiniDash.exe --zh --font wenkai --screenshot-screen editor_bg_web bgs.bmp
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
  backgrounds/                  # Curated CC0 / OGA-BY 3.0 960x640 web backgrounds (+ BG_LICENSES.txt)
userdata/                       # All player data, anchored beside MiniDash.exe regardless of working directory
  saves/minidash_save.cfg       # Campaign progress, settings, language, font config, Rush PBs
  ghosts/lvl_<id>.gho           # 30 Hz PB ghost replays
  levels/*.mdlvl                # Level Editor self-managed custom levels (imports copy here automatically)
  fonts/*.ttf|*.otf             # Optional user-imported custom UI fonts (selectable in [F8] Font Settings)
```
