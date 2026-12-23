# Cyber-Ink Edition — 25 Stages, Parkour Suite & 8 Bosses

The **Cyber-Ink Edition** is a standalone campaign inside MiniDash combining *Katana ZERO*-inspired neon contrast, *Hollow Knight*-style aerial pogo parkour, *Cuphead*-inspired multi-phase Boss choreography, and Song Shan-Shui ink-wash aesthetics — strictly isolated from Classic MiniDash.

Back to [Master Design Document](DESIGN.md).

---

## 1. Strict Dual-Edition Isolation

| Boundary | Classic MiniDash | Cyber-Ink Edition |
| --- | --- | --- |
| **Mechanism IDs** | `tid < 900` | `tid 901..933` (`InkMechanismCatalog.h`) |
| **Save File** | `userdata/saves/minidash_save.cfg` | `userdata/saves/ink_save.cfg` |
| **F5 Tuning Profile** | `m_classicTuning` (5 tabs) | `m_inkTuning` (isolated 3 tabs: `PHYS`, `ASSIST`, `DISPLAY`) |
| **Level Editor & Format** | `LevelEditor` (`userdata/levels/*.mdlvl`) | `InkLevelEditor` (`userdata/ink_levels/*.mdink`) |
| **Character & Items** | 8 Heroes, Shop Magnet, `[E]`/`[F]`, `[Q]` | Fixed **Wanderer** (Dash + 360° Slash/Parry) |
| **HUD & Filter** | Classic UI Skins (`ui_skin`), independent `vfxRetroFilter` | Obsidian-glass Cyber-Ink HUD & mood-locked shader |

---

## 2. Core Moveset, Parry System & Color Grammar

All 25 stages are designed strictly around **one clean, unchanging moveset** (zero late-game ability bloat):
- **Move / Jump / Double-Jump / Wall-Cling & Wall-Jump**: Tuned 360 Hz responsive platforming with generous coyote & jump buffering.
- **Zero-Shake Horizontal Ink Dash (`Shift` / `X` / `C` / `RMB`)**: Brief lateral burst with shockwave i-frames, bamboo-screen shatter, and **zero camera shake or screen flicker**. Refreshes on ground, wall, lantern, pogo saw/drone/node, dash crystal, bumper, parry, or Boss seal hit.
- **360° Omni-Slash & Aerial Pogo (`LMB` / `J`)**: Slices bamboo screens, enemies, levers, and projectiles; downward slashes pogo-bounce cleanly and reset air-jump + dash charge.
- **Projectile Parry Reflection**: Slashing unreflected enemy orbs, ricochet discs, wind crescents, cyan playing cards, cyan opera masks, or cyan jade chime bells deflects/counters them (with `±22° / 440 px` soft lock-assist on deflected orbs), triggering `0.036–0.042 s` hitstop, cyan/gold sparks, dash refresh, `"ink_parry"` metallic-guqin SFX, and high-speed counter damage.

### Visual Interaction Color Grammar

| Color | Meaning | Examples |
| --- | --- | --- |
| **Glowing Cyan** | **Parryable / Counter-Attack** (slashes shatter/reflect + bonus pogo & dash reset) | Parryable playing cards, opera masks, jade chime bells, parry targets, dash crystals |
| **Silver-Cyan / Gold Metal** | **Reusable Pogo Surface** (down-slash bounces & refreshes dash, never safe to touch) | Pogo saws, orbit saws, armored pogo drone top armor, landed bronze opera bells |
| **Bright Emerald / Green** | **One-Shot Break-on-Pogo / Reset** | Break-on-pogo nodes (2.5 s respawn), Dash Crystal |
| **Crimson / Vermilion / Amber** | **Lethal Hazard** (dodge, jump over, or dash i-frame through) | Spikes, retract spikes, flame vents, plume whips, steam plumes, mortar bombs |

---

## 3. 10 Visual Moods & 13 Nano Banana Backdrops

- **7 Core Cyber-Ink Backdrops (`v2.1.0`)**: `ink_cyber_hub`, `ink_cyber_dawn`, `ink_cyber_dusk`, `ink_cyber_storm`, `ink_cyber_bloodmoon`, `ink_cyber_facility`, `ink_cyber_rooftop` — paired with 4 RGBA sprites/VFX (`ink_sprite_boss2` legacy ref, minimalist drone orb `ink_sprite_turret`, `ink_vfx_portal`, `ink_vfx_burst`).
- **6 High-Contrast Expansion Backdrops (`v2.2.0`)**: `ink_bg_sky_palace`, `ink_bg_sakura_day`, `ink_bg_jade_crystal`, `ink_bg_aurora_peak`, `ink_bg_golden_citadel`, `ink_bg_crystal_cavern` — introducing bright ivory, sakura daylight, emerald cavern, and aurora snow moods alongside night arenas.

