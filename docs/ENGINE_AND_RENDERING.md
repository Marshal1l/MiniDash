# Core Engine, Physics, D3D11/HLSL Rendering & Procedural Audio

This document describes the shared native runtime used by both **Classic MiniDash** and **Cyber-Ink Edition**.

Back to [Master Design Document](DESIGN.md).

---

## 1. Binary Level & Asset Format (`LevelData`)

- **Official Format (`level*.txt`)**:
  - **Header**: `int32_t rectCount`.
  - **Body**: `rectCount × 284`-byte packed `RawGameRectData` records (`static_assert(sizeof == 284)`), storing `typeId`, `uid`, `layer`, `x1/y1/x2/y2`, `flipX/Y`, `isPassable`, `rotated90`, `scale`, `isFreeSize`, `aimAngle`, `angle`, `parentUid`, linear tracks (`moveDir*`, `moveDuration*`, `movePause*`, `moveVel*`), circular/pendulum orbits (`orbitPhase`, `orbitSpeed`, `orbitRadius`, `orbitPendulumMode`, `orbitAmp`), per-rect authored RGBA (`colorR/G/B/A`, `0..255` at `0x0BC..0x0C8`), `param1/2/3`, and `drawAtEndPoint`.
  - **Footer (`540` bytes)**: `bgId` (`36`), atmospheric background RGB tint (`40..48`), `spawnX/spawnY` (`56`/`60`), and GOLD / 3★ / 2★ / 1★ par times (`160..172`, `t0..t3`). Cyber-Ink custom levels (`.mdink`) store mood, backdrop index, and source stage metadata inside reserved footer offsets.
- **Custom Extensions**:
  - `.mdlvl`: Classic Level Editor files under `userdata/levels/`.
  - `.mdink`: Standalone Cyber-Ink Level Editor files under `userdata/ink_levels/`.
- **Sprite Atlas Filtering (`SpriteAtlas`, `win_platform.cpp`)**:
  - Assets are authored at `2×` resolution and rendered at `0.5f * scale` (with `1.005f` tile seam overlap matching original `gameRect::Draw`).
  - **Alpha-Edge RGB Bleed**: On load, transparent pixels (`alpha == 0`, originally `(255,255,255,0)`) inherit adjacent opaque RGB values alongside `D3D11_TEXTURE_ADDRESS_CLAMP`, eliminating bright linear-filtering seams.
  - **`Decor` vs `Solid` Rule (`GameRect::SetupSpriteAndKind`)**: Decorative `typeId`s force `isSolid = false` regardless of serialized `raw.isPassable`, whereas solid/variable tilesets honor `raw.isPassable`.

---

## 2. 360 Hz Deterministic Simulation & Input (`World`, `WinPlatform`, `GameApp`)

### 2.1 Fixed Substep Loop & Interpolation
- Outer fixed **60 Hz** ticks (`kFixedDt = 1/60 s`) execute **6 internal substeps** (**360 Hz**, matching NDK `ProcessAllRects`), guaranteeing deterministic physics across 60/120/144/240+ Hz displays.
- Rendering linearly interpolates the hero, moving platforms, parented children, and projectiles between previous and current physics states via `m_renderAlpha`.
- Contact, coyote, and environment timers (`onGroundSubsteps = 6`, `onCeilingSubsteps = 6`, `onWallJumpSubsteps = 13`, `onWallSlideSubsteps = 6`, `coyoteSubsteps = 60`, `iceSubsteps = 10`, `waterSubsteps = 15`, `sandSubsteps = 15`) decrement strictly per 360 Hz substep.
- Horizontal acceleration steps `inputVx` by `±90 px/s` per 60 Hz frame (`±350 * speedMul` in 4 frames), while `wallJumpVx` decays by `* 0.97` per substep (clamped to `0` below `100`).

