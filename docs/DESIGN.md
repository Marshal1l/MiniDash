# MiniDash Windows Native Port — Design Document

## 1. Goals & Constraints

- **1:1 Behavioral & Visual Fidelity**: Reconstruct the original *Mini Dash* gameplay, 360 Hz substep physics, all 8 playable characters, power-ups, missions, rendering pipeline, and hidden mini-game based on reverse-engineered behavior from `lib_mini_dash_ndk.so` and the original binary level/atlas assets.
- **Zero External Runtime Dependencies**: Built with MSVC (`/MT`) targeting native Win32, Direct3D 11 (DXGI Flip Model + D3DCompiler HLSL), XAudio2, GDI+, and dynamically loaded XInput (`xinput1_4`/`1_3`/`9_1_0`) + DPI awareness APIs, requiring no third-party DLLs at runtime.
- **Standalone Verification**: Provide deterministic headless automated verification (`--test-all-levels`, `--test-play`, `--test-p0-p1`) plus scripted screenshot capture (`--screenshot`, `--screenshot-screen`, `--wide`).

---

## 2. Module Architecture

```text
win_client/src/
├── main.cpp                    # Entry point, window loop, CLI screenshot & test runners
├── platform/
│   └── win_platform.{h,cpp}    # Win32 windowing, DPI awareness, D3D11 + DXGI Flip Model renderer,
│                               # dynamic ring VB, embedded HLSL HDR/Bloom/Post-FX shaders, WARP fallback,
│                               # lossless input latching, mouse wheel, dynamic XInput, 16:9 widescreen
├── engine/
│   ├── LevelData.{h,cpp}       # Binary level*.txt loader/saver (284-byte RawGameRectData + 540-byte footer) & meta scanner
│   ├── SpriteAtlas.{h,cpp}     # Multi-page .cfg/.png atlas loader, standalone loader, sequence resolver
│   ├── ThemeCatalog.h          # Unified 10-world tileset skinning, 69-background catalog, 9-BGM map & preview strip
│   ├── TypeMap.h               # World-specific typeId -> (sprite, RectKind, animated) lookup tables
│   ├── HgeFont.{h,cpp}         # Bitmap font (.fnt/.png) + GDI+ dynamic TrueType glyph shelf renderer
│   ├── AudioSystem.{h,cpp}     # stb_vorbis OGG decoder, XAudio2 BGM/SFX mixer, randomized SFX variants
│   └── SaveSystem.{h,cpp}      # Atomic minidash_save.cfg persistence (stars, times, 32 secrets,
│                               # 8 heroes, power-ups, 18 missions, camera zoom, VFX, audio/video prefs)
└── game/
    ├── GameApp.{h,cpp}         # AppScreen state machine (10 screens), SOCD input, auto-pause, HUD/menus,
    │                           # 5-tab F5/F6 Control Panel, official camera zoom, Rush & meta cache
    ├── GameRect.{h,cpp}        # Entity state, MechType mechanics, per-rect RGBA, sprite orientation & additive draw
    ├── LevelEditor.{h,cpp}     # Built-in PC Level Editor (5 tabs / 102 items, 5px grid, WxH resize, skinning, undo/redo, .mdlvl I/O)
    └── World.{h,cpp}           # 360 Hz substep physics, collisions, 8 characters, particles, weather, mini-game, ghost & CP
```

---

## 3. Data, Rendering & Asset Pipeline

### 3.1 Level Format (`level*.txt`)
- **Header**: `int32_t rectCount`.
- **Body**: `rectCount` × `284`-byte packed `RawGameRectData` records (`static_assert(sizeof == 284)`), including `typeId`, `uid`, `layer`, `x1/y1/x2/y2`, `flipX/Y`, `isPassable`, `rotated90`, `scale`, `isFreeSize`, `aimAngle`, `angle`, `parentUid`, linear/orbit motion tracks (`moveDuration*`, `movePause*`, `moveVel*`, `orbitPhase/Speed/Radius/Amp`), **per-rect authored RGBA** (`0x0BC..0x0C8` -> `colorR/G/B/A`, `0..255`), `param1/2/3`, and `drawAtEndPoint`.
- **Footer**: `540` bytes containing `bgId` (offset `36`), per-level background atmospheric RGB tint (`40..48`), `spawnX/spawnY` (`56`/`60`), and GOLD / 3-star / 2-star / 1-star par time thresholds (`160..172`, `t0..t3`). `LevelLoader::ReadLevelMeta()` scans mushrooms (`tid=57`), ExitDoor (`tid=58`), and par times across all packs (`528` max earnable stars across `176` exit-bearing levels).

