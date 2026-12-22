#pragma once
#include <cstdint>
#include <string>
#include <vector>

#pragma pack(push, 1)
struct RawGameRectData {
    int32_t magic;              // 0x000 (0): 2096 (0x830)
    int32_t typeId;             // 0x004 (4): entity/block type -> this+168
    int32_t uid;                // 0x008 (8): unique ID -> this+0
    int32_t layer;              // 0x00C (12): draw layer -> this+448
    float   x1;                 // 0x010 (16) -> this+8
    float   y1;                 // 0x014 (20) -> this+12
    float   x2;                 // 0x018 (24) -> this+16
    float   y2;                 // 0x01C (28) -> this+20
    int32_t flipX;              // 0x020 (32) -> this+624
    int32_t flipY;              // 0x024 (36) -> this+628
    int32_t isPassable;         // 0x028 (40) -> this+316 (0 = solid in Collide(), 1 = passable)
    int32_t rotated90;          // 0x02C (44) -> this+188 (non-zero = rotated -90 deg, swaps w/h)
    float   animSpeed;          // 0x030 (48) -> this+332
    int32_t moveDirX;           // 0x034 (52) -> this+1220
    int32_t moveDirY;           // 0x038 (56) -> this+1240
    float   scale;              // 0x03C (60) -> this+312 (clamped 0.1..5.0)
    int32_t resetOnLoopX;       // 0x040 (64) -> this+1248 (non-zero: snap back to start instead of ping-pong)
    int32_t resetOnLoopY;       // 0x044 (68) -> this+1252
    int32_t isFreeSize;         // 0x048 (72) -> this+300
    int32_t i04c;               // 0x04C (76)
    int32_t triggerOnApproach;  // 0x050 (80) -> this+1324 (idle until hero within trigDistX/Y)
    int32_t trigDistX;          // 0x054 (84) -> this+1328
    int32_t trigDistY;          // 0x058 (88) -> this+1332
    int32_t hitPadX;            // 0x05C (92) -> this+88
    int32_t hitPadY;            // 0x060 (96) -> this+92
    int32_t orbitPendulumMode;  // 0x064 (100) -> this+1292 (0=full circle, non-zero=pendulum sin)
    float   orbitAmp;           // 0x068 (104) -> this+1288
    float   aimAngle;           // 0x06C (108): authored turret/laser/gun angle (radians)
    float   angle;              // 0x070 (112) -> this+196
    uint8_t pad74[132 - 116];
    int32_t parentUid;          // 0x084 (132) -> resolved to parentIdx (this+0x41c)
    uint8_t pad88[144 - 136];
    float   moveDurationX;      // 0x090 (144) -> this+1208 (seconds per leg)
    float   movePauseX;         // 0x094 (148) -> this+1216 (pause seconds between legs)
    float   moveVelX;           // 0x098 (152) -> this+1212 (px/sec)
    float   moveDurationY;      // 0x09C (156) -> this+1228 (seconds per leg)
    float   movePauseY;         // 0x0A0 (160) -> this+1236 (pause seconds between legs)
    float   moveVelY;           // 0x0A4 (164) -> this+1232 (px/sec)
    float   f0a8;               // 0x0A8 (168)
    float   orbitPhase;         // 0x0AC (172) -> this+1260 (initial orbit angle rad)
    float   f0b0;               // 0x0B0 (176)
    float   orbitSpeed;         // 0x0B4 (180) -> this+1276 (orbit angular speed)
    float   orbitRadius;        // 0x0B8 (184) -> this+1280 (orbit radius px)
    int32_t colorR;             // 0x0BC (188) -> this+0x278 (0..255 vertex tint R)
    int32_t colorG;             // 0x0C0 (192) -> this+0x27C (0..255 vertex tint G)
    int32_t colorB;             // 0x0C4 (196) -> this+0x280 (0..255 vertex tint B)
    int32_t colorA;             // 0x0C8 (200) -> this+0x284 (0..255 vertex tint A)
    float   param1;             // 0x0CC (204) -> this+0x25c (secretIdx*6 / toggle phase / etc.)
    float   param2;             // 0x0D0 (208) -> this+0x260
    float   param3;             // 0x0D4 (212) -> this+0x264
    uint8_t padd8[244 - 216];
    int32_t drawAtEndPoint;     // 0x0F4 (244) -> this+304
    uint8_t tail[284 - 248];
};
#pragma pack(pop)

static_assert(sizeof(RawGameRectData) == 284, "RawGameRectData must be 284 bytes");

struct LevelFileData {
    int levelIndex = 0;
    std::vector<RawGameRectData> rects;
    uint8_t footer[540]{};
    size_t footerSize = 540;
    bool valid = false;
};

class LevelLoader {
public:
    struct LevelMeta {
        float goldTime = 0.0f;
        float starTime3 = 15.0f;
        int totalMushrooms = 0;
        bool hasExitDoor = false;
        bool valid = false;
    };

    static bool LoadLevel(const std::string& assetsRoot, int levelIndex, LevelFileData& out);
    static bool LoadLevelFromPath(const std::string& fullPath, int levelIndexHint, LevelFileData& out);
    static bool SaveLevelToPath(const std::string& fullPath, const LevelFileData& data);
    static bool ReadLevelMeta(const std::string& assetsRoot, int levelIndex, LevelMeta& out);
};