### 2.2 Collision Buckets & Update Order
- `RebuildBuckets()` separates static decor from `m_solidIndices`, `m_mechIndices`, `m_triggerIndices`, `m_waterSandIndices`, `m_parentedIndices`, and `m_lightPropIndices` so 360 Hz substeps skip non-interactive geometry.
- Resolution runs **Horizontal → Vertical MTV** with opposing-block crush detection.
- Inside **Cyber-Ink** stages, `UpdateInkBoss(dt)` executes **after** `UpdateInkSlash(...)` so counter-slashes and pogo-parries always win tie-breaker frames over Boss contact damage.

### 2.3 Input Ergonomics & Stuck-Key Hardening
- **Lossless Micro-Tap Latching**: `g_keysPressed[256]` and `g_mousePressed[3]` latch edges on `WM_KEYDOWN` / `WM_*BUTTONDOWN` (ignoring OS auto-repeat bit 30), forwarding `Alt+F4` / `Alt+Space` cleanly to `DefWindowProcA`.
- **Gamepad Edge Tracking**: Dynamically loads XInput (`xinput1_4` / `1_3` / `9_1_0`), separates held button state from edge triggers, and suppresses phantom rising-edge jumps on focus return (`g_gpNeedResync`).
- **SOCD Last-Input Priority** (`GameApp::ResolveSocd`): Simultaneous Left + Right resolves to the most recently pressed direction.
- **IME Disable & `ReconcileStuckKeys()`**: Disables Windows IME during active gameplay and reconciles key states against `GetAsyncKeyState` to eliminate phantom continuous movement (e.g., stuck leftward walking after Alt-Tab or modifier combos).
- **Window Ergonomics**: Auto-pause on `WM_KILLFOCUS` / `WM_ACTIVATEAPP(FALSE)`, 2.5 s idle cursor hide, `WM_MOUSEWHEEL` menu/zoom support, Per-Monitor DPI Aware V2, and `480×320` minimum client clamp (`WM_GETMINMAXINFO`).

---

## 3. Direct3D 11 + DXGI Flip Model & Embedded HLSL Pipeline (`WinPlatform`)

```mermaid
flowchart LR
    Quads["Batched 2D Quads (Ring VB)"] --> HDR["HDR Offscreen Target (R16G16B16A16_FLOAT)"]
    HDR --> Extract["PS_BloomExtract"]
    Extract --> Blur["PS_BloomBlur (Half + Quarter)"]
    HDR --> Comp["PS_PostComposite (CAS, Filter, 16-Light, Warp)"]
    Blur --> Comp
    Comp --> Swap["DXGI Flip Discard SwapChain (WARP Fallback)"]
```

- **Low-Latency Presentation**: `DXGI_SWAP_EFFECT_FLIP_DISCARD`, `SetMaximumFrameLatency(1)`, tearing support for VRR/high-Hz displays, and automatic `D3D_DRIVER_TYPE_WARP` software fallback.
- **2-Pass Z-Order & Additive Pass**: `m_rects` is stably sorted by `layer` (hero `layer == 10`). Terrain/entities (`layer <= 10`) → lasers, projectiles, particles, hero, pixies → foreground (`layer > 10`). Additive quads (`SRC_ALPHA` / `ONE`) flush cleanly for lights, rockets, halos, and VFX bursts.
- **Embedded HLSL Filters (`vfxRetroFilter`)**:
  - `0` Clean CAS HD (5-tap zero-ringing sharpening)
  - `CRT`, `MiniBoy` green DMG, `Noir`, `Pocket LCD`
  - **Synthwave / Cyber-Neon**: Sobel edge extraction with cyan/magenta HDR neon outlines + scrolling perspective grid
  - **Sketchbook & Halftone**: Watercolor paper tooth + low-FPS pencil boil + comic halftone dots
  - **Ink-Wash / Cyber-Ink (`retroMode == 7 / 8`)**: Xuan-paper scroll texture, vignette, mood color grading across 10 moods, decoupled cleanly from Classic UI skin selection
