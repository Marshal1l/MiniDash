# Dual Level Editors, Circular Orbit System & QA Testing

This document covers both built-in PC level editors, the unified circular/linear track kinematics system, build/packaging workflows, and the automated QA verification suite.

Back to [Master Design Document](DESIGN.md).

---

## 1. Classic PC Level Editor (`LevelEditor.{h,cpp}`)

Launched from Classic Main Menu (**`E`** or **`LEVEL EDITOR`**), saves to `userdata/levels/*.mdlvl`:
- **5-Tab Palette (102 Items)**: `TERRAIN` (33), `HAZARDS` (29), `GIZMOS` (14), `GOALS` (6), and `DECOR` (20) with `< 1/3 >` pagination and proportional thumbnails.
- **10 Mixable World Tilesets & 69 Backgrounds (`[B]`)**: Real-time WYSIWYG tileset skinning (`W1`–`W3`, `B1`–`B6`, `TUT`) mixed freely with 69 categorized backgrounds (`W1`, `W2`, `W3`, `BONUS`, `VAULT`, `WEB`).
- **180-Level Template Picker (`[T]`)**: Clone and remix any official Classic or Bonus level.
- **Advanced Object Editing**:
  - **Parent-Child Visual Links (`parentUid`)**: Attach spikes, lasers, or turrets to moving platforms with cycle prevention and ancestor/descendant highlighting.
  - **Per-Rect Visual Properties**: Edit `layer`, `isPassable` (solid/ghost), and authored RGBA tint/alpha.
  - **Free Sizing (`10..400 px`) & Grid Snap**: `5 / 10 / 20 / 40 / OFF`, `64`-step Undo/Redo.
  - **Batch Suite**: Marquee box select (`Shift+Drag`), **`Alt+Click` additive multi-select** with crisp deep-red outlines, drag-move, `Flip (F)`, `Clone (Ctrl+D)`, `Delete (Del)`, `Select All (Ctrl+A)`, hold-to-paint & right-click erase, 2-click Clear.
- **Canvas Zoom & Cursor Playtest**: Mouse-wheel canvas zoom and **`Shift+F5` Play From Cursor** (isolated from campaign saves/ghosts).
- **Self-Managed Library (`[L]` / `Tab`)**: Auto-save (`Ctrl+S`), inline rename (`F2`), clone, delete (2-click), import (`Ctrl+O`), and export (`Ctrl+Shift+S` as `.mdlvl`/`.txt`).

---

## 2. Standalone Cyber-Ink Level Editor (`InkLevelEditor.{h,cpp}`)

Launched from the Cyber-Ink Hub (**`E`** or **`LEVEL EDITOR`**), completely isolated from Classic and saving to **`userdata/ink_levels/*.mdink`**:
- **5-Tab Cyber-Ink Palette**:
  - `TERRAIN` (Cliffs, breakable screens, sinking/frost slabs, rafts, conveyors, water pools)
  - `PARKOUR` (Pogo saw, **orbit saw**, armored drone, pogo node, dash crystal, rhythm A/B, flip slab, bumper, crumble wall, domino, updraft, spring, lantern)
  - `HAZARDS` (4-dir spikes, retract spikes, lotus saw, pulse laser, flame vent, pendulum, missile turret, purge wall)
  - `GIZMOS` (Checkpoint, exit gate, pearl, slash lever, pressure switch, gate on/off, parry target, paired portals `0/1`, elevator)
  - `FOES` (Ink Oni, Talisman Spirit, Wisp, Ink Crow, **all 8 Bosses `tid=904, 910, 928..933`**, stone lamps, 3 bamboo heights, swallows) with bespoke procedural icons and live animated Boss previews (exact HP seals: 5/6/7/9/8/9/11/12).
- **25 Official Stage Templates**: Clone any official Cyber-Ink stage (`Stage 1..25`) with automatic mood/backdrop restoration; modal title dynamically reads `InkStageBuilder::GetStageCount()`.
- **Scene & Backdrop Picker**: Mix any of the 10 Cyber-Ink moods with any of the 13 Nano Banana backdrops independently.
- **Localized 3-Tab Inspector**: `PROP` (size, flip, rotate, 3 mechanism-specific parameters), `TRACK` (localized `VelX/横速`, `DurX/横时`, `PauX/横停`, `VelY/纵速`, `DurY/纵时`, `PauY/纵停`, `OrbR/公转径`, `OrbS/公转速`, `OrbP/公转相`, plus `PARENT`/`UNLINK`/`FAMILY` links), and `VISUAL` (layer, collision, alpha, 6 tint presets).
- **Full Workflow**: `Alt+Click` multi-select, marquee select, `64`-step Undo/Redo, `.mdink` library modal (load/play/save/new/rename/clone/delete/import/export), **`F5` Play from Spawn**, and **`Shift+F5` Play From Cursor**.

