# MiniDash (Windows Native Port — v1.1.0)

A pure native Windows C++17 port of **Mini Dash**, faithfully reconstructed from the original `lib_mini_dash_ndk.so` game engine and binary level/atlas assets with zero external runtime DLL dependencies (`/MT`), now featuring a **built-in PC Level Editor**, **self-managed custom level library**, and **Definitive Edition** enhancements.

![MiniDash Gameplay](docs/gameplay.png)

![MiniDash World Select](docs/world_select.png)

![MiniDash Level Select — 4-Tier GOLD, Mushroom Badges & Secret Radar](docs/level_select.png)

## Built-in PC Level Editor & Self-Managed Library (New in v1.1.0)

Launch directly from the Main Menu (**`E`** or **`LEVEL EDITOR`**):

- **4-Tab Object Palette & 9 Visual Themes**: `TERRAIN` (including Ice, Conveyors, Water, Sand), `HAZARDS` (Spikes, Saws, Traps, Chasers, Guns, Rockets, Lasers, Rollers), `GIZMOS` (Balloons, Bubbles, UFOs, Hero Cannons, Paired Portals, Shrink/Grow Portals, Toggle Blocks, Switch Buttons), and `GOALS` (Spawn, Exit Door, Mushrooms, Secrets, Birds, Fireflies).
- **Grid Snap, Track Previews & Property Inspector**: Snap sizes (`20 / 40 / 10 / OFF`), visual linear/orbit motion path arrows, right-side inspector (`FLIP`, `ROT`, `AIM`, `VX/TX`, `VY/TY`, `PAUSE`, `ORB R/W`, `PEND`, `P1`, `CLONE`, `DELETE`), 64-step Undo/Redo, and official campaign level remixing (`RMX`).
- **One-Click Live Playtest (`F5`)**: Switch instantly between editing and playing your level (isolated from campaign saves, stars, and PB ghosts).
- **Self-Managed Custom Level Library (`userdata/levels/`)**: Press **`L`**, **`Tab`**, or click **`LVLS(N)`** to browse, play, edit, inline rename (`F2`), clone, export (`.mdlvl`/`.txt` for sharing), or delete levels (2-click confirm) without ever picking save locations manually. **`SAVE` (`Ctrl+S`)** auto-saves immediately, and **`IMPORT` (`Ctrl+O`)** validates external `.mdlvl`/`.txt` files and automatically copies them into `userdata/levels/` with collision-safe naming.

![MiniDash PC Level Editor](docs/level_editor.png)

![MiniDash Self-Managed Custom Level Library](docs/level_library.png)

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
- **PC Definitive Edition Enhancements**
  - **4-Tier Rating & Level Select Indicators**: Official **GOLD** (*Golden Gamepad / PERFECT TIME!!*) vs 1/2/3 green stars, automatic legacy save upgrade to GOLD when `bestTime <= goldTime`, bright/dim mushroom collection badges on every Level Select card, and **Secret Item Radar** (`?` uncollected / gold `S` collected across all 32 secrets)
  - **Speedrun PB Ghost Replay**: 30 Hz binary ghost recording (`userdata/ghosts/lvl_<id>.gho`), interpolated cyan PB ghost with cannon-interior hiding and exit-frame capture, Level Select `"G"` badges, and live `+/-X.XXs` delta splits
  - **WORLD RUSH Speedrun Gauntlet (`[G]`)**: Continuous per-pack speedrun mode with cumulative timer, death counter, Rush PBs, and pure speedrun rules (Quick-Switch `[Q]` and Slow-Mo `[F]` locked during Rush)
  - **Practice Mode Checkpoints (`[K]` / `[L]`)**: Full state snapshot/restore including `SwitchButton`, `BreakBrick`, `ToggleBlock`, deathballs, and moving/orbiting platform phases (locks PB/star/ghost writes for fair speedrunning)
  - **Quick-Switch Hero (`[Q]`) & Game Feel / Juice**: Instant mid-level hero switching, procedural squash & stretch, kinetic additive afterimages, tactile micro-hitstop, session death markers, and BGM time-dilation during Slow-Mo (`HIGH` / `CLASSIC` toggle in Pause Menu)
- **Faithful Physics, Rendering & Cross-PC Portability**
  - **360 Hz Substep Physics** (6 substeps per 60 Hz tick) with smooth high-refresh render interpolation (per-monitor refresh rate detection up to 240 Hz+)
  - **NDK Visual & Orientation Parity**: Exact left-facing sprite orientation parity for chasing monsters, patrol monsters, turrets, homing rockets, and exhaust flames; per-entity authored RGBA tinting & `alpha == 0` culling; `layer > 10` foreground Z-order pass; OpenGL additive glow blending (`GL_SRC_ALPHA, GL_ONE`); per-level footer RGB atmospheric tinting; alpha-edge RGB bleed anti-seam filtering; Per-Monitor High-DPI awareness; and optional **16:9 Widescreen Mode (`[F10]`)**
  - **Native Windows Engine**: Win32 + OpenGL batched 2D renderer, XAudio2 + `stb_vorbis` audio engine with asynchronous background SFX preloading, dynamic XInput gamepad support with focus-return jump rising-edge suppression, lossless micro-tap input latching, SOCD last-input-priority movement, auto-pause on focus loss, and mouse-wheel menu navigation
  - **True Portable Distribution**: Statically linked (`/MT`) x64 executable using only built-in Windows OS DLLs (`USER32`, `GDI32`, `OPENGL32`, `gdiplus`, `WINMM`, `COMDLG32`, `KERNEL32`). Supports extracting and running from **any directory including Chinese/non-ASCII paths and spaces**, with automatic non-destructive migration of legacy saves/ghosts/levels into `userdata/`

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
| Level Editor (Main Menu / Playtest) | `E` (Open) / `F5` (Playtest ↔ Edit) | — |
| Level Editor Tools | `Ctrl+S` (Auto-save), `Ctrl+Shift+S` (Export), `Ctrl+O` (Import to Library), `L`/`Tab` (Library), `F2` (Rename), `V` (Place/Move), `G` (Grid), `Ctrl+Z`/`Y` (Undo/Redo) | — |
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
win_client\build\MiniDash.exe --screenshot 1 out.bmp
win_client\build\MiniDash.exe --wide --screenshot 1 out_wide.bmp
win_client\build\MiniDash.exe --screenshot-screen editor editor.bmp
win_client\build\MiniDash.exe --screenshot-screen editor_library library.bmp
```

## Project Structure

- `win_client/` — Native C++ source (`engine/`, `game/`, `platform/`, `third_party/`), `build.bat`, `package_portable.bat`, and `CMakeLists.txt`
- `win_client/build/` — Compiled output (`MiniDash.exe`), isolated MSVC objects (`obj/`), and EXE-anchored runtime data (`userdata/`)
- `analysis/` — Reverse-engineering & asset/level audit scripts
- `docs/DESIGN.md` — [Architecture & Reverse-Engineering Design Document](docs/DESIGN.md)
- `docs/portable_README.txt` — UTF-8 README template bundled into portable releases

### Runtime Data Layout (`MiniDash.exe` directory)

```text
MiniDash.exe
assets/game/                    # Read-only game assets (portable package; dev builds read extracted/assets/game)
userdata/                       # All player data, anchored beside MiniDash.exe regardless of working directory
  saves/minidash_save.cfg       # Campaign progress, settings, Rush PBs
  ghosts/lvl_<id>.gho           # 30 Hz PB ghost replays
  levels/*.mdlvl                # Level Editor self-managed custom levels (imports copy here automatically)
```