- **16-Light `ShaderLight2D` Table**: Populated dynamically each frame from lamps (`tid=70/74`), fireballs, lasers, mushrooms, portals, shields, Ink stone lamps, Bosses, active shockwaves/blades/bells (gold Bronze bells, cyan parryable Jade bells/cards/masks), and projectiles.
- **Localized Distortion & Extreme Weather**:
  - **Thunderstorm Night Rain**: Slanted rain streaks, ground splash rings, periodic lightning flash + procedural `__thunder_rumble`.
  - **Volcanic Heat Haze**: Localized shader refraction above fire/lava props.
  - **Slow-Mo & Shockwave Radial Warp**: Subtle hit/parry/time-slow screen-space ripples (strictly disabled on light-paper Cyber-Ink moods and during lateral Ink Dash to avoid flicker).
- **16:9 Widescreen (`[F10]`)**: Expands virtual canvas from `480×320` (3:2) to `568×320` (16:9, matching NDK iPhone 5 layout) with seamless background tiling and responsive HUD anchoring.

---

## 4. Typography, Localization & UI Skins (`HgeFont`, `Loc`, `UiTheme`)

- **1:1 Pixel-Snapped GDI+ TrueType Engine (`HgeFont`)**:
  - Renders static `.ttf`/`.otf` fonts via Win32 GDI+ (`PrivateFontCollection`, zero extra DLLs) into exact screen-DPI pixel buckets (`targetPxH = round(35 * scale * userScale * pxPerVirtY)`), snapping glyph quads to integer physical pixels with fixed tabular digits (`0..9`).
  - **Per-`(effectMode, pxH)` Bucket Cache** (cap `96`): Prevents `ClearBuckets()` thrashing and guarantees Classic FPS/HUD text stays razor sharp when switching between Classic, InkHub, and light-paper skins.
  - **Bundled SIL OFL 1.1 Fonts**: `Nunito-Bold` (default), `Outfit-Bold`, `Fredoka-SemiBold`, `JetBrainsMono-Bold`, `Silkscreen-Regular` (point-filtered pixel mode), and `LXGWWenKaiLite-Medium` (EN/ZH CJK), plus system `Bahnschrift` / `YaHei`, original `2x_font_map_help`, and auto-discovered custom fonts in `userdata/fonts/`.
- **Bilingual Localization (`Loc.h`)**: Runtime EN / 简体中文 switching via `[F9]` (or `[F8]` modal).
- **UI Skins (`UiTheme.h`)**: 5 switchable Classic skins (*Arcade Blue-Gold*, *Kraft Paper* with dark-brown ink contrast, *Industrial Hazard*, *Cyber-Neon Purple*, *MiniBoy Pixel Green*) + standalone *InkWash/Cyber-Ink* obsidian glass styling. Skin choice is **strictly decoupled** from gameplay `vfxRetroFilter`.

---

## 5. Audio Engine & Zero-Asset Procedural Synthesis (`AudioSystem`)

- **44.1 kHz Stereo `waveOut` Mixer**: Decodes original OGG BGM/SFX asynchronously via `stb_vorbis` under `g_soundsMutex`, eliminating startup hitches and supporting real-time fractional BGM time-dilation (`0.78×` pitch during Classic Slow-Mo `[F]`).
- **16-Band Goertzel Spectrum**: Computed directly inside `FillMixBuffer` to drive the Jukebox visualizer and **Audio-Reactive World** bloom/lighting modulation.
- **Sample-Locked BGM Overlay (`g_bgmOverlayVoice`)**: Synchronized to `g_bgmPosFrac` with click-free gain slewing for dynamic music layers.
- **Zero-Asset Procedural Cyber-Ink Soundscape**:
  - Exact 8.0 s (`352800` frames) seamless loops: `ink_bgm_guqin` (pentatonic Guqin/Xiao), `ink_bgm_storm` (night rain/wind), and 120 BPM `ink_bgm_drums` (war taiko + bamboo clapper ramped smoothly by `World::GetInkCombatIntensity()`), overlaid with subtle dark-synth sub-bass atmosphere.
  - Synthesized SFX suite: `ink_parry` (metallic guqin clang), `ink_boss_wave`, `ink_clash`, `ink_slash`, `ink_dash`, `ink_break`, `ink_lantern`, `ink_seal`, `ink_death`, and `__thunder_rumble`.