---

## 4. Complete 25-Stage Campaign (`InkStageBuilder.cpp`)

| # | Title (EN / ZH) | Mood | BG | Gold / 3★ / 2★ (s) | Focus |
| --- | --- | --- | --- | --- | --- |
| 1 | NEON PEAKS / 霓虹孤峰 | 0 | 0 | `14.5 / 21.0 / 32.0` | Dash & omni-slash basics |
| 2 | CYBER BAMBOO / 赤霓竹林 | 1 | 1 | `17.5 / 25.0 / 38.0` | Vertical lanterns & wind-springs |
| 3 | STORM PAGODA / 雨夜霓塔 | 2 | 2 | `20.5 / 29.0 / 44.0` | Night rain, dynamic lamps, lightning |
| 4 | BLOOD SANCTUM / 血月霓殿 | 3 | 3 | `35.0 / 55.0 / 80.0` | **Boss #1: Blood-Moon Blade (5 HP)** |
| 5 | LASER SWITCH / 激光开关 | 2 | 5 | `21.0 / 30.0 / 45.0` | Pressure switches, gates, pulse lasers |
| 6 | CONVEYOR BLITZ / 传送带突进 | 1 | 5 | `22.0 / 32.0 / 48.0` | High-speed belts & flame vents |
| 7 | ELEVATOR SHAFT / 升降竖井 | 2 | 5 | `24.0 / 35.0 / 52.0` | Rising elevator shaft & turrets |
| 8 | PORTAL FOLD / 传送门折叠 | 2 | 6 | `23.0 / 33.0 / 50.0` | Color-coded paired warp portals |
| 9 | PURGE ESCAPE / 光墙追逐 | 3 | 6 | `20.0 / 29.0 / 42.0` | Advancing laser purge wall escape |
| 10 | SHRINE ARCHON / 悬殿墨傀 | 3 | 6 | `42.0 / 65.0 / 95.0` | **Boss #2: Shrine Archon (6 HP)** |
| 11 | POGO GAUNTLET / 下劈试炼 | 2 | 5 | `21.0 / 30.0 / 45.0` | Pogo saws, armored drones, break nodes |
| 12 | UPDRAFT CLIMB / 气流脆壁 | 1 | 6 | `22.0 / 32.0 / 48.0` | Crumble walls, slash levers, updrafts |
| 13 | DOMINO SPRINT / 崩桥疾跑 | 3 | 6 | `20.0 / 29.0 / 42.0` | Domino collapse bridge chain sprint |
| 14 | SKY PALACE / 白玉云宫 | 4 | 7 | `42.0 / 62.0 / 90.0` | Bright daylight long-span parkour |
| 15 | SAKURA GALE / 樱风绝壁 | 5 | 8 | `44.0 / 65.0 / 95.0` | Sakura wind-gale & orbit saw rhythm |
| 16 | JADE GAUNTLET / 翡翠绝渊 | 6 | 9 | `48.0 / 72.0 / 105.0` | Emerald crystal precision chaining |
| 17 | AURORA SUMMIT / 极光雪巅 | 7 | 10 | `78.0 / 110.0 / 155.0` | Extended aurora endurance ascent |
| 18 | PATH OF TRIALS / 苦痛圣殿 | 8 | 11 | `105.0 / 150.0 / 215.0` | White-Palace inspired ultimate parkour |
| 19 | CRYSTAL SPIRE / 紫晶鸣渊 | 9 | 12 | `68.0 / 102.0 / 150.0` | Hollow-Knight inspired rhythm/flip spire |
| 20 | GALE FAN-MASTER / 绯扇墨客 | 5 | 8 | `40.0 / 62.0 / 92.0` | **Boss #3: Gale Fan-Master (7 HP)** |
| 21 | INK WEAVER / 织墨蛛姬 | 9 | 12 | `44.0 / 68.0 / 100.0` | **Boss #4: Ink Weaver (9 HP)** |
| 22 | ASTRAL SHOGUN / 苍穹天尊 | 8 | 11 | `48.0 / 74.0 / 110.0` | **Boss #5: Astral Shogun (8 HP)** |
| 23 | DICE-FIEND / 骰机墨魔 | 3 | 6 | `45.0 / 68.0 / 100.0` | **Boss #6: Roulette Dice-Fiend (9 HP)** |
| 24 | IRON-DRAKE / 墨铁龙辇 | 2 | 5 | `50.0 / 76.0 / 112.0` | **Boss #7: Iron-Drake Express (11 HP)** |
| 25 | OPERA MASTER / 梨园傀师 | 4 | 7 | `50.0 / 76.0 / 112.0` | **Boss #8: Puppetmaster Opera (12 HP)** |

---

## 5. Modular Mechanism Catalog (`InkMechanismCatalog.h`, 33 Specs)

