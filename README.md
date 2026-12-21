# MiniDash (Windows Native Port)

A pure native Windows C++ port of **Mini Dash**, faithfully reconstructed from the original `lib_mini_dash_ndk.so` game engine and binary level/atlas assets with zero external runtime DLL dependencies (`/MT`).

![MiniDash Gameplay](docs/gameplay.png)

![MiniDash World Select](docs/world_select.png)

## Features

- **Complete Campaign, Bonus Worlds & Hidden Mini-Game (180 Levels)**
  - **Main Worlds 1 – 3** (Doodle Land, Industrial Zone, Clay Town — Casual & Hardcore modes)
  - **Tutorial (7)** & **Extra Secret Levels (11)**
  - **Bonus Worlds 1 – 6** (Retro City, Mini Boy, 8 Bit, Black & White, Pocket ZX, Only One — 54 levels)
  - **Hidden Mini-Game**: *The Possible Game* (`level20`, accessible from the Main Menu via **H** or from the **EXTRA** pack)
- **8 Playable Characters, Power-Ups, Secrets & Missions**
  - **8 Playable Heroes** with NDK-accurate hitboxes, gravity, animations, and active abilities: *Mini Dash*, *Demon* (fire dash), *Mr. Jario* (hover float + high jump), *Slicker* (sky-rocket burst), *Superstar* (half-gravity + instant dive), *Stickman* (wall-phase blink), *Zombie Boy* (gravity flip), and *Possible Guy* (high-G mini-game cube hero)
  - **In-Game Shop & Power-Ups**: *Shield* (`[E]`, survives 1 hazard hit + 2.0 s invulnerability with companion pixie), *Slow Motion* (`[F]`, 0.5× time scale for 8 s with companion pixie), *Shroom Magnet*, and 3-Mushroom Level Skip
  - **32 Collectible Secret Items Gallery** and **18 Tracked Missions / Achievements** with unlock toast notifications
- **Faithful Physics & Rendering Parity**
  - **360 Hz Substep Physics** (6 substeps per 60 Hz tick) with smooth high-refresh render interpolation (up to 240 Hz+)
  - Authentic wall-clinging, wall-jumping, ceiling-clinging/running, coyote time, double-jump 360° salto, velocity-aligned flight tilt, multi-portal pairing, shrink/grow portals, HeroCannon, Chainsaw, CrusherRoller, reactive perched birds, firefly swarms, bear traps, UFOs, conveyors, water/quicksand, ice blocks, turrets/lasers, and crumbling/toggle blocks
  - **NDK Visual Fidelity**: per-entity authored RGBA tinting & `alpha == 0` culling, `layer > 10` foreground Z-order pass, OpenGL additive glow blending (`GL_SRC_ALPHA, GL_ONE`) for spotlights, dual-halo mushrooms, lasers, explosions & sunbeams, per-level footer RGB atmospheric tinting, alpha-edge RGB bleed anti-seam filtering, Per-Monitor High-DPI awareness, and optional **16:9 Widescreen Mode (`[F10]`)**
- **Responsive Controls & Native Windows Engine**
  - Win32 + OpenGL batched 2D renderer (`SpriteAtlas` `.cfg`/`.png` + `HgeFont` bitmap fonts)
  - XAudio2 + `stb_vorbis` audio engine with independent SFX/BGM volume sliders and randomized SFX variants
  - Dynamic XInput gamepad support, lossless sub-frame micro-tap input latching, SOCD last-input-priority horizontal movement, auto-pause on focus loss, mouse-wheel menu navigation, and gameplay cursor auto-hide
  - Atomic save persistence (`minidash_save.cfg`) storing stars, best times, currencies, unlocked heroes, power-ups, 32 secrets, 18 missions, audio volumes, fullscreen, widescreen, and FPS overlay settings

## Controls

| Action | Keyboard / Mouse | Gamepad (XInput) |
| --- | --- | --- |
| Move Left / Right | `A` / `D` or `Left` / `Right` (SOCD last-input priority) | D-Pad / Left Stick |
| Jump / Double Jump / Ceiling Cling | `Space`, `W`, `Up`, `Z` (Left Click in Mini-Game) | `A` |
| Character Special Ability | `X`, `Shift`, `C` | `X`, `Y`, `B`, `RT` |
| Activate Shield / Slow Motion | `E` (Shield) / `F` (Slow-Mo) | `LB` / `LT` (Shield), `RB` (Slow-Mo) |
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

## Download

Pre-built portable Windows binaries (`MiniDash_Windows_Portable.zip`) are available on the [Releases](https://github.com/Marshal1l/MiniDash/releases) page.

Extract the archive and run `MiniDash.exe` directly (make sure the `assets/game` folder remains alongside `MiniDash.exe`).

## Building from Source

### Prerequisites
- Windows with **Visual Studio 2019** (or newer MSVC Build Tools with Windows SDK)

### Build (`build.bat`)
```bat
cd win_client
build.bat
```
This outputs `win_client\build\MiniDash.exe` (pure native C++, `/MT`, zero external DLLs).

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
win_client\build\MiniDash.exe --screenshot-screen mainmenu menu.bmp
```

## Project Structure

- `win_client/` — Native C++ source (`engine/`, `game/`, `platform/`, `third_party/`), `build.bat`, and `CMakeLists.txt`
- `analysis/` — Reverse-engineering & asset/level audit scripts
- `docs/DESIGN.md` — [Architecture & Reverse-Engineering Design Document](docs/DESIGN.md)
