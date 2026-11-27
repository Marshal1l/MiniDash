# MiniDash (Windows Native Port)

A pure native Windows C++ port of **Mini Dash**, faithfully reconstructed from the original game engine and level data with zero external runtime DLL dependencies (`/MT`).

![MiniDash Gameplay](docs/gameplay.png)

![MiniDash World Select](docs/world_select.png)

## Features

- **Complete Campaign & Bonus Content (180+ Levels)**
  - **Main Worlds 1 – 3** (Casual & Hardcore modes)
  - **Tutorial & Extra Secret Levels**
  - **Bonus Worlds 1 – 6** (Retro City, Mini Boy, 8 Bit, Black & White, Pocket ZX, Only One)
  - **Hidden Mini-Game**: *The Possible Game* (`level20`, accessible from the Main Menu via **H** or from the **EXTRA** pack)
- **Faithful Physics & Mechanics**
  - Fixed 60 Hz physics simulation with 240 Hz render interpolation
  - Wall-clinging, wall-jumping, double-jumping, coyote time, moving platforms, conveyors, water/quicksand, portals, shrinking/growing pickups, bubbles, UFOs, bear traps, cannons, lasers, and crumbling/toggle blocks
- **Native Windows Engine**
  - Win32 + OpenGL rendering (`SpriteAtlas` `.cfg`/`.png` + `HgeFont` bitmap fonts)
  - XAudio2 + `stb_vorbis` audio playback for OGG BGM and SFX
  - Persistent save data (`minidash_save.cfg`) tracking stars, best times, and 32 secret items

## Controls

| Action | Keys / Input |
| --- | --- |
| Move Left / Right | `A` / `D` or `Left` / `Right` |
| Jump / Double Jump | `Space`, `W`, `Up`, `Z` (Left Click in Mini-Game) |
| Pause | `Esc` or `P` |
| Restart Level | `R` |
| World / Level Select | `M` or `Tab` |
| Previous / Next Level | `[` / `]` (or `PageUp` / `PageDown`) |
| Quick Jump to Packs | `1`–`4` (Main/Tutorial), `5`–`0` (Bonus 1–6) |
| Launch Hidden Mini-Game | `H` (on Main Menu) |
| Toggle Fullscreen | `F11` |

## Download

Pre-built portable Windows binaries (`MiniDash_Windows_Portable.zip`) are available on the [Releases](https://github.com/Marshal1l/MiniDash/releases/tag/v1.0.0) page.

Extract the archive and run `MiniDash.exe` directly (make sure the `assets/game` folder remains alongside `MiniDash.exe`).

## Building from Source

### Prerequisites
- Windows with **Visual Studio 2019** (or newer MSVC Build Tools with Windows SDK)

### Build (`build.bat`)
```bat
cd win_client
build.bat
```
This outputs `win_client\build\MiniDash.exe`.

### Automated Verification
```bat
win_client\build\MiniDash.exe --test-all-levels
win_client\build\MiniDash.exe --test-play
win_client\build\MiniDash.exe --test-p0-p1
```

## Project Structure

- `win_client/` — Native C++ source (`engine/`, `game/`, `platform/`, `third_party/`), `build.bat`, and `CMakeLists.txt`
- `analysis/` — Reverse-engineering & asset/level audit scripts
- `docs/DESIGN.md` — [Architecture & Reverse-Engineering Design Document](docs/DESIGN.md)
