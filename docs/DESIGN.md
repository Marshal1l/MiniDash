# MiniDash Windows Native Port — Master Design Document

Welcome to the modular technical design documentation for **MiniDash (Windows Native Port — v2.2.0)**. Rather than cramming every subsystem into one monolith, the architecture is organized into focused documents so contributors and players can dive directly into the subsystem they care about.

---

## Documentation Map

| Document | Scope |
| --- | --- |
| **[DESIGN.md](DESIGN.md)** *(this document)* | Goals, constraints, full module tree, dual-edition isolation diagram, EXE-anchored `userdata/` layout, and version roadmap |
| **[ENGINE_AND_RENDERING.md](ENGINE_AND_RENDERING.md)** | Binary level format, 360 Hz physics & SOCD input, D3D11 + DXGI Flip Model HDR/HLSL shaders, 16-light table, `HgeFont` caching, EN/ZH & UI skins, and 44.1 kHz procedural audio |
| **[CLASSIC_MINIDASH.md](CLASSIC_MINIDASH.md)** | 180-level Classic campaign (528 stars), 8-character physics matrix, power-ups, NDK parity mechanics, hidden mini-game, and PC Definitive enhancements (Ghost, Rush, CP, Jukebox, F5 Panel, Zoom) |
| **[CYBER_INK_EDITION.md](CYBER_INK_EDITION.md)** | Standalone 25-stage Cyber-Ink campaign, moveset/parry design, 33-item modular mechanism catalog (`tid 901..933`), 10 moods / 13 Nano Banana backdrops, and 8-Boss combat & VFX architecture |
| **[LEVEL_EDITORS_AND_TESTING.md](LEVEL_EDITORS_AND_TESTING.md)** | Classic 102-item Level Editor (`.mdlvl`), standalone Cyber-Ink Level Editor (`.mdink`), circular orbit & linear track kinematics, build/packaging scripts, and automated QA test matrix |

---

## 1. Goals & Engineering Constraints

- **1:1 Behavioral & Visual Fidelity (Classic)**: Preserve the original *Mini Dash* gameplay, 360 Hz substep physics, all 8 characters, power-ups, missions, rendering layers, and hidden mini-game reconstructed from `lib_mini_dash_ndk.so` and the original binary level/atlas assets.
- **Strict Dual-Edition Isolation**: Expand freely inside the standalone **Cyber-Ink Edition** (`tid >= 900`, `ink_save.cfg`, `m_inkTuning`, `ink_levels/*.mdink`, `InkLevelEditor`) with **zero regressions or cross-contamination** into Classic (`tid < 900`, `minidash_save.cfg`, `m_classicTuning`, `levels/*.mdlvl`, `jumpH=85.2 ceilRel=1`).
- **Zero External Runtime Dependencies**: Built with MSVC (`/std:c++17 /W4 /MT /GL /LTCG /fp:precise`) linking only built-in Windows OS DLLs (`USER32`, `GDI32`, `D3D11`, `DXGI`, `D3DCOMPILER`, `gdiplus`, `WINMM`, `OLE32`, `COMDLG32`, `KERNEL32`).
- **Zero-Warning Build & Deterministic Verification**: Every change targets `/W4` **0 warnings, 0 errors** and must pass `--test-all-levels`, `--test-play`, and `--test-p0-p1` plus `--en` visual screenshot inspection.

---

## 2. Dual-Edition Architecture Overview

```mermaid
flowchart TD
    Launcher["Unified Launcher (EN / ZH)"]
    Launcher --> Classic["Classic MiniDash (tid < 900)"]
    Launcher --> Ink["Cyber-Ink Edition (tid 901..933)"]

    Classic --> ClsState["m_classicTuning · 5-Tab F5 · 8 Heroes"]
    Classic --> ClsSave["userdata/saves/minidash_save.cfg"]
    Classic --> ClsEd["LevelEditor (102 Items · .mdlvl)"]
    Classic --> ClsLevels["180 Official Levels (528 Stars)"]

    Ink --> InkState["m_inkTuning · 3-Tab F5 · Wanderer"]
    Ink --> InkSave["userdata/saves/ink_save.cfg"]
    Ink --> InkEd["InkLevelEditor (5 Tabs · .mdink)"]
    Ink --> InkLevels["25 Official Stages + 8 Bosses"]

    ClsState --> Shared["Shared Native Core: WinPlatform (D3D11/HLSL), World (360Hz), HgeFont, AudioSystem, LevelData"]
    InkState --> Shared
```

---

## 3. Source Module Tree (`win_client/src/`)

