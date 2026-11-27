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
    CrusherRoller,  // Rotating lethal crusher roller (tid=197, 2x_w2_val_60x60_01)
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
    bool flipY = false;
    bool rotated90 = false;
    bool isFreeSize = false;
    bool drawAtEndPoint = false;
    bool spinVisual = false;
    float scale = 1.0f;
    float aimAngle = 0.0f;
    float angleRad = 0.0f;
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
    std::vector<std::string> animFrames;
    bool visible = true;
    bool collected = false;
    bool active = true;
    float crumbleTimer = -1.0f;
    float prevX1 = 0.0f, prevY1 = 0.0f;
    float renderPrevX1 = 0.0f, renderPrevY1 = 0.0f;

    // P0 interactive mechanic state
    float mechTimer = 0.0f;
    float mechPhase = 0.0f;
    bool mechOn = true;
    float respawnTimer = 0.0f;
    float patrolDir = 1.0f;
    float pendulumBaseAngle = 0.0f;
    float pendulumLength = 0.0f;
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
    bool heroOnThis = false;

    // Player-specific state (exact Mini Dash physics)
    bool onGround = false;
    int onGroundFrames = 0;
    bool onCeiling = false;
    int onCeilingFrames = 0;
    int surfaceYDir = 1;        // +1 = floor, -1 = ceiling (gameRect[0x144])
    bool onWallLeft = false;
    bool onWallRight = false;
    int onWallFrames = 0;
    int lastWallNormal = 0;
    bool facingRight = true;
    bool didDoubleJump = false;
    bool dead = false;
    float deadTimer = 0.0f;
    float landAnimTimer = 0.0f;
    float wallHitTimer = 0.0f;
    int jumpsRemaining = 2;
    float jumpHoldTimer = 0.0f;
    float inputVx = 0.0f;       // Exact gameRect[0x84]: desired run speed (not zeroed on wall hit!)
    float wallJumpVx = 0.0f;
    float jumpBufferTimer = 0.0f;
    bool inWater = false;
    bool inSand = false;
    bool isMini = false;        // World 3 red/green portal mini state (gameRect[0xd3])
    int inBubbleRectIdx = -1;   // Captured inside tid=205 bubble
    int inCannonRectIdx = -1;   // Captured inside tid=739 HeroCannon (goodturret)
    int inUfoRectIdx = -1;      // Riding inside tid=179 flying saucer (ufo_70x60)
    int iceFrames = -10;        // World 3 IceBlock slide frames (gameRect[0xd8])

    float Width() const { return x2 - x1; }
    float Height() const { return y2 - y1; }
    float CenterX() const { return (x1 + x2) * 0.5f; }
    float CenterY() const { return (y1 + y2) * 0.5f; }

    void InitFromRaw(const RawGameRectData& raw, int worldId, SpriteAtlasManager& atlases);
    void SetupSpriteAndKind(int worldId, SpriteAtlasManager& atlases);
    void UpdateCoordinates();
    void ResetMechanicState();
    void SetPosition(float nx1, float ny1);
    void SetRawPos1(float nx1, float ny1);
    void Draw(SpriteAtlasManager& atlases, float camX, float camY, float globalTime, bool debugOverlay, float alpha = 1.0f) const;
};