### 3.2 Sprite Atlases, Anti-Seam Filtering & Type Mapping (`TypeMap.h`)
- World selection maps each `levelIndex` to a `WorldId` (`WORLD_LEVEL0`, `WORLD_TUTORIAL`, `WORLD_1`, `WORLD_2`, `WORLD_3`, `WORLD_BONUS`).
- Assets are authored at `2x` resolution and drawn at `0.5f * scale` (with `1.005f` tile seam overlap matching original `gameRect::Draw`).
- **Alpha-Edge RGB Bleed** (`win_platform.cpp` `LoadTexture`): Original PNGs store `(255,255,255,0)` in transparent pixels; propagating adjacent opaque RGB into `alpha == 0` pixels combined with `D3D11_TEXTURE_ADDRESS_CLAMP` eliminates bright linear-filtering seams (e.g., Bonus 6 tiles and lava).
- **Decor vs Solid Rule** (`GameRect::SetupSpriteAndKind`):
  - Original `SetupSprites` forces `isPassable = 1` on decorative `typeId`s even when the editor serialized `raw.isPassable == 0`.
  - `RectKind::Decor` entries therefore force `isSolid = false` and `origSolid = false`, while tilesets whose solidity varies per-instance remain governed by `raw.isPassable`.

### 3.3 Rendering Pipeline, Z-Order & Additive Lighting
- **Per-Rect Authored RGBA** (`GameRectDataGet` `0x62d28..0x62d4e` & `Display::SetBlending` `0x8e01d`): Every entity multiplies its authored `rectColor` into sprite/deep-fill vertex colors; `colorA == 0` entities (e.g., Bonus 6 off-cliff template deathballs `tid=488`, hidden slope colliders `tid=677`) skip visual rendering while retaining debug hitbox visibility (`F1`).
- **2-Pass Z-Order Foreground Depth** (`SortAllObjects` `0x840dd`, hero `layer == 10`): `m_rects` is stably sorted by `layer` on load. `World::Draw()` draws `layer <= 10` terrain/entities → lasers, projectiles, particles, hero, companion pixies → `layer > 10` foreground elements (perched birds, grass blades, vines, light cones, World 2 C-18 runaway rocket).
- **Direct3D 11 + DXGI Flip Model & Embedded HLSL Post-FX** (`WinPlatform`): Renders all batched 2D quads through a dynamic ring vertex buffer into an HDR offscreen target (`DXGI_FORMAT_R16G16B16A16_FLOAT`) using `DXGI_SWAP_EFFECT_FLIP_DISCARD`, `SetMaximumFrameLatency(1)`, tearing support, and automatic `D3D_DRIVER_TYPE_WARP` software fallback. Embedded HLSL passes (`PS_BloomExtract`, `PS_BloomBlur`, `PS_PostComposite`) provide dual-resolution half/quarter HDR Bloom, zero-ringing 5-tap Contrast Adaptive Sharpening (CAS) in HD mode, 4 retro/handheld screen filters (`CRT`, `MiniBoy` green DMG, `Noir`, `Pocket LCD` + `AUTO`), up to 16 `ShaderLight2D` dynamic lights for dark levels (Bonus 6 auto / `DIM` / `DEEP`), and slow-mo/shockwave radial distortion. Additive lighting (`WinPlatform::SetAdditiveBlending`, `D3D11_BLEND_SRC_ALPHA` / `D3D11_BLEND_ONE`) flushes the sprite batch for `tid=258` spotlight beams, dual counter-rotating `2x_mushroom_fx` halos, firefly swarms (`tid=220`), laser beams, rocket flames/explosions, blink lightning, and level-complete sunbeams (`2x_fxend_beams`).
- **High-DPI & 16:9 Widescreen**: Dynamically enables Per-Monitor DPI Aware V2 before window creation. Optional `[F10]` widescreen switches base virtual width from `480×320` (3:2) to `568×320` (16:9, matching NDK iPhone 5 layout) with seamless background tiling, right-anchored HUD controls, and centered menu coordinates.

