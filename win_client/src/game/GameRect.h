#pragma once
#include "engine/LevelData.h"
#include "engine/SpriteAtlas.h"
#include <string>
#include <vector>

enum class RectKind {
    Decor = 0,
    Solid,
    Hazard,
    ExitDoor,
    Collectible,
    SecretItem,
    BouncePad,
    MovingPlatform,
    CrumbleBlock,
    Portal,
    PlayerSpawn
};

enum class MechType {
    None = 0,
    Gun,            // Periodic bullet turret (w2_gun, bonus2_gun)
    HeroCannon,     // Friendly barrel cannon that captures & launches hero (tid=739, w3_goodturret)
    RocketLauncher, // Periodic rocket launcher (rocket_gun, bonus7_rocket_pod)
    Laser,          // Hero-tracking range-limited laser gun (tid=651, w3_laser_gun)
    Flamer,         // Periodic flame jet (flamer_flame)
    Bolter,         // Periodic electric arc (bolter_pod_lighting / bolter_pod)
    LavaPillar,     // Periodic active/passive lava pillar (bonus3_lavastolb)
    Fan,            // Directional wind force zone (fan_01, w3_fanblock)
    Water,          // Buoyancy + drag swim zone (tid=22)
    Sand,           // Quicksand slow + sink zone (tid=118)
    IceBlock,       // Slippery ice block (tid=679, 680, 681)
    Conveyor,       // Directional conveyor/elevator belt (tid=116)
    BreakBrick,     // Shatterable brick block (tid=15, 440, 481)
    Balloon,        // Bounce + pop + timed respawn (baloon, tid=177)
    Bubble,         // Directional float-carry (param1/param2) + pop-on-jump + respawn (tid=205)
    Trap,           // Bear trap (kapkan)
    Ufo,            // Flying saucer lift zone (tid=179 only)
    ShrinkPortal,   // World 3 red mini-portal (tid=652, min.ogg)
    GrowPortal,     // World 3 green restore-portal (tid=653, max.ogg)
    ToggleBlock,    // Bonus 3 periodic solid/empty block (tid=420)
    SwitchButton,   // Bonus 6 floor button (tid=485)
    Monster,        // Patrol / chomp enemy
    ChasingEnemy,   // Sleeping monster / UFO chaser (tid=195, 467, bonus_ufo SFX)
    CrusherRoller,  // Rotating lethal crusher roller (tid=197, 501)
    Bird,           // Reactive perched bird that startles & flies away (tid=204, bird_1_stay_01)
    FireflySwarm,   // Ambient drifting firefly/mote swarm (tid=220, param1/10 motes)
    Chainsaw,       // World 3 capsule/multi-circle blade chainsaw (tid=736)
    PendulumAxe,    // Swinging sekira pendulum blade (tid=182)
    Spikeball       // Rotating hazard orb
};

struct GameRect {
    int uid = 0;
    int typeId = 0;
    int layer = 0;

    float rawX1 = 0, rawY1 = 0, rawX2 = 0, rawY2 = 0;
    float spawnRawX1 = 0, spawnRawY1 = 0, spawnRawX2 = 0, spawnRawY2 = 0;
    float x1 = 0, y1 = 0, x2 = 0, y2 = 0;
    float spawnX1 = 0, spawnY1 = 0, spawnX2 = 0, spawnY2 = 0;
    float centerX = 0, centerY = 0;
    float vx = 0, vy = 0;

    // Exact GameRectDataGet fields
    bool isSolid = false;
    bool origSolid = false;
    bool flipX = false;
    bool origFlipX = false;
    bool flipY = false;
    bool rotated90 = false;
    bool isFreeSize = false;
    bool drawAtEndPoint = false;
    bool spinVisual = false;
    float scale = 1.0f;
    float aimAngle = 0.0f;
    float animSpeed = 10.0f;
    float rawAnimSpeed = 0.0f;  // Exact authored raw.animSpeed (may be 0 for static tid=420!)
    int hitPadX = 0;
    int hitPadY = 0;

    // Exact ProcessAnimation movement / orbit / trigger / parent fields
    int moveDirX = 1;
    int moveDirY = 1;
    int curMoveDirX = 1;
    int curMoveDirY = 1;
    bool resetOnLoopX = false;
    bool resetOnLoopY = false;
    float moveDurationX = 0.0f;
    float movePauseX = 0.0f;
    float moveVelX = 0.0f;
    float moveDurationY = 0.0f;
    float movePauseY = 0.0f;
    float moveVelY = 0.0f;
    float moveTimerX = 0.0f;
    float pauseTimerX = 0.0f;
    float moveTimerY = 0.0f;
    float pauseTimerY = 0.0f;
    float baseX1 = 0.0f;
    float baseY1 = 0.0f;

    bool triggerOnApproach = false;
    int trigDistX = 0;
    int trigDistY = 0;
    bool triggered = true;

