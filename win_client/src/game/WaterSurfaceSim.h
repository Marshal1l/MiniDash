#pragma once
#include "game/GameRect.h"
#include "platform/win_platform.h"
#include <cstdint>
#include <vector>

class WaterSurfaceSim {
public:
    static constexpr int kMaxPools     = 16;
    static constexpr int kMinColumns   = 16;
    static constexpr int kMaxColumns   = 64;
    static constexpr int kMaxDroplets  = 96;
    static constexpr int kMaxFoamRings = 32;

    struct WaterPool {
        float x1 = 0.0f;
        float x2 = 0.0f;
        float surfaceY = 0.0f;
        float bottomY = 0.0f;
        float phase = 0.0f;
        int colCount = 0;
        float height[kMaxColumns]{};
        float vel[kMaxColumns]{};
    };

    struct WaterDroplet {
        bool active = false;
        bool plunged = false;
        float x = 0.0f;
        float y = 0.0f;
        float vx = 0.0f;
        float vy = 0.0f;
        float surfaceY = 0.0f;
        float size = 2.0f;
        float life = 0.0f;
        float maxLife = 0.6f;
    };

    struct WaterFoamRing {
        bool active = false;
        int poolIdx = -1;
        float x = 0.0f;
        float y = 0.0f;
        float radius = 3.0f;
        float maxRadius = 28.0f;
        float life = 0.0f;
        float maxLife = 0.55f;
        float intensity = 1.0f;
    };

    WaterSurfaceSim() = default;

    // Extracts and merges active visible Water rects (typeId == 22 || mech == MechType::Water)
    // into up to 16 seamless contiguous WaterPool volumes and resets wave/droplet state.
    void RebuildFromRects(const std::vector<GameRect>& rects);

    // Clears all pools, droplets, and foam rings.
    void Clear();

    // Advances coupled Hooke's-Law 1D spring-wave physics, splash droplets, and surface foam rings.
    void Step(float dt, float globalTime);

    // Injects a cosine-weighted splash velocity impulse (world px/s, +down / -up) into nearby pools
    // and optionally spawns 6..14 translucent airborne splash droplets + expanding surface foam rings.
    void SplashAt(float worldX, float worldY, float radiusWorld, float impulseVel, bool spawnDroplets = true);

    // Generates an asymmetric leading-trough / trailing-crest wake when dashing or slashing
    // just above a water surface (0 <= surfaceY - worldY <= 48px).
    // strength: normalized multiplier (recommended 0.4..2.0, default ~1.0); values > 6.0 treated as direct px/s.
    void ApplyAirWake(float worldX, float worldY, float dirX, float strength);

    // Rattles nearby water pools with a radial trough-and-crest ring wave (e.g., Boss slams / explosions).
    // strength: normalized multiplier (recommended 0.5..2.0, default ~1.0); values > 6.0 treated as direct px/s.
    void ApplyShockwave(float worldX, float worldY, float radius, float strength);

    // Draws frustum-culled dynamic wave volume strips, HDR additive luminous meniscus foam ribbons,
    // expanding surface foam rings, and tapered airborne splash droplets.
    void Draw(float camX, float camY, float viewW, float viewH,
              float globalTime, bool isCyberInk, int inkMood) const;

    // Returns the maximum absolute physical spring displacement across all active pools (in world px).
    float QueryMaxDisplacement() const;

    // Lightweight inspection helpers.
    int GetPoolCount() const { return m_poolCount; }
    bool HasPools() const { return m_poolCount > 0; }
    int GetActiveDropletCount() const;
    float QuerySurfaceYAt(float worldX, float worldY, float globalTime) const;

private:
    static float EvalAmbientRipple(const WaterPool& pool, int colIdx, float globalTime);
    static float SamplePoolDispAtX(const WaterPool& pool, float worldX, float globalTime);

    float NextRand01();
    float NextRandRange(float lo, float hi);
    void SpawnDroplet(float x, float y, float vx, float vy, float surfaceY, float size, float maxLife);
    void SpawnFoamRing(int poolIdx, float x, float y, float maxRadius, float maxLife, float intensity);

    WaterPool m_pools[kMaxPools]{};
    int m_poolCount = 0;

    WaterDroplet m_droplets[kMaxDroplets]{};
    int m_dropletCursor = 0;

    WaterFoamRing m_foamRings[kMaxFoamRings]{};
    int m_foamCursor = 0;

    uint32_t m_rngState = 0x57A7E201u;
};