---

## 3. Circular Orbit & Linear Track Kinematics

Both editors and the physics engine share the exact deterministic orbit law (`World.cpp`):

```cpp
ang = r.orbitTime * r.orbitSpeed * 0.05f + r.orbitPhase;
x = r.baseX1 + std::sin(ang) * r.orbitRadius;
y = r.baseY1 + std::cos(ang) * r.orbitRadius;
```

- **Bidirectional Negative Speed Support (`v2.2.0` Fix)**: Replaced legacy `r.orbitSpeed > 0.001f` checks with `std::fabs(r.orbitSpeed) > 0.001f` across `World.cpp` and `InkEngineRenderer.cpp`, enabling clockwise (`+`) and counter-clockwise (`-`) rotation seamlessly.
- **Unified Editor Calibration**:
  - `ORBIT SAW` default speed: **`34.0`** (previously `2.0`).
  - Both `LevelEditor` and `InkLevelEditor` step `orbitSpeed` by **`±5.0`** (`Shift`: `±20.0`), clamped to **`[-200.0, 200.0]`**.
  - Increasing `orbitRadius` from `0` while `|orbitSpeed| < 0.1` auto-initializes `orbitSpeed = 30.0f`.
- **Live Canvas Orbit Preview**: Renders the dashed orbit ring plus a **live spoke and golden orbiting dot** driven by `m_animTime * r.orbitSpeed * 0.05f + r.orbitPhase` matching engine direction and speed in real time.

---

## 4. Build, Packaging & Automated QA Suite

### Build & Portable Release
```bat
cd win_client
build.bat              # MSVC x64 /std:c++17 /W4 /MT /GL /LTCG -> build\MiniDash.exe (.obj in build\obj\)
package_portable.bat   # Mirrors assets/fonts/backgrounds/userdata/README.txt -> release\MiniDash_Windows_Portable.zip
```
`win_client/CMakeLists.txt` is also kept synchronized (including `InkLevelEditor.cpp`).

### Automated Verification Commands
```bat
win_client\build\MiniDash.exe --test-all-levels
win_client\build\MiniDash.exe --test-play
win_client\build\MiniDash.exe --test-p0-p1
```

| Runner | Coverage | Pass Criteria |
| --- | --- | --- |
| `--test-all-levels` | Loads all 180 Classic levels | `loaded=180/180 spawnDeaths=0`, exit `0` |
| `--test-play` | Simulates walk, jump, ceiling-cling & run | `jumpH=85.2 ceilRel=1 ok=1`, exit `0` |
| `--test-p0-p1` | `a1..a16` + `inkEd` + `b345Ok` + `b678Ok`: 20 OGG decodes, `SaveSystem` round-trip, 8-hero physics parity, mini-game, per-rect RGBA, Z-order, SOCD, 16:9 wide, ghost/CP/Rush, font cache cap & anti-thrash, F5 tuning isolation, EN/ZH WenKai, `ThemeCatalog`, D3D11/HLSL VFX, UFO boarding, zoom, multi-death roller stability, Classic & Cyber-Ink editors, **bidirectional orbit speed regression (`+34 / +68 / -34`)**, 25 templates, **Boss #6/#7 zero-teleport `< 14 px/frame` continuity**, **`MagicianClap` pair collision burst**, **`FurnaceVent` telegraph-before-damage**, **Boss #8 `12 HP` / mask exact hitbox / persistent bells + shockwaves** | `allOk=1`, exit `0` |

### Scripted English Screenshot Capture (`--en --screenshot-screen <preset> <out.bmp>`)
Key presets include: `launcher`, `main_menu`, `gameplay`, `world_select`, `level_select`, `jukebox`, `vfx_dark_bloom`, `vfx_synthwave`, `vfx_sketch`, `tuning_panel`, `tuning_theme`, `font_settings`, `level_editor`, `editor_templates`, `editor_backgrounds`, `level_library`, `ink_hub_editor_btn`, `ink_stage5`, `ink_stage8`, `ink_stage9`, `ink_stage10` (`ink_boss2_redesign`), `ink_boss3_fanmaster`, `ink_boss4_weaver`, `ink_boss5_warp`, `ink_boss6_dice`, `ink_boss6_clap`, `ink_boss7_drake`, `ink_boss7_charge`, `ink_boss7_vent`, `ink_boss8_opera`, `ink_boss8_bells`, and `ink_editor_cuphead_bosses`.