---

## 4. Physics, Characters & Mechanics (`World`)

### 4.1 360 Hz Substep Simulation & High-Refresh Interpolation
- Fixed **60 Hz** outer ticks (`kFixedDt = 1/60s`) run **6 internal substeps** (**360 Hz**, matching NDK `ProcessAllRects`), while rendering linearly interpolates hero, moving mechanics, parented children, and projectiles at the monitor refresh rate (up to 240 Hz+).
- All contact/coyote/environment windows (`onGroundSubsteps = 6`, `onCeilingSubsteps = 6`, `onWallJumpSubsteps = 13`, `onWallSlideSubsteps = 6`, `coyoteSubsteps = 60`, `iceSubsteps = 10`, `waterSubsteps = 15`, `sandSubsteps = 15`) decrement once per 360 Hz substep for exact refresh-rate independence.
- Horizontal acceleration steps `inputVx` by `±90 px/s` per 60 Hz frame (`±350 * speedMul` in 4 frames), while `wallJumpVx` decays by `*0.97` per substep (zeroed `< 100`). Jump input is latched outside the accumulator so 240 Hz frames never drop inputs.

### 4.2 Playable Characters (0–7) & Power-Ups
- **0 — Mini Dash**: `13×23` (mini `8×15`), `g = 1600`, `vJump = -300` (~85.2 px single / ~170.3 px double jump).
- **1 — Demon**: `12×19`, `1.1×` speed, horizontal fire dash (`dashVx = ±1000`, `2.5s` CD).
- **2 — Mr. Jario**: `12×18`, `g = 2400`, `vJump = -350`, hold-jump flutter hover (`vy <= 100`).
- **3 — Slicker**: `13×19`, `g = 1400`, `0.9×` speed, sky-rocket upward burst (`dashVy = -2000`, `2.0s` CD).
- **4 — Superstar**: `13×23`, `g = 800`, `vJump = -200`, instant slam dive (`dashVy = +2000`).
- **5 — Stickman**: `13×19`, `g = 1700`, `1.4×` speed, wall-phasing blink teleport up to `204px` (`1.0s` CD).
- **6 — Zombie Boy**: `13×20`, `g = 4000`, `0.9×` speed, instant gravity inversion on jump/special.
- **7 — Possible Guy**: `20×15` (normal levels) / `13×15` (mini-game), `g = 3900` (`3500` in mini-game), unlocked by clearing *The Possible Game* or via Shop.
- **Power-Ups**: Shield (`[E]`, absorbs 1 lethal hit + `2.0s` invulnerability + cyan hit flash), Slow Motion (`[F]`, `0.5×` simulation dt for `8.0s`), Shroom Magnet (pulls nearby mushrooms), and spring-lag Shield/Time Pixie companions.

### 4.3 Collision Resolution & Interactive Mechanics
1. **Category Buckets** (`RebuildBuckets`): Separates static decor from `m_solidIndices`, `m_mechIndices`, `m_triggerIndices`, `m_waterSandIndices`, and `m_parentedIndices` so 360 Hz substeps skip non-interactive decor.
2. **Horizontal → Vertical MTV Resolution + Crush Check**: Resolves solid AABBs cleanly and kills cleanly when squeezed between opposing blocks instead of teleporting.
3. **Interactive Mechanics**:
   - **Moving platforms & multi-depth parent chains**: 4-pass parent offset sync (`ApplyInitialTrackPositions` + `UpdateMechanics`).
   - **Multi-portals (`tid=654`)**: Pre-sort adjacency pairing (`param1 >= 0 -> i+1`, `< 0 -> i-1`), `r^2 <= 440` trigger, `0.70s` cooldown; plus Red Shrink (`tid=652`) & Green Grow (`tid=653`) portals.
   - **Combat & Traps**: Homing rockets (`tid=207`) & turrets, range-limited hero-tracking lasers (`tid=651`), friendly `HeroCannon` (`tid=739`), capsule `Chainsaw` (`tid=736`), cylindrical `CrusherRoller` (`tid=197/501`), circular saws/deathballs, `BearTrap` (`tid=196`), `ChasingEnemy` (`tid=195/467`), `ToggleBlock` (`tid=420`), `SwitchButton` (`tid=485`), `BreakBrick` (`tid=15/440/481`).
   - **Environment & Ambiance**: `Conveyor` (`tid=116`), `IceBlock` (`tid=679..681`), `Water` (`tid=22`) & `Quicksand` (`tid=118`) deep-fill zones, `Balloon` (`tid=177`) with forced bounce boost, `Bubble` (`tid=205`), `UFO` (`tid=179`), startled `Bird` (`tid=204`), `FireflySwarm` (`tid=220`), `ExitDoor` (`tid=58`, `< ~28px` radius), and world-themed weather particles.