    float orbitPhase = 0.0f;
    float orbitSpeed = 0.0f;
    float orbitRadius = 0.0f;
    float orbitTime = 0.0f;
    bool orbitPendulumMode = false;
    float orbitAmp = 0.0f;

    int parentUid = 0;
    int parentIdx = -1;
    float parentOffsetX = 0.0f;
    float parentOffsetY = 0.0f;

    // Exact multi-portal pairing (tid=654 paired consecutively in file load order)
    int portalPartnerUid = 0;
    int portalPartnerIdx = -1;

    // Exact circular hazard hitbox (saws, spikeballs, deathballs, crusher rollers)
    bool isCircularHazard = false;
    float hazardRadius = 0.0f;
    float curAimAngle = 0.0f;

    float param1 = 0.0f;
    float param2 = 0.0f;
    float param3 = 0.0f;
    int secretIndex = -1;       // 0..31 for tid=99 SecretItem

    RectKind kind = RectKind::Decor;
    MechType mech = MechType::None;
    std::string spriteName;
    std::string skinSpriteOverride;
    bool skinFitToBox = false;
    bool skinIsSpike = false;
    bool skinIsSaw = false;
    int  skinTileCols = 1;
    int  skinTileRows = 1;
    std::vector<std::string> animFrames;
    bool visible = true;
    bool collected = false;
    bool active = true;
    Color4 rectColor{ 1.0f, 1.0f, 1.0f, 1.0f }; // Exact authored RGBA (raw 0x0BC..0x0C8 -> Display::SetBlending)
    bool additiveBlend = false;                 // Exact SetupSprites 0x26c=1 -> Display::SetAddMode (tid=258 light beam)
    float crumbleTimer = -1.0f;
    float prevX1 = 0.0f, prevY1 = 0.0f;
    float renderPrevX1 = 0.0f, renderPrevY1 = 0.0f;
    float renderPrevRawX1 = 0.0f, renderPrevRawY1 = 0.0f;
    float renderPrevRawX2 = 0.0f, renderPrevRawY2 = 0.0f;
    float renderPrevAimAngle = 0.0f;
    float renderPrevMechTimer = 0.0f;

    // P0 interactive mechanic state
    float mechTimer = 0.0f;
    float mechPhase = 0.0f;
    bool mechOn = true;
    float respawnTimer = 0.0f;
    float patrolDir = 1.0f;
    float pendulumBaseAngle = 0.0f;
    float pendulumLength = 0.0f;
    float pendulumPivotX = 0.0f;
    float pendulumPivotY = 0.0f;
    bool buttonPressed = false;
    bool trapTriggered = false;
    bool trapKillChecked = false;
    float trapTriggerTimer = 0.0f;
    float trapAnimFrame = 0.0f;
    int ufoState = 0;           // 0=open waiting, 1=carrying hero, 2=dismounted fading
    float ufoAnimFrame = 0.0f;
    bool doorTriggered = false;
    float doorAnimFrame = 0.0f;
    bool chasingAwake = false;
    bool chasingBiting = false;
    float cannonCooldown = 0.0f;
    float cannonHoldTimer = 0.0f;
    float laserCharge = 0.0f;
    bool brickBreaking = false;
    float brickBreakTimer = 0.0f;
    float portalCooldown = 0.0f;
    int fallenTouchFrames = 0;
    int birdState = 0;          // 0=perched, 1=flying away (tid=204)
    float birdAnimFrame = 0.0f;

    // Player-specific state (exact Mini Dash 360Hz substep physics & animation state)
    bool onGround = false;
    int onGroundSubsteps = 0;     // NDK [0x110] (+6 >= 0): 6 substeps (16.7ms)
    bool onCeiling = false;
    int onCeilingSubsteps = 0;    // NDK [0x10c] (+6 >= 0): 6 substeps (16.7ms)
    int surfaceYDir = 1;          // +1 = floor, -1 = ceiling (NDK [0x144])
    bool onWallLeft = false;
    bool onWallRight = false;
    int onWallJumpSubsteps = 0;   // NDK [0x114] (+13 >= 0): 13 substeps (36ms) wall-jump grace
    int onWallSlideSubsteps = 0;  // NDK [0x118] (+6 >= 0, -2/substep): 3 substeps (8.3ms) wall-slide/anim
    int coyoteSubsteps = 0;       // NDK [0xb0] (+60 >= 0): 60 substeps (167ms) floor/wall/ceiling coyote
    bool surfaceJumpUsed = false; // NDK [0x411]: prevents consuming coyote twice before touching surface
    int lastWallNormal = 0;
    bool facingRight = true;
    bool inputActive = false;     // NDK [0x98]: true while Left or Right is actively held
    bool didDoubleJump = false;
    bool dead = false;
    float deadTimer = 0.0f;
    int jumpsRemaining = 1;       // NDK [0x80]: 1 after surface touch, 2 in quicksand, <=0 after double jump
    float jumpHoldTimer = 0.0f;   // NDK [0x9c]: player-held jump boost (0.20s, cancelled on release)
    float forcedJumpTimer = 0.0f; // NDK [0x3fc]: un-cancellable bounce boost (Balloon 0.20s, BouncePad 0.12s)
    float inputVx = 0.0f;         // NDK [0x84]: desired run speed (±90/frame -> ±350, not zeroed on wall hit!)
    float wallJumpVx = 0.0f;      // NDK [0x8c]: wall-jump horizontal kick (*0.97/substep, zero < 100)
    float jumpBufferTimer = 0.0f;
    bool inWater = false;
    int waterSubsteps = 0;        // NDK [0x154]: 15 substeps (42ms) on water overlap
    bool inSand = false;
    int sandSubsteps = 0;         // NDK [0x164]: 15 substeps (42ms) on quicksand overlap
    bool isMini = false;          // World 3 red/green portal mini state (NDK [0xd3], synced as sizeState < 0)
    int sizeState = 0;            // -1=Mini, 0=Normal, +1=Giant (green GrowPortal steps up, purple ShrinkPortal steps down)
    int inBubbleRectIdx = -1;     // Captured inside tid=205 bubble
    int inCannonRectIdx = -1;     // Captured inside tid=739 HeroCannon (goodturret)
    int cannonFlightRectIdx = -1; // Ballistic zero-G flight after HeroCannon launch (0.90s, NDK hero[0x74])
    int inUfoRectIdx = -1;        // Riding inside tid=179 flying saucer (ufo_70x60)
    int iceSubsteps = 0;          // NDK [0xd8] (+9 >= 0, set to 1 -> 10 substeps = 28ms)