| Category | `tid` | Name (EN / ZH) | Core Params |
| --- | --- | --- | --- |
| **Parkour** | `903` | Wind-Spring Pad / 弹风竹台 | Resizable launch pad |
| **Parkour** | `908` | Rising Elevator / 触发电梯 | Rise Speed, Stop Y |
| **Parkour** | `914` | Pogo Saw / 可下劈金属锯 | Spin deg/s, linear & bidirectional orbit track |
| **Parkour** | `915` | Armored Pogo Drone / 重甲垫脚体 | Bounce Mul, side-immune top-pogo drone |
| **Parkour** | `916` | Pogo Node / 脆裂下劈节点 | Respawn (s), Bounce Mul |
| **Parkour** | `917` | Crumble Wall / 剥落脆墙 | Crumble (s), Respawn (s) |
| **Parkour** | `918` | Updraft Vent / 上升气流 | Strength, Switch Mode |
| **Parkour** | `920` | Domino Tile / 连锁塌陷板 | Chain Delay, Collapse (s), Respawn (s) |
| **Parkour** | `923` | Dash Crystal / 凌空回气晶 | Respawn (s) |
| **Parkour** | `924` | Rhythm Block / 节拍虚实块 | Period (s), Group (`0/1`), Phase |
| **Parkour** | `925` | Kinetic Bumper / 强力弹射核 | Launch Spd, Up Boost |
| **Parkour** | `927` | Crystal Flip-Slab / 晶刺翻板 | Period (`0`=step), Hold (s), Phase |
| **Hazard** | `907` | Pulse Laser / 脉冲激光 | Angle deg, Period (s), Phase |
| **Hazard** | `909` | Purge Laser Wall / 净化光墙 | Advance Speed, Stop X |
| **Hazard** | `912` | Missile Turret / 导弹炮台 | Fire Interval, Init Delay (parryable rockets) |
| **Hazard** | `913` | Flame Vent / 周期喷火口 | Period (s), Phase |
| **Hazard** | `922` | Retracting Spikes / 周期伸缩刺 | Period (s), Phase |
| **Gadget** | `905` | Pressure Switch / 压力开关 | Activates gates/updrafts |
| **Gadget** | `906` | Switch Gate / 开关闸门 | Start Mode (`1/-1`) |
| **Gadget** | `911` | Warp Portal / 配对传送门 | Pair ID (`0..3`) |
| **Gadget** | `919` | Slash Lever / 挥斩拉杆 | Toggle (`0/1`) |
| **Gadget** | `921` | Stage Checkpoint / 关卡检查点 | Mid-stage respawn anchor |
| **Gadget** | `926` | Parry Seal Target / 弹反符印靶 | Toggle (`0/1`) |
| **Enemy** | `901` | Ink Oni / 巡山墨鬼 | Patrol Speed, Patrol Range |
| **Enemy** | `902` | Talisman Spirit / 朱砂符妖 | Fire Interval (track-capable) |
| **Boss** | `904` | Blood-Moon Boss / 血月剑魔 | Arena Left/Right (5 HP) |
| **Boss** | `910` | Shrine Archon / 悬殿墨傀 | Arena Left/Right, Floor Y (6 HP) |
| **Boss** | `928` | Gale Fan-Master / 绯扇墨客 | Arena Left/Right (7 HP) |
| **Boss** | `929` | Ink Weaver / 织墨蛛姬 | Arena Left/Right, Floor Y (9 HP) |
| **Boss** | `930` | Astral Shogun / 苍穹天尊 | Arena Left/Right (8 HP) |
| **Boss** | `931` | Dice-Fiend / 骰机墨魔 | Arena Left/Right, Floor Y (9 HP) |
| **Boss** | `932` | Iron-Drake / 墨铁龙辇 | Arena Left/Right (11 HP) |
| **Boss** | `933` | Opera Master / 梨园傀师 | Arena Left/Right, Floor Y (12 HP) |

---

## 6. 8-Boss Roster & Unified Combat/VFX Design Standard