---

## 5. Input & Window UX (`WinPlatform` + `GameApp`)

- **Lossless Micro-Tap Input Latching**: `g_keysPressed[256]` and `g_mousePressed[3]` latch edges on `WM_KEYDOWN`/`WM_*BUTTONDOWN` (ignoring OS repeat bit 30), preventing dropped sub-frame taps while forwarding `Alt+F4` and `Alt+Space` to `DefWindowProcA`.
- **Gamepad Edge Detection**: Tracks raw XInput held button states separately from edge outputs to prevent repeat toggling on Start/Back/B/LB/RB.
- **SOCD Last-Input Priority** (`GameApp::ResolveSocd`): Overlapping Left + Right resolves to the most-recently-pressed direction so rapid direction reversals and wall-jumps never stall.
- **Window Ergonomics**: Auto-pause on `WM_KILLFOCUS` / `WM_ACTIVATEAPP(FALSE)` during active play, 2.5 s gameplay cursor auto-hide, `WM_MOUSEWHEEL` navigation across all menus and mission pages, and `WM_GETMINMAXINFO` `480×320` minimum client clamp.

---

## 6. Hidden Mini-Game (*The Possible Game*, `level20.txt`)

- **Entry**: Main Menu (`H` or button) or `EXTRA` pack (`level20`).
- **Level Overrides (`World::ApplyMiniGameOverrides`)**: Re-applied on `LoadLevel(20)` and `RestartLevel()`, mapping `tid=472..478` to `2x_hidgame_*` sprites, hazards on `476`/`477`, disabling `tid=58`, and synthesizing the `y = 5040..5080` solid floor with `2x_hidgame_line`.
- **Physics & Reward**: `vx = 290 px/s`, `g = 3500`, `13×15` hitbox, double-jump enabled (`jumpsRemaining = 1`, clearing 80px walls without ceiling-glue), full `0.20s` jump hold preserved on tap/click, shattering into 20 tumbling cubes on death. Reaching `m_miniGameMaxX + 200` fades to `VICTORY!`, completes mission #18, and unlocks **Possible Guy** (Character 7).

---

## 7. PC Definitive Edition Enhancements (Beyond Original)