```text
win_client/src/
├── main.cpp                      # Entry point, window loop, CLI screenshot presets & headless QA runners
├── platform/
│   └── win_platform.{h,cpp}      # Win32 windowing, DPI v2, D3D11 + DXGI Flip Model, ring VB,
│                                 # embedded HLSL shaders (Bloom/CAS/CRT/Synthwave/Sketch/Ink-Wash),
│                                 # WARP fallback, lossless input latching, IME control, XInput, 16:9 wide
├── engine/
│   ├── LevelData.{h,cpp}         # Binary level loader/saver (284-byte RawGameRectData + 540-byte footer)
│   ├── SpriteAtlas.{h,cpp}       # Multi-page .cfg/.png atlas loader & sequence resolver
│   ├── ThemeCatalog.h            # 10-world tileset skinning, 69 backgrounds, 9 BGM tracks & preview strip
│   ├── TypeMap.h                 # World-specific typeId -> (sprite, RectKind, animated) lookup tables
│   ├── UiTheme.h                 # 5 Classic UI skins (Arcade, Kraft Paper, Hazard, Cyber, MiniBoy) + InkWash
│   ├── Loc.h                     # EN / 简体中文 runtime localization helper ([F9])
│   ├── HgeFont.{h,cpp}           # Bitmap font (.fnt/.png) + GDI+ TrueType renderer with (effectMode, pxH) cache
│   ├── AudioSystem.{h,cpp}       # stb_vorbis OGG decoder, 44.1 kHz waveOut mixer, 16-band Goertzel spectrum,
│   │                             # phase-locked BGM overlay, procedural thunder & Guqin/Xiao/War-Drums/Dark-Synth
│   └── SaveSystem.{h,cpp}        # Atomic minidash_save.cfg persistence (progress, skins, zoom, VFX, prefs)
└── game/
    ├── GameApp.{h,cpp}           # AppScreen state machine, SOCD input, auto-pause, HUD, Jukebox,
    │                             # split F5/F6 Control Panels (m_classicTuning vs m_inkTuning), Rush & meta cache
    ├── GameRect.{h,cpp}          # Entity state, MechType mechanics, per-rect RGBA, additive & orientation draw
    ├── World.{h,cpp}             # 360 Hz physics, collisions, 8 heroes, weather, ghost, CP, Ink combat & 8 Bosses
    ├── LevelEditor.{h,cpp}       # Classic PC Level Editor (5 tabs / 102 items, .mdlvl, parentUid, RGBA, zoom)
    ├── InkEdition.{h,cpp}        # Standalone Cyber-Ink session, 25-stage scrollable Hub, Boss HUD, ink_save.cfg
    ├── InkMechanismCatalog.h     # Single-source catalog of 33 Cyber-Ink mechanisms (tid 901..933)
    ├── InkEngineRenderer.{h,cpp} # Procedural Song Shan-Shui cliffs, 10 moods, 13 backdrops, 8 Boss renderers & VFX
    ├── InkStageBuilder.{h,cpp}   # Procedural builders for all 25 official Cyber-Ink stages
    └── InkLevelEditor.{h,cpp}    # Standalone Cyber-Ink Level Editor (5 tabs, 25 templates, .mdink, live previews)
```

---

## 4. Runtime Data Layout (EXE-Anchored `userdata/`)

All player data is anchored strictly beside `MiniDash.exe`, independent of launch working directory, with non-destructive migration from legacy flat paths:

```text
MiniDash.exe
assets/game/                      # Read-only game assets (dev builds read extracted/assets/game)
  fonts/                          # Bundled SIL OFL 1.1 static fonts (incl. LXGWWenKaiLite-Medium.ttf)
  backgrounds/                    # 12 CC0 / OGA-BY 3.0 web backdrops + 17 Cyber-Ink Nano Banana assets
userdata/                         # All mutable runtime player data
  saves/minidash_save.cfg         # Classic campaign progress, skins, camera zoom, VFX, audio/video prefs
  saves/ink_save.cfg              # Cyber-Ink progress (cleared, stars, bestTime, NO-HIT, ALL PEARLS)
  ghosts/lvl_<id>.gho             # 30 Hz Classic PB ghost replays (MDGH v1)
  levels/*.mdlvl                  # Classic Level Editor self-managed library
  ink_levels/*.mdink              # Cyber-Ink Level Editor self-managed library
  fonts/*.ttf|*.otf               # Optional user-imported custom UI fonts ([F8])
```

---

## 5. Version Evolution Summary

| Version | Milestone |
| --- | --- |
| **v1.0–v1.2** | Faithful Windows C++17 port (`360 Hz` physics, 180 Classic levels, 8 heroes, hidden mini-game), PB Ghost, World Rush, Practice CP, 102-item Level Editor, `LXGWWenKai` EN/ZH localization, 3-Stage Giant Mode, UFO boarding, rolling-log stability |
| **v1.3.0** | Direct3D 11 + DXGI Flip Model HDR/Bloom/CAS shader pipeline, 5-tab Control Panel, 10-world WYSIWYG tileset skinning, official mouse-wheel camera zoom (`60%–180%`) |
| **v1.3.1** | Audio-Reactive World (16-band Goertzel), Jukebox & in-game Mini Jukebox (`[J]`), Synthwave & Sketchbook HLSL shaders, Thunderstorm & Volcanic Heat Haze, 16-light expanded props, 5 UI skins, borderless HUD, Editor `parentUid` links / RGBA / `Alt+Click` / `Shift+F5` |
| **v2.0.0** | Dual-Edition Launcher & standalone **Ink Edition** (4 stages, Song Shan-Shui shader, Ink Dash, 360° Slash, Parry reflection, Blood-Moon Boss #1, `ink_save.cfg`, procedural Guqin/Xiao + phase-locked war drums, per-`(effectMode, pxH)` `HgeFont` cache) |
| **v2.1.0** | **Cyber-Ink 10-Stage Expansion** (Stages 5–10, `tid 905..913`, 7 Nano Banana backdrops + 4 transparent sprites/VFX, Boss #2 Mecha-Shrine Core, 10-stage scrollable Hub, isolated 3-tab Cyber-Ink F5 panel, IME disable & `ReconcileStuckKeys()`) |
| **v2.2.0** | **Cyber-Ink 25-Stage Expansion, Standalone Ink Editor & 8-Boss Roster** (Stages 11–25, 33-item `InkMechanismCatalog.h`, 6 new Nano Banana backdrops, `InkLevelEditor` `.mdink`, bidirectional circular orbit speed fix + live preview dot, procedural Boss #2 redesign, Boss #3–#5, Cuphead-inspired Boss #6–#8, zero-teleport steering & unified telegraph-before-damage VFX) |