### Universal Fairness & Readability Standard
1. **Zero Un-Telegraphed Teleports**: Bosses #6–#8 use capped-speed steering (`moveBossToward`) so frame-to-frame motion is always smooth (`< 14 px/frame`, verified automatically in `--test-p0-p1`). Boss #5's warp displays an explicit `WarpTelegraph` beacon with zero pre-arrival damage.
2. **Animation First → Damage Second → Non-Lethal Taper**:
   - `DrawBossHazardLineAnim` (Boss #4, #6, #8): Converging guide beam + endpoint anchor diamonds → brief `0.03 s` lethal flash-in → dark-rimmed outer glow + pale core → `0.10 s` non-lethal taper-out.
   - `DrawBossPillarAnim` (Boss #4, #7): Floor grate seal + segmented rising pre-jet column + rising sparks → quadratic `0.11 s` upward eruption (hurtbox strictly follows `curH`) → `0.14 s` non-lethal fade-out.
   - `InkShockwave`, playing cards (`0.14 s` pop-out), orbiting opera masks (`0.35 s` bloom-out), and magician gloves (`0.62 s` materialize + windup) never deal instant frame-0 damage.
3. **Balanced Dark-Backdrop Contrast**: Layer dark ink rims beneath neon amber/magenta/cyan/gold effects so beams, steam plumes, and cards stay legible on dark rain/casino backdrops without harsh bloom blowout.
4. **Decoupled AI Transitions**: Bosses #6–#8 use internal move starters (`startDiceMove`, `startDrakeMove`, `startOperaMove`) and free blade-slot allocators so state changes and stagger hits never abruptly delete active bells, masks, cards, or mortar bombs.

### Boss Roster

| Boss | Stage / `tid` | HP & Phases | Signature Mechanics |
| --- | --- | --- | --- |
| **#1 Blood-Moon Blade** | Stage 4 (`904`) | **5 HP** | *Iai Dash-Slash* (pogo-parry), *Cinnabar Orb Barrage* (`1→2→3` parry orbs), *Leap Slam* + dual shockwaves |
| **#2 Shrine Archon** | Stage 10 (`910`) | **6 HP** | Procedural Cyber-Ink redesign (zero raster PNG); *3-Orb Fan + P2 Homing Missile*, *Sweeping Laser*, *Dive Slam + Stagger* |
| **#3 Gale Fan-Master** | Stage 20 (`928`) | **7 HP** (P2 `≤ 4`) | Redesigned jitter-free physics; *FanGustCast* (wind push + 3 crescents), *FanRicochetCast* (bouncing parryable fan discs), *FanVaultArc* (parabolic leap), *P2 FanCycloneCast* |
| **#4 Ink Weaver** | Stage 21 (`929`) | **9 HP** (P2 `≤ 5`, P3 `≤ 2`) | *WebWeave* (5→6 silk laser lines, double-wave in P2), *NeedleTelegraph* (tethered pogo needle), *PillarCast* (violet ink spires), *CocoonBurst* (offset 8-bolt rings) |
| **#5 Astral Shogun** | Stage 22 (`930`) | **8 HP** (P2 `≤ 4`) | *SwordRainCast* (sky-sword curtain), *ComboTelegraph* (3-step phantom slash), *WaveCast* (parryable crescent), *WarpTelegraph* pre-arrival beacon → *StarBurst* |
| **#6 Roulette Dice-Fiend** | Stage 23 (`931`) | **9 HP** (P2 `≤ 5`) | *Cuphead King Dice inspired*: Extended **8 / 10-card `DiceParade`** (3 / 4 cyan parryable cards firing homing bolts), *SlotRoulette* (coins / diagonal neon lasers / staggered orbs), **true paired `MagicianClap`** (`0.62 s` symmetric windup + reticle → exact simultaneous collision bursting 4 parryable orbs), *P2 JackpotFrenzy* spiral |
| **#7 Iron-Drake Express** | Stage 24 (`932`) | **11 HP** (P2 `≤ 8`, P3 `≤ 5`) | *Cuphead Grim/Express 3-phase transformation*: P1/P2 horned locomotive with **rail-track `SteamCharge`**, in-place **`BoilerMortar`** (with floor landing ember reticles & telegraphed impact flame build-up), **`FurnaceVent`** (`0.68 s + 0.14 s` staggered grate telegraphs + layered amber-cyan steam plumes); **P3 unchained floating skull + 5-segment flaming spine tail (`5 full HP`)** with lift-off anchor, figure-8 flight, and dotted parabolic dive preview |
| **#8 Puppetmaster Opera** | Stage 25 (`933`) | **12 HP** (Act II `≤ 8`, Act III `≤ 4`) | *Cuphead Sally Stageplay / Djimmi 3-Act theatre*: *PlumeWhip* (double-wave crisscross crimson whips + twin shockwaves in Act II/III), *MaskCarousel* (sweeping stage + rhythmic 3-orb spreads while 4 masks orbit for `5.0 s`, 2 cyan parryable, exact `±22 px` slash box), *CurtainDrop* (**5 lingering bells** — 3 reusable gold pogo Bronze Bells + 2 cyan Jade Chime Bells that emit shockwaves on landing and shatter into homing counter bolts!), *MarionetteFinale* (4 lane orbs → 8/10-orb ring + diagonal whips → Act II/III parabolic pendulum swoop w/ preview arc) |

- **Kill Climax**: Every Boss ends with a `0.44 s` high-contrast Xuan-white/obsidian diagonal cleave (`DrawInkBossKillFlash`), shattering seal shards, and stamping the ultimate Gold Seal (`BOSS SLAIN!` / `NO-HIT!`).