1. **Speedrun PB Ghost Replay** (`World::RecordGhostSample` / `DrawGhost`): Records 30 Hz binary trajectories (`userdata/ghosts/lvl_<id>.gho`, atomic `MDGH` v1 files), renders a smooth interpolated holographic cyan PB ghost with `"PB"` badge, shows `"G"` markers on Level Select (cached for zero per-frame filesystem I/O), live PB pace on HUD, `+/-X.XXs` delta splits on Level Complete, and Pause Menu toggle (`PB GHOST REPLAY`).
2. **WORLD RUSH Continuous Speedrun Gauntlet**: Triggered via **`RUSH [G]`** on any of the 10 campaign/bonus worlds (auto-disabled on `EXTRA` sandbox levels), chains every level back-to-back with live cumulative `RUSH X/N` + `MM:SS.cc` + death HUD, dedicated `WORLD RUSH COMPLETE!` screen, and per-pack Rush PB persistence in `SaveSystem`.
3. **Practice Mode Checkpoints**: `[K]` drops a glowing cyan `CP` beacon saving `(x, y, isMini, gravityDir)` and `[L]` clears it; dying respawns cleanly at the checkpoint while locking PB/star/ghost overwrites (`PRACTICE CLEAR!`) for fair speedrunning.
4. **Dynamic Game Feel & Juice**: Procedural visual-only squash & stretch (zero physics impact), kinetic additive afterimage trails on high-energy abilities/dashes/double-jumps/balloons/cannon-flight, subtle tactile micro-hitstop (interactive only), session death markers ("Meat Boy Memory"), real-time fractional BGM time-dilation (`0.78×` pitch during Slow-Mo `[F]`), and Pause Menu `VISUAL FX & JUICE: HIGH/CLASSIC` toggle.
5. **Instant Quick-Switch Hero (`[Q]`) & Secret Item Radar**: Cycles unlocked heroes seamlessly mid-level (disabled during World Rush for pure speedrun integrity, along with Slow-Mo `[F]`) with floating action toast banners, and marks all 32 Secret Item levels directly on Level Select cards (`?` uncollected / gold `S` collected) plus `[SEC:?]`/`[SEC:OK]` in the inspector bar.
6. **Built-in PC Level Editor (`[E]`), 102-Item Palette, Batch Suite, Self-Managed Library & `.mdlvl` Sharing**: Expanded 5-tab atlas-verified palette — `TERRAIN` (33), `HAZARDS` (29), `GIZMOS` (14), `GOALS` (6), `DECOR` (20) — with `< 1/3 >` pagination, proportional thumbnails, 10 live world tileset skins (`ThemeCatalog.h`), 180-level Official Template Picker (`[T]`), 69-Background Visual Gallery (`[B]`), grid snap (`5 / 10 / 20 / 40 / OFF`), 12-row track/orbit/aim/free-`W×H` (`10..400px`) property inspector, 64-step Undo/Redo, official level remix (`RMX`), and one-click `[F5]` live playtest (isolated from campaign saves/ghosts, syncing BGM/footsteps/weather). Full batch editing includes marquee box multi-select (`MOVE` / `Shift+Drag`), batch drag-move/clone (`Ctrl+D`)/flip (`F`)/delete (`Del`), left-click hold flush grid-paint, right-click hold continuous paint-erase, and 2-click Clear Canvas (`CLR`/`CLR?`) — all single-step `Ctrl+Z` undoable. A self-managed `userdata/levels/` library (`LVLS` / `[L]` / `Tab`) provides zero-dialog auto-save (`SAVE` / `Ctrl+S`), 1-click Edit/Play, inline rename (`F2` via `WM_CHAR`), clone, external export (`Ctrl+Shift+S` or modal `EXPORT`), and 2-click delete; `IMPORT` (`Ctrl+O`) validates external `.mdlvl`/`.txt` files and automatically copies them into `userdata/levels/` with collision-safe naming.
7. **Unified EXE-Anchored `userdata/` Layout & Clean Build**: All runtime player data lives beside `MiniDash.exe` (`userdata/saves/minidash_save.cfg`, `userdata/ghosts/lvl_<id>.gho`, `userdata/levels/*.mdlvl`) regardless of launch working directory, with automatic non-destructive migration from legacy `minidash_save.cfg`, `minidash_ghosts/`, and `custom_levels/`. MSVC `.obj` intermediates are isolated under `win_client/build/obj/`, and `win_client/package_portable.bat` builds the complete portable release directory.
8. **1:1 Pixel-Snapped Dynamic TrueType Font Engine (`[F8]` / `FONT SETTINGS`)**: Uses Win32 GDI+ (`PrivateFontCollection`, zero extra DLLs) to rasterize TrueType fonts natively into exact screen-DPI size buckets (`targetPxH = round(35 * scale * userScale * pxPerVirtY)`), snapping glyph quads to integer physical pixels with fixed tabular digits (`0..9`) for jitter-free timers. Bundles SIL OFL 1.1 static fonts (`Nunito-Bold` default, `Outfit-Bold`, `Fredoka-SemiBold`, `JetBrainsMono-Bold`, `Silkscreen-Regular` pixel-crisp `D3D11_FILTER_MIN_MAG_MIP_POINT`, and `LXGWWenKaiLite-Medium` for EN/ZH), plus system `Bahnschrift` / `YaHei`, original `2x_font_map_help`, and automatic discovery/import of custom `.ttf`/`.otf` files in `userdata/fonts/`. Live `[F8]` customizer lets players adjust language, preset, size (`85%..125%`), and effect (`OFF` / `SHADOW` / `THIN` / `BOLD`).
9. **4-Tier GOLD Rating, Mushroom Indicators & Orientation Parity**: Level Select displays bright/dim `2x_map_button_mushroom` badges per level and legacy `stars==3` saves auto-upgrade to `4` (Golden Gamepad) when `bestTime <= goldTime`. Native left-facing monsters, turrets, and homing rockets use exact `+180°` + vertical-flip orientation parity (matching NDK `CustomDrawPre`).
10. **5-Tab Live Control Panel (`[F5]`/`[F6]`) & WYSIWYG World Tileset Skinning (`ThemeCatalog.h`)**: Unifies physics/assist/debug tuning (`1. PHYS`, `2. ASSIST`, `3. DEBUG`), live world skinning (`4. THEME`: background, tileset style, BGM, weather + live thumbnail & 5-tile sample strip), and persisted D3D11 Shader VFX controls (`5. SHADER`: Master FX, HDR Bloom, Retro Filter, Dark Lighting, Distortion). Official `cameraZoom` (`0.42..1.26` = `60%..180%`, default `0.70`) is persisted in `SaveSystem`, exposed in both the Pause Menu and Control Panel, preserved across `ResetTuning()`, and adjustable live during gameplay via **Mouse Wheel (`±5%`)** / **Middle-Click (`100%` reset)** with `0.60s` debounced saving.
11. **Platform Polish, UFO Containment, Checkpoint Track Stability & Performance**: Per-monitor `QueryDisplayHz()` (`MonitorFromWindow` + `GetMonitorInfoA`), XInput focus-return jump rising-edge suppression (`g_gpNeedResync`), async background OGG SFX preloading (`g_soundsMutex`), zero-lag **UFO interior boarding/concealment** (0.12 s open-hatch dive-in, closed-hatch flight, open-hatch dismount, ghost/afterimage suppression), full **Practice Checkpoint `[K]` snapshot/restore** preserving `SwitchButton`, `BreakBrick`, `ToggleBlock`, `tid=488`, `CrumbleBlock`, `m_cpFacingRight`, `baseX1/Y1`, parented child anchors, and loop-snap `renderPrev` clamping (eliminating multi-death rolling-log `tid=197/501` drift), plus hot-path zero-allocation cleanup and MSVC `/GL /LTCG /fp:precise` link-time optimization.