    // Exact NDK Hero Animation State Machine (LoadCharacter(0) / ProcessCharacter / Draw)
    int heroAnimId = 0;           // 0=breath, 1=veryslow, 2=normal, 3=fast, 4=wall_rest, 5=shlepok,
                                  // 7=wall_left, 8=wall_left_shlepok, 10=salto(idle), 11=stay_bigeyes,
                                  // 12=stay_std, 20=door_exit, 26=bubble_fly, 27=fly, 28=gofly
    float heroAnimFrame = 0.0f;
    int heroFlyVariant = 0;       // 0..4 (hero_fly, hero_fly2..hero_fly5)
    float saltoRemaining = 0.0f;  // Double-jump 360-deg flip remaining radians (2*PI -> 0 at 23 rad/s)
    float saltoSpinDir = 1.0f;    // +1 CW (moving right), -1 CCW (moving left)
    float lastAirAngleDeg = 0.0f; // Cached velocity angle to avoid atan2(0,0) jitter at apex

    // Exact NDK Death Animation, Special Characters (0..6), & Powerups (Shield / SlowMo / Magnet)
    int deathKind = 0;            // 0=None, 1=Normal, 2=Electric(bolt), 3=Fire, 4=Fall
    float deathAnimFrame = 0.0f;
    int characterId = 0;          // 0=MiniDash, 1=Demon, 2=Jario, 3=Slicker, 4=Superstar, 5=Stickman, 6=Zombie
    float dashVx = 0.0f;          // Demon horizontal dash (NDK [0x90])
    float dashVy = 0.0f;          // Slicker upward burst / Superstar dive (NDK [0x94])
    float specialCooldown = 0.0f; // Remaining cooldown (NDK [0x444])
    float specialMaxCooldown = 2.0f;
    float jarioFloatTimer = 0.0f; // Jario air hover while holding Jump (NDK [0x124])
    bool teleporting = false;     // Stickman short-distance teleport (NDK [0x44c])
    float teleportTargetX = 0.0f;
    float gravityDir = 1.0f;      // +1 normal, -1 inverted (Zombie Boy gravity flip!)
    bool hasShield = false;       // Shield powerup (NDK [0x45c])
    float invulnTimer = 0.0f;     // Post-shield 2.0s invulnerability (NDK [0x460])
    float footstepTimer = 0.0f;   // Running footstep timer (NDK 0.27s)
    float mushroomHappyTimer = 0.0f; // Mushroom pickup joy animation window
    float dashTrailTimer = 0.0f;

    float Width() const { return x2 - x1; }
    float Height() const { return y2 - y1; }
    float CenterX() const { return (x1 + x2) * 0.5f; }
    float CenterY() const { return (y1 + y2) * 0.5f; }

    void InitFromRaw(const RawGameRectData& raw, int worldId, SpriteAtlasManager& atlases);
    void SetupSpriteAndKind(int worldId, SpriteAtlasManager& atlases);
    void ClearThemeSkin();
    void ApplyThemeSkin(int themeIdx, SpriteAtlasManager& atlases);
    void ApplyCustomBoxFitIfNeeded(SpriteAtlasManager& atlases);
    void UpdateCoordinates();
    void ResetMechanicState();
    void SetPosition(float nx1, float ny1);
    void SetRawPos1(float nx1, float ny1);
    void Draw(SpriteAtlasManager& atlases, float camX, float camY, float globalTime, bool debugOverlay, float alpha = 1.0f, bool inkWashMode = false) const;
};
