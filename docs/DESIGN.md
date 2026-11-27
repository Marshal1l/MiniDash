# MiniDash Windows Native Port — Design Document

## 1. Goals & Constraints

- **1:1 Behavioral Fidelity**: Reconstruct the original *Mini Dash* gameplay, physics, level mechanics, and hidden mini-game based on reverse-engineered behavior from `lib_mini_dash_ndk.so` and the original binary level/atlas assets.
- **Zero External Runtime Dependencies**: Built with MSVC (`/MT`) targeting native Win32, OpenGL, and XAudio2, requiring no third-party DLLs at runtime.
- **Standalone Verification**: Provide deterministic headless/automated verification (`--test-all-levels`, `--test-play`, `--test-p0-p1`) alongside interactive play.

---

## 2. Module Architecture

```text
win_client/src/
├── main.cpp                    # Entry point, window loop, automated test runners
├── platform/
│   └── win_platform.{h,cpp}    # Win32 windowing, input, OpenGL 2D quads/textures, XAudio2
├── engine/
│   ├── LevelData.{h,cpp}       # Binary level*.txt loader (284-byte RawGameRectData + footer)
│   ├── SpriteAtlas.{h,cpp}     # Multi-page .cfg/.png atlas loader & standalone image loader
│   ├── TypeMap.h               # World-specific typeId -> (sprite, RectKind, animated) tables
│   ├── HgeFont.{h,cpp}         # Bitmap font (.fnt/.png) renderer
│   ├── AudioSystem.{h,cpp}     # stb_vorbis OGG decoder & XAudio2 BGM/SFX mixer
│   └── SaveSystem.{h,cpp}      # minidash_save.cfg persistence (stars, times, 32 secrets)
└── game/
    ├── GameApp.{h,cpp}         # AppScreen state machine, WorldPack definitions, HUD/UI
    ├── GameRect.{h,cpp}        # Entity state, mechanics (MechType), animation, rendering
    └── World.{h,cpp}           # 60 Hz physics simulation, collision resolution, camera, mini-game
```

---

## 3. Data & Asset Pipeline

### 3.1 Level Format (`level*.txt`)
- Header: `int32_t rectCount`.
- Body: `rectCount` × `284`-byte `RawGameRectData` records containing `typeId`, `layer`, `rawX1/Y1/X2/Y2`, `flipX/Y`, `isPassable`, `rotated90`, `scale`, `isFreeSize`, `parentUid`, `portalPartnerUid`, and mechanic parameters (`param1/2/3`, `period`, `speed`, etc.).
- Footer: `540` bytes containing `bgId` (offset `36`), `spawnX/spawnY` (offsets `56`/`60`), and 3-star time thresholds (`160..172`).

### 3.2 Sprite Atlases & Type Mapping (`TypeMap.h`)
- World selection maps each `levelIndex` to a `WorldId` (`WORLD_LEVEL0`, `WORLD_TUTORIAL`, `WORLD_1`, `WORLD_2`, `WORLD_3`, `WORLD_BONUS`).
- Assets are authored at `2x` resolution and drawn at `0.5f * scale`.
- **Decor vs Solid Rule** (`GameRect::SetupSpriteAndKind`):
  - Original `SetupSprites` forces `isPassable = 1` on decorative `typeId`s even when the level editor serialized `raw.isPassable == 0`.
  - `RectKind::Decor` entries therefore force `isSolid = false` and `kind = RectKind::Decor`, while tilesets that act as either solid or background depending on `raw.isPassable` (e.g., `WORLD_1` `186..194`, `WORLD_BONUS` `422..423`) are mapped as `RectKind::Solid` so `raw.isPassable` governs solidity.

---

## 4. Physics & Collision Simulation (`World`)

### 4.1 Fixed-Timestep Simulation & High-Refresh Interpolation
- Physics runs at a fixed **60 Hz** (`kFixedDt = 1/60s`, accumulator clamped to avoid spiral-of-death), while rendering interpolates entity/hero positions at the monitor's refresh rate (e.g., **240 Hz**).
- Frame-based counters (`onGroundFrames`, `onCeilingFrames`, `onWallFrames`, `iceFrames`) are decremented **once per 60 Hz physics tick** rather than per render frame so coyote time and wall-cling windows remain refresh-rate independent.

### 4.2 Collision Resolution (`World::ResolveCollisions`)
1. **Horizontal step first**: Integrates `vx + wallJumpVx` (plus ice carry when grounded), resolves solid AABBs, updates `onWallLeft`/`onWallRight`/`onWallFrames`, and records `m_wallRectIdx` for moving-platform wall-cling carry.
2. **Vertical step second**: Integrates `vy` (and quicksand sink), resolves floor/ceiling collisions with MTV depenetration so moving-block squeezes push out cleanly or crush-kill when pinned from both sides instead of teleporting.
3. **Interactive Mechanics & Triggers**:
   - **Moving platforms & parent chains**: Multi-pass parent offset propagation (`ApplyInitialTrackPositions` + `UpdateMechanics`).
   - **Conveyors (`tid=116`)**: Directional surface velocity (`flipX ? -|param1| : param1`).
   - **Water (`tid=22`) & Quicksand (`tid=118`)**: Deep-fill rendering and `y2 + param1` hitbox extension.
   - **Bear Trap (`tid=196`)**: `0.10s` dwell trigger, inset hitbox, frame-3 lethal window, and frame-6 re-arm.
   - **UFO (`tid=179`)**: 3-state capture / flight (`jumpHoldTimer = 0.1s`) / jump-dismount state machine.
   - **Exit Door (`tid=58`)**: Static idle frame `door_01`, circular `< ~28px` proximity trigger, and `door_01..29` exit animation.

---

## 5. Hidden Mini-Game (*The Possible Game*, `level20.txt`)

- **Trigger & Entry**: Accessible from `MainMenu` (**H** key or button) or `EXTRA` pack (`level20`).
- **Level Overrides (`World::ApplyMiniGameOverrides`)**:
  - Re-applied on both `LoadLevel(20)` and `RestartLevel()` (because `ResetMechanicState()` would otherwise revert `tid=472` back to `MechType::Sand` / `isSolid = false`).
  - Maps `tid=472..478` to `2x_hidgame_*` sprites with `isSolid = true` and `mech = MechType::None` on solid blocks, `RectKind::Hazard` on `476` (spikes) and `477` (water), and disables `tid=58`.
  - Synthesizes the continuous `y = 5040..5080` solid floor (`origSolid = true`) and tiles `2x_hidgame_line` along `y = 5040`.
- **Auto-Runner Physics**:
  - Constant rightward velocity `vx = 290.0f` (`facingRight = true`).
  - Wall-slide slow-fall (`kWallSlideVy`) is disabled in mini-game mode.
  - Matches original `miniGame::StylusUp` (no-op) by preserving the full `0.20s` `jumpHoldTimer` on tap/click (`!m_isMiniGame` guard on release cut).
- **Victory**: Triggered when `hero.x1 > m_miniGameMaxX + 200.0f`, fading to black with `VICTORY!` before completing the level.

---

## 6. Build & Automated Tests

```bat
cd win_client
build.bat
build\MiniDash.exe --test-all-levels
build\MiniDash.exe --test-play
build\MiniDash.exe --test-p0-p1
```

- `--test-all-levels`: Verifies all 180 levels load with `spawnDeaths=0`.
- `--test-play`: Simulates walking, jumping, and ceiling-running physics.
- `--test-p0-p1`: Verifies audio decoding, save round-trip, projectiles, star times, portals, secret items, and 240 Hz jump parity.