---

## 8. Build & Automated Tests

```bat
cd win_client
build.bat
build\MiniDash.exe --test-all-levels
build\MiniDash.exe --test-play
build\MiniDash.exe --test-p0-p1
```

- `--test-all-levels`: Verifies all 180 levels load cleanly with `spawnDeaths=0`.
- `--test-play`: Simulates walking, jumping, ceiling-clinging/running, and flight tilt visual capture.
- `--test-p0-p1`: Verifies 20 OGG decodes, full `SaveSystem` round-trip (incl. 8 heroes, 32 secrets, 18 missions, Rush PB, Ghost/FX/VFX toggles, camera zoom, widescreen), projectiles, lasers, star par times, multi-portals, shrink/grow portals, HeroCannon/Chainsaw/Ice/Chasers/Rollers/Birds/Fireflies, 240 Hz jump latching, full physics parity across all 8 characters + MiniGame, footer RGB `bgTint`, per-rect authored RGBA, Z-order sorting, SOCD resolution, 16:9 widescreen switching, Definitive Edition systems (PB Ghost round-trip, Practice Checkpoint anti-cheese, Quick-Switch Hero, World Rush lifecycle/EXTRA guard, 32/32 Secret Radar bijection, Kinetic Afterimages), 5-tab Control Panel tuning reset (`a9`), EN/ZH WenKai localization (`a10`), ThemeCatalog skinning & palette (`a11`), D3D11 + Shader VFX save/framebuffer verification (`a12`), and UFO interior boarding + official camera zoom + multi-death checkpoint roller stability (`a13`).
