#include "game/WaterSurfaceSim.h"
#include <algorithm>
#include <cmath>

namespace {

constexpr float kPi              = 3.14159265f;
constexpr float kTension         = 195.0f;
constexpr float kDamping         = 3.8f;
constexpr float kSpread          = 0.24f;
constexpr int   kSpreadPasses    = 4;
constexpr float kVelCoupling     = 14.5f;
constexpr float kMaxDisp         = 14.0f;
constexpr float kMaxVel          = 420.0f;
constexpr float kMaxStepDt       = 0.05f;
constexpr float kMaxSubDt        = 1.0f / 120.0f;
constexpr float kRefDt           = 1.0f / 60.0f;
constexpr float kDropletGravity  = 560.0f;
constexpr float kDropletAirDrag  = 0.85f;
constexpr float kSplashVertRange = 52.0f;
constexpr float kWakeMaxAbove    = 48.0f;
constexpr float kWakeRadius      = 46.0f;
constexpr float kStripDepth      = 14.0f;

struct RawWaterRect {
    float x1 = 0.0f;
    float y1 = 0.0f;
    float x2 = 0.0f;
    float y2 = 0.0f;
    bool submerged = false;
};

struct WaterPalette {
    Color4 bodyTop;
    Color4 bodyBot;
    Color4 subSurfaceLine;
    Color4 crestCore;
    Color4 crestGlow;
    Color4 foamCol;
    Color4 dropletCore;
    Color4 dropletGlow;
};

float ClampF(float v, float lo, float hi) {
    return std::max(lo, std::min(hi, v));
}

Color4 ScaleAlpha(const Color4& c, float alphaMul) {
    return { c.r, c.g, c.b, ClampF(c.a * alphaMul, 0.0f, 1.0f) };
}

Color4 LerpColor(const Color4& a, const Color4& b, float t) {
    const float u = ClampF(t, 0.0f, 1.0f);
    return {
        a.r + (b.r - a.r) * u,
        a.g + (b.g - a.g) * u,
        a.b + (b.b - a.b) * u,
        a.a + (b.a - a.a) * u
    };
}

WaterPalette SelectWaterPalette(bool isCyberInk, int inkMood) {
    if (!isCyberInk) {
        // Classic MiniDash: vibrant crystal turquoise water (e.g., Aqua Citadel)
        return {
            { 0.16f, 0.76f, 0.88f, 0.56f }, // bodyTop
            { 0.06f, 0.36f, 0.56f, 0.04f }, // bodyBot
            { 0.04f, 0.24f, 0.38f, 0.34f }, // subSurfaceLine
            { 0.72f, 0.98f, 1.00f, 0.86f }, // crestCore
            { 0.22f, 0.86f, 1.00f, 0.44f }, // crestGlow
            { 0.82f, 0.99f, 1.00f, 0.68f }, // foamCol
            { 0.82f, 0.99f, 1.00f, 0.92f }, // dropletCore
            { 0.26f, 0.88f, 1.00f, 0.42f }  // dropletGlow
        };
    }

    switch (inkMood) {
        case 10: // BambooMist — misty celadon-emerald pond & crisp mint foam
            return {
                { 0.18f, 0.56f, 0.48f, 0.54f },
                { 0.08f, 0.28f, 0.26f, 0.04f },
                { 0.06f, 0.20f, 0.18f, 0.42f },
                { 0.78f, 0.98f, 0.90f, 0.76f },
                { 0.24f, 0.82f, 0.64f, 0.36f },
                { 0.84f, 0.98f, 0.92f, 0.60f },
                { 0.84f, 0.98f, 0.92f, 0.88f },
                { 0.26f, 0.86f, 0.68f, 0.36f }
            };
        case 11: // SunkenShrine — deep bioluminescent aqua-cyan ruins
            return {
                { 0.10f, 0.68f, 0.80f, 0.58f },
                { 0.03f, 0.26f, 0.38f, 0.05f },
                { 0.02f, 0.16f, 0.24f, 0.46f },
                { 0.62f, 0.99f, 1.00f, 0.88f },
                { 0.14f, 0.92f, 1.00f, 0.52f },
                { 0.68f, 0.99f, 1.00f, 0.74f },
                { 0.72f, 1.00f, 1.00f, 0.94f },
                { 0.16f, 0.94f, 1.00f, 0.50f }
            };
        case 12: // VolcanicForge — obsidian quench pool lit by ember-gold reflections
            return {
                { 0.52f, 0.24f, 0.16f, 0.58f },
                { 0.20f, 0.08f, 0.06f, 0.05f },
                { 0.12f, 0.04f, 0.04f, 0.48f },
                { 1.00f, 0.74f, 0.36f, 0.86f },
                { 1.00f, 0.40f, 0.12f, 0.48f },
                { 1.00f, 0.68f, 0.32f, 0.70f },
                { 1.00f, 0.80f, 0.42f, 0.92f },
                { 1.00f, 0.42f, 0.14f, 0.48f }
            };
        case 13: // AstralObservatory — starlit indigo mirror pool with gilded crest
            return {
                { 0.24f, 0.32f, 0.68f, 0.58f },
                { 0.09f, 0.11f, 0.30f, 0.05f },
                { 0.06f, 0.06f, 0.20f, 0.48f },
                { 0.98f, 0.90f, 0.62f, 0.84f },
                { 0.46f, 0.66f, 1.00f, 0.48f },
                { 0.96f, 0.88f, 0.58f, 0.68f },
                { 0.98f, 0.94f, 0.72f, 0.92f },
                { 0.52f, 0.72f, 1.00f, 0.46f }
            };
        case 6: // JadeGorge — luminous imperial jade waters
            return {
                { 0.14f, 0.62f, 0.54f, 0.58f },
                { 0.04f, 0.24f, 0.24f, 0.05f },
                { 0.03f, 0.15f, 0.16f, 0.46f },
                { 0.68f, 1.00f, 0.88f, 0.86f },
                { 0.18f, 0.94f, 0.74f, 0.48f },
                { 0.74f, 1.00f, 0.90f, 0.70f },
                { 0.76f, 1.00f, 0.92f, 0.92f },
                { 0.20f, 0.96f, 0.76f, 0.46f }
            };
        case 2: // Night — cyber-noir indigo water with electric-cyan meniscus
            return {
                { 0.14f, 0.42f, 0.64f, 0.58f },
                { 0.04f, 0.14f, 0.28f, 0.05f },
                { 0.03f, 0.09f, 0.18f, 0.48f },
                { 0.64f, 0.96f, 1.00f, 0.86f },
                { 0.14f, 0.84f, 1.00f, 0.50f },
                { 0.72f, 0.96f, 1.00f, 0.70f },
                { 0.76f, 0.98f, 1.00f, 0.92f },
                { 0.18f, 0.88f, 1.00f, 0.48f }
            };
        case 3: // BloodMoon — dark crimson-ink pond with vermilion rim glow
            return {
                { 0.42f, 0.14f, 0.22f, 0.58f },
                { 0.14f, 0.04f, 0.09f, 0.05f },
                { 0.09f, 0.03f, 0.05f, 0.50f },
                { 1.00f, 0.62f, 0.68f, 0.84f },
                { 0.96f, 0.22f, 0.34f, 0.48f },
                { 1.00f, 0.66f, 0.70f, 0.68f },
                { 1.00f, 0.70f, 0.74f, 0.92f },
                { 0.96f, 0.26f, 0.38f, 0.46f }
            };
        case 9: // NeonViolet — twilight amethyst pond with orchid-neon sheen
            return {
                { 0.34f, 0.22f, 0.58f, 0.58f },
                { 0.12f, 0.07f, 0.26f, 0.05f },
                { 0.08f, 0.04f, 0.18f, 0.48f },
                { 0.94f, 0.76f, 1.00f, 0.86f },
                { 0.82f, 0.38f, 1.00f, 0.48f },
                { 0.92f, 0.78f, 1.00f, 0.70f },
                { 0.94f, 0.82f, 1.00f, 0.92f },
                { 0.84f, 0.42f, 1.00f, 0.46f }
            };
        case 1: // Dusk — warm plum-amber reflecting pool
            return {
                { 0.44f, 0.26f, 0.36f, 0.56f },
                { 0.16f, 0.09f, 0.18f, 0.05f },
                { 0.10f, 0.06f, 0.12f, 0.46f },
                { 1.00f, 0.78f, 0.66f, 0.84f },
                { 0.98f, 0.36f, 0.54f, 0.46f },
                { 1.00f, 0.80f, 0.70f, 0.68f },
                { 1.00f, 0.82f, 0.72f, 0.92f },
                { 0.98f, 0.40f, 0.56f, 0.44f }
            };
        case 7: // Glacier / Frost — crystalline glacial spring
            return {
                { 0.24f, 0.68f, 0.86f, 0.52f },
                { 0.10f, 0.34f, 0.52f, 0.04f },
                { 0.08f, 0.24f, 0.38f, 0.36f },
                { 0.84f, 0.98f, 1.00f, 0.80f },
                { 0.26f, 0.84f, 1.00f, 0.38f },
                { 0.86f, 0.99f, 1.00f, 0.64f },
                { 0.86f, 0.99f, 1.00f, 0.90f },
                { 0.30f, 0.86f, 1.00f, 0.38f }
            };
        case 5: // Sakura — celadon blossom creek reflecting rose highlights
            return {
                { 0.26f, 0.54f, 0.58f, 0.50f },
                { 0.12f, 0.26f, 0.32f, 0.04f },
                { 0.10f, 0.18f, 0.22f, 0.36f },
                { 0.98f, 0.88f, 0.90f, 0.74f },
                { 0.94f, 0.52f, 0.64f, 0.34f },
                { 0.98f, 0.90f, 0.92f, 0.58f },
                { 0.98f, 0.90f, 0.92f, 0.86f },
                { 0.94f, 0.56f, 0.66f, 0.34f }
            };
        case 4: // SkyPalace
        case 8: // GoldenCourtyard — sunlit jade-gold reflecting basin
            return {
                { 0.22f, 0.56f, 0.56f, 0.50f },
                { 0.10f, 0.28f, 0.30f, 0.04f },
                { 0.08f, 0.20f, 0.22f, 0.36f },
                { 1.00f, 0.95f, 0.78f, 0.76f },
                { 0.92f, 0.76f, 0.32f, 0.36f },
                { 1.00f, 0.94f, 0.80f, 0.60f },
                { 1.00f, 0.96f, 0.82f, 0.88f },
                { 0.94f, 0.78f, 0.34f, 0.36f }
            };
        default: // Dawn (0) & fallback Song celadon-teal ink wash
            return {
                { 0.20f, 0.56f, 0.54f, 0.52f },
                { 0.08f, 0.26f, 0.28f, 0.04f },
                { 0.06f, 0.18f, 0.20f, 0.38f },
                { 0.84f, 0.98f, 0.94f, 0.76f },
                { 0.20f, 0.82f, 0.86f, 0.36f },
                { 0.86f, 0.98f, 0.95f, 0.60f },
                { 0.86f, 0.98f, 0.95f, 0.88f },
                { 0.24f, 0.84f, 0.88f, 0.36f }
            };
    }
}

void DrawTaperedDrop(float sx, float sy, float vx, float vy, float size,
                     const Color4& headCol, const Color4& tailCol, float stretchMul) {
    const float speed = std::hypot(vx, vy);
    float dirX = 0.0f;
    float dirY = 1.0f;
    if (speed > 4.0f) {
        dirX = vx / speed;
        dirY = vy / speed;
    }
    const float perpX = -dirY;
    const float perpY =  dirX;

    const float stretch = ClampF(speed / 150.0f, 0.0f, 2.2f) * stretchMul;
    const float headLen = size * (0.95f + 0.35f * stretch);
    const float tailLen = size * (1.25f + 1.15f * stretch);
    const float halfW   = size * 0.62f;

    const Color4 midCol = LerpColor(headCol, tailCol, 0.35f);

    WinPlatform::DrawPolyQuad(
        sx + dirX * headLen,  sy + dirY * headLen,  headCol,
        sx + perpX * halfW,   sy + perpY * halfW,   midCol,
        sx - dirX * tailLen,  sy - dirY * tailLen,  tailCol,
        sx - perpX * halfW,   sy - perpY * halfW,   midCol
    );
}

} // namespace

void WaterSurfaceSim::Clear() {
    m_poolCount = 0;
    m_dropletCursor = 0;
    m_foamCursor = 0;
    for (int i = 0; i < kMaxDroplets; ++i) {
        m_droplets[i] = WaterDroplet{};
    }
    for (int i = 0; i < kMaxFoamRings; ++i) {
        m_foamRings[i] = WaterFoamRing{};
    }
}

void WaterSurfaceSim::RebuildFromRects(const std::vector<GameRect>& rects) {
    Clear();

    // Collect all active visible water rects across the level.
    std::vector<RawWaterRect> raw;
    raw.reserve(32);
    for (const auto& r : rects) {
        if (!r.active || !r.visible || r.rectColor.a <= 0.05f) continue;
        if (r.typeId != 22 && r.mech != MechType::Water) continue;
        const float rx1 = r.x1;
        const float ry1 = r.y1;
        const float rx2 = r.x2;
        const float ry2 = r.y2 + std::max(0.0f, r.param1);
        if (rx2 <= rx1 + 1.0f || ry2 <= ry1 + 1.0f) continue;
        raw.push_back({ rx1, ry1, rx2, ry2, r.param2 > 100.0f });
    }
    if (raw.empty()) return;

    // Sort strictly by y1 then x1 (strict weak ordering).
    std::sort(raw.begin(), raw.end(), [](const RawWaterRect& a, const RawWaterRect& b) {
        if (a.y1 != b.y1) return a.y1 < b.y1;
        if (a.submerged != b.submerged) return !a.submerged && b.submerged;
        return a.x1 < b.x1;
    });

    // Pass 1: group tiles on the same surface band (<= 2.5px) and merge horizontally contiguous spans.
    std::vector<RawWaterRect> hMerged;
    hMerged.reserve(raw.size());
    size_t idx = 0;
    while (idx < raw.size()) {
        size_t bandEnd = idx + 1;
        const float bandY = raw[idx].y1;
        while (bandEnd < raw.size() && (raw[bandEnd].y1 - bandY) <= 2.5f) {
            ++bandEnd;
        }
        std::sort(raw.begin() + static_cast<ptrdiff_t>(idx),
                  raw.begin() + static_cast<ptrdiff_t>(bandEnd),
                  [](const RawWaterRect& a, const RawWaterRect& b) {
                      if (a.submerged != b.submerged) return !a.submerged && b.submerged;
                      if (a.x1 != b.x1) return a.x1 < b.x1;
                      return a.y1 < b.y1;
                  });
        RawWaterRect cur = raw[idx];
        for (size_t k = idx + 1; k < bandEnd; ++k) {
            if (raw[k].submerged == cur.submerged && raw[k].x1 <= cur.x2 + 2.5f) {
                cur.x2 = std::max(cur.x2, raw[k].x2);
                cur.y1 = std::min(cur.y1, raw[k].y1);
                cur.y2 = std::max(cur.y2, raw[k].y2);
            } else {
                hMerged.push_back(cur);
                cur = raw[k];
            }
        }
        hMerged.push_back(cur);
        idx = bandEnd;
    }

    // Pass 2: merge vertically stacked multi-row Water pools (e.g., 6x3 WaterGrid) into ONE seamless volume.
    std::sort(hMerged.begin(), hMerged.end(), [](const RawWaterRect& a, const RawWaterRect& b) {
        if (a.y1 != b.y1) return a.y1 < b.y1;
        if (a.submerged != b.submerged) return !a.submerged && b.submerged;
        return a.x1 < b.x1;
    });

    std::vector<uint8_t> used(hMerged.size(), 0);
    std::vector<RawWaterRect> mergedPools;
    mergedPools.reserve(hMerged.size());

    for (size_t i = 0; i < hMerged.size(); ++i) {
        if (used[i] || hMerged[i].submerged) continue;
        RawWaterRect cur = hMerged[i];
        used[i] = 1;

        bool grew = true;
        while (grew) {
            grew = false;
            for (size_t j = i + 1; j < hMerged.size(); ++j) {
                if (used[j]) continue;
                const RawWaterRect& cand = hMerged[j];
                const bool exactCols = (std::fabs(cand.x1 - cur.x1) <= 4.0f &&
                                        std::fabs(cand.x2 - cur.x2) <= 4.0f);
                const bool nestedBelow = (cand.x1 >= cur.x1 - 4.0f &&
                                          cand.x2 <= cur.x2 + 4.0f);
                if ((exactCols || nestedBelow) &&
                    cand.y1 <= cur.y2 + 2.5f && cand.y1 >= cur.y1 - 2.5f) {
                    cur.y2 = std::max(cur.y2, cand.y2);
                    if (exactCols) {
                        cur.x1 = std::min(cur.x1, cand.x1);
                        cur.x2 = std::max(cur.x2, cand.x2);
                    }
                    used[j] = 1;
                    grew = true;
                }
            }
        }

        if ((cur.x2 - cur.x1) >= 8.0f && (cur.y2 - cur.y1) >= 4.0f) {
            mergedPools.push_back(cur);
        }
    }

    // If a massive level has > kMaxPools distinct volumes, keep the largest pools by surface width * depth.
    if (mergedPools.size() > static_cast<size_t>(kMaxPools)) {
        std::sort(mergedPools.begin(), mergedPools.end(), [](const RawWaterRect& a, const RawWaterRect& b) {
            const float areaA = (a.x2 - a.x1) * (a.y2 - a.y1);
            const float areaB = (b.x2 - b.x1) * (b.y2 - b.y1);
            return areaA > areaB;
        });
        mergedPools.resize(static_cast<size_t>(kMaxPools));
    }

    m_poolCount = static_cast<int>(mergedPools.size());
    for (int i = 0; i < m_poolCount; ++i) {
        const RawWaterRect& src = mergedPools[static_cast<size_t>(i)];
        WaterPool& dst = m_pools[i];
        dst = WaterPool{};
        dst.x1 = src.x1;
        dst.x2 = src.x2;
        dst.surfaceY = src.y1;
        dst.bottomY = src.y2;
        dst.phase = src.x1 * 0.017f + src.y1 * 0.011f + static_cast<float>(i) * 1.37f;

        const int rawCols = static_cast<int>((dst.x2 - dst.x1) / 6.0f) + 1;
        dst.colCount = std::max(kMinColumns, std::min(kMaxColumns, rawCols));
    }
}

void WaterSurfaceSim::Step(float dt, float globalTime) {
    (void)globalTime;
    if (dt <= 0.0f) return;
    const float clampedDt = std::min(dt, kMaxStepDt);

    // 1. Sub-stepped Hooke's-Law coupled spring-wave integration (framerate-invariant & unconditionally stable)
    if (m_poolCount > 0) {
        const int subSteps = std::max(1, std::min(8, static_cast<int>(std::ceil(clampedDt / kMaxSubDt))));
        const float subDt = clampedDt / static_cast<float>(subSteps);
        const float spreadStep = std::min(kSpread, kSpread * (subDt / kRefDt));

        float leftDeltas[kMaxColumns]{};
        float rightDeltas[kMaxColumns]{};

        for (int s = 0; s < subSteps; ++s) {
            for (int pIdx = 0; pIdx < m_poolCount; ++pIdx) {
                WaterPool& pool = m_pools[pIdx];
                const int n = pool.colCount;
                if (n < 3) continue;

                // Semi-implicit Euler restoring spring + viscous damping on interior columns
                for (int i = 1; i < n - 1; ++i) {
                    const float accel = -kTension * pool.height[i] - kDamping * pool.vel[i];
                    pool.vel[i] = ClampF(pool.vel[i] + accel * subDt, -kMaxVel, kMaxVel);
                    pool.height[i] = ClampF(pool.height[i] + pool.vel[i] * subDt, -kMaxDisp, kMaxDisp);
                }

                // Pinned bank walls keep meniscus anchored cleanly to solid embankments
                pool.height[0] = 0.0f;
                pool.vel[0] = 0.0f;
                pool.height[n - 1] = 0.0f;
                pool.vel[n - 1] = 0.0f;

                // 4 neighbor wave propagation passes (volume-conserving discrete 1D Laplacian)
                for (int pass = 0; pass < kSpreadPasses; ++pass) {
                    for (int i = 0; i < n; ++i) {
                        if (i > 0) {
                            leftDeltas[i] = spreadStep * (pool.height[i] - pool.height[i - 1]);
                            pool.vel[i - 1] += leftDeltas[i] * kVelCoupling;
                        } else {
                            leftDeltas[i] = 0.0f;
                        }
                        if (i < n - 1) {
                            rightDeltas[i] = spreadStep * (pool.height[i] - pool.height[i + 1]);
                            pool.vel[i + 1] += rightDeltas[i] * kVelCoupling;
                        } else {
                            rightDeltas[i] = 0.0f;
                        }
                    }

                    for (int i = 0; i < n; ++i) {
                        if (i > 0) {
                            pool.height[i - 1] += leftDeltas[i];
                        }
                        if (i < n - 1) {
                            pool.height[i + 1] += rightDeltas[i];
                        }
                    }

                    // Keep edges pinned & enforce safe displacement/velocity envelope
                    pool.height[0] = 0.0f;
                    pool.vel[0] = 0.0f;
                    pool.height[n - 1] = 0.0f;
                    pool.vel[n - 1] = 0.0f;
                }

                for (int i = 1; i < n - 1; ++i) {
                    pool.height[i] = ClampF(pool.height[i], -kMaxDisp, kMaxDisp);
                    pool.vel[i] = ClampF(pool.vel[i], -kMaxVel, kMaxVel);
                }
            }
        }
    }

    // 2. Update airborne water splash droplets (parabolic gravity arc + smooth fade on pool re-entry)
    const float dragMul = std::max(0.0f, 1.0f - kDropletAirDrag * clampedDt);
    for (int i = 0; i < kMaxDroplets; ++i) {
        WaterDroplet& d = m_droplets[i];
        if (!d.active) continue;

        d.vy += kDropletGravity * clampedDt;
        d.vx *= dragMul;
        d.x += d.vx * clampedDt;
        d.y += d.vy * clampedDt;
        d.life -= clampedDt;

        // Falling back into the water surface: fade rapidly and trigger a subtle secondary plink ripple
        if (d.vy > 0.0f && d.y >= d.surfaceY - 1.0f) {
            if (!d.plunged) {
                d.plunged = true;
                if (d.size >= 2.0f) {
                    for (int pIdx = 0; pIdx < m_poolCount; ++pIdx) {
                        WaterPool& pool = m_pools[pIdx];
                        if (d.x >= pool.x1 + 2.0f && d.x <= pool.x2 - 2.0f &&
                            std::fabs(d.surfaceY - pool.surfaceY) <= 10.0f) {
                            const float u = (d.x - pool.x1) / std::max(1.0f, pool.x2 - pool.x1);
                            const int col = std::max(1, std::min(pool.colCount - 2,
                                static_cast<int>(std::round(u * static_cast<float>(pool.colCount - 1)))));
                            pool.vel[col] = ClampF(pool.vel[col] + 18.0f, -kMaxVel, kMaxVel);
                            SpawnFoamRing(pIdx, d.x, pool.surfaceY, 11.0f + d.size * 2.0f, 0.30f, 0.45f);
                            break;
                        }
                    }
                }
            }
            d.y = d.surfaceY - 0.5f;
            d.life = std::min(d.life, 0.055f);
        }

        if (d.life <= 0.0f) {
            d.active = false;
        }
    }

    // 3. Update expanding horizontal surface foam rings
    for (int i = 0; i < kMaxFoamRings; ++i) {
        WaterFoamRing& r = m_foamRings[i];
        if (!r.active) continue;

        r.life -= clampedDt;
        if (r.life <= 0.0f) {
            r.active = false;
            continue;
        }
        const float progress = 1.0f - (r.life / std::max(0.01f, r.maxLife));
        const float easeOut = 1.0f - (1.0f - progress) * (1.0f - progress);
        r.radius = 2.5f + (r.maxRadius - 2.5f) * easeOut;
    }
}

void WaterSurfaceSim::SplashAt(float worldX, float worldY, float radiusWorld,
                               float impulseVel, bool spawnDroplets) {
    if (m_poolCount <= 0) return;

    const float rad = ClampF(radiusWorld, 8.0f, 180.0f);
    const float clampedImpulse = ClampF(impulseVel, -360.0f, 360.0f);
    if (std::fabs(clampedImpulse) < 0.01f) return;

    for (int pIdx = 0; pIdx < m_poolCount; ++pIdx) {
        WaterPool& pool = m_pools[pIdx];
        if (pool.colCount < 3) continue;
        if (std::fabs(worldY - pool.surfaceY) >= kSplashVertRange) continue;
        if (worldX < pool.x1 - rad || worldX > pool.x2 + rad) continue;

        const float spanW = std::max(1.0f, pool.x2 - pool.x1);
        const float invStep = 1.0f / static_cast<float>(pool.colCount - 1);

        bool hitAny = false;
        int nearestCol = 1;
        float nearestDist = 1e9f;

        for (int i = 1; i < pool.colCount - 1; ++i) {
            const float colX = pool.x1 + static_cast<float>(i) * invStep * spanW;
            const float dist = std::fabs(colX - worldX);
            if (dist < nearestDist) {
                nearestDist = dist;
                nearestCol = i;
            }
            if (dist < rad) {
                const float w = 0.5f * (1.0f + std::cos(kPi * (dist / rad)));
                const float dv = clampedImpulse * w;
                pool.vel[i] = ClampF(pool.vel[i] + dv, -kMaxVel, kMaxVel);
                // Small immediate meniscus dimple ensures zero-frame visual response & immediate energy
                const float dh = ClampF(dv * 0.006f, -2.5f, 2.5f);
                pool.height[i] = ClampF(pool.height[i] + dh, -kMaxDisp, kMaxDisp);
                hitAny = true;
            }
        }

        if (!hitAny && worldX >= pool.x1 && worldX <= pool.x2) {
            pool.vel[nearestCol] = ClampF(pool.vel[nearestCol] + clampedImpulse * 0.75f, -kMaxVel, kMaxVel);
            pool.height[nearestCol] = ClampF(pool.height[nearestCol] + ClampF(clampedImpulse * 0.0045f, -2.0f, 2.0f),
                                             -kMaxDisp, kMaxDisp);
            hitAny = true;
        }

        if (!hitAny) continue;

        const float splashX = ClampF(worldX, pool.x1 + 4.0f, pool.x2 - 4.0f);
        const float speedNorm = ClampF(std::fabs(clampedImpulse) / 260.0f, 0.0f, 1.0f);

        // Expanding surface foam rings (primary + tighter inner harmonic ring on big splashes)
        SpawnFoamRing(pIdx, splashX, pool.surfaceY,
                      ClampF(rad * 1.15f, 18.0f, 52.0f),
                      0.48f + 0.18f * speedNorm,
                      0.72f + 0.28f * speedNorm);
        if (speedNorm > 0.35f) {
            SpawnFoamRing(pIdx, splashX, pool.surfaceY,
                          ClampF(rad * 0.65f, 12.0f, 30.0f),
                          0.34f + 0.10f * speedNorm,
                          0.58f + 0.24f * speedNorm);
        }

        if (spawnDroplets) {
            // Spawn 6..14 translucent water splash droplets proportional to |impulseVel|
            const int count = 6 + static_cast<int>(std::round(speedNorm * 8.0f));
            for (int k = 0; k < count; ++k) {
                const float fan = (count > 1)
                    ? (static_cast<float>(k) / static_cast<float>(count - 1) - 0.5f) * 2.0f
                    : 0.0f;
                const float jitterX = NextRandRange(-rad * 0.28f, rad * 0.28f);
                const float dx = ClampF(splashX + fan * rad * 0.32f + jitterX,
                                        pool.x1 + 3.0f, pool.x2 - 3.0f);
                const float vx = fan * NextRandRange(48.0f, 96.0f) * (0.65f + 0.55f * speedNorm)
                               + NextRandRange(-18.0f, 18.0f);
                const float upBase = NextRandRange(92.0f, 215.0f) * (0.55f + 0.58f * speedNorm);
                const float vy = -upBase * (1.0f - 0.24f * std::fabs(fan));
                const float sz = NextRandRange(1.45f, 2.95f) * (0.85f + 0.25f * speedNorm);
                const float life = NextRandRange(0.38f, 0.72f);
                SpawnDroplet(dx, pool.surfaceY - 1.5f, vx, vy, pool.surfaceY, sz, life);
            }
        }
    }
}

void WaterSurfaceSim::ApplyAirWake(float worldX, float worldY, float dirX, float strength) {
    if (m_poolCount <= 0 || strength <= 0.001f) return;

    const float dir = (dirX < 0.0f) ? -1.0f : 1.0f;
    const float baseVel = (strength > 6.0f)
        ? ClampF(strength, 0.0f, 260.0f)
        : ClampF(strength, 0.0f, 3.0f) * 115.0f;

    for (int pIdx = 0; pIdx < m_poolCount; ++pIdx) {
        WaterPool& pool = m_pools[pIdx];
        if (pool.colCount < 3) continue;

        const float above = pool.surfaceY - worldY;
        if (above < -4.0f || above > kWakeMaxAbove) continue;
        if (worldX < pool.x1 - kWakeRadius || worldX > pool.x2 + kWakeRadius) continue;

        const float heightRatio = 1.0f - ClampF(above, 0.0f, kWakeMaxAbove) / kWakeMaxAbove;
        const float effVel = baseVel * (0.35f + 0.65f * heightRatio);
        const float spanW = std::max(1.0f, pool.x2 - pool.x1);
        const float invStep = 1.0f / static_cast<float>(pool.colCount - 1);

        bool affected = false;
        for (int i = 1; i < pool.colCount - 1; ++i) {
            const float colX = pool.x1 + static_cast<float>(i) * invStep * spanW;
            const float u = ((colX - worldX) * dir) / kWakeRadius;
            if (std::fabs(u) >= 1.0f) continue;

            // Smooth cosine envelope: leading edge dips (+), trailing edge curls upward (-) into a rooster-tail crest!
            const float env = 0.5f * (1.0f + std::cos(kPi * std::fabs(u)));
            const float asym = std::sin(u * kPi) * 0.85f + 0.25f * env;
            const float dv = effVel * env * asym;
            pool.vel[i] = ClampF(pool.vel[i] + dv, -kMaxVel, kMaxVel);
            pool.height[i] = ClampF(pool.height[i] + ClampF(dv * 0.0045f, -1.8f, 1.8f), -kMaxDisp, kMaxDisp);
            affected = true;
        }

        if (!affected) continue;

        const float wakeX = ClampF(worldX, pool.x1 + 4.0f, pool.x2 - 4.0f);
        if (effVel > 30.0f) {
            SpawnFoamRing(pIdx, wakeX, pool.surfaceY,
                          ClampF(22.0f + effVel * 0.12f, 18.0f, 40.0f),
                          0.38f, ClampF(effVel / 140.0f, 0.35f, 0.85f));
            const int mistCount = 3 + static_cast<int>(ClampF(effVel / 55.0f, 0.0f, 3.0f));
            for (int k = 0; k < mistCount; ++k) {
                const float mx = ClampF(wakeX + NextRandRange(-12.0f, 12.0f),
                                        pool.x1 + 3.0f, pool.x2 - 3.0f);
                const float vx = dir * NextRandRange(58.0f, 138.0f);
                const float vy = -NextRandRange(52.0f, 122.0f) * (0.65f + 0.35f * heightRatio);
                SpawnDroplet(mx, pool.surfaceY - 1.2f, vx, vy, pool.surfaceY,
                             NextRandRange(1.25f, 2.25f), NextRandRange(0.28f, 0.52f));
            }
        }
    }
}

void WaterSurfaceSim::ApplyShockwave(float worldX, float worldY, float radius, float strength) {
    if (m_poolCount <= 0 || strength <= 0.001f) return;

    const float rad = ClampF(radius, 18.0f, 480.0f);
    const float baseVel = (strength > 6.0f)
        ? ClampF(strength, 0.0f, 340.0f)
        : ClampF(strength, 0.0f, 3.0f) * 195.0f;

    for (int pIdx = 0; pIdx < m_poolCount; ++pIdx) {
        WaterPool& pool = m_pools[pIdx];
        if (pool.colCount < 3) continue;

        const float dy = std::fabs(worldY - pool.surfaceY);
        if (dy > rad * 1.15f + 40.0f) continue;
        if (worldX < pool.x1 - rad || worldX > pool.x2 + rad) continue;

        const float spanW = std::max(1.0f, pool.x2 - pool.x1);
        const float invStep = 1.0f / static_cast<float>(pool.colCount - 1);

        bool rattled = false;
        for (int i = 1; i < pool.colCount - 1; ++i) {
            const float colX = pool.x1 + static_cast<float>(i) * invStep * spanW;
            const float dist = std::hypot(colX - worldX, pool.surfaceY - worldY);
            if (dist >= rad) continue;

            const float normD = dist / rad;
            const float falloff = 0.5f * (1.0f + std::cos(kPi * normD));
            // Epicenter depresses downward (+), outer shock ring surges upward (-)
            const float ringWave = std::cos(kPi * 1.35f * normD);
            const float dv = baseVel * falloff * ringWave;
            pool.vel[i] = ClampF(pool.vel[i] + dv, -kMaxVel, kMaxVel);
            pool.height[i] = ClampF(pool.height[i] + ClampF(dv * 0.0055f, -2.5f, 2.5f), -kMaxDisp, kMaxDisp);
            rattled = true;
        }

        if (!rattled) continue;

        const float centerX = ClampF(worldX, pool.x1 + 6.0f, pool.x2 - 6.0f);
        const float prox = ClampF(1.0f - dy / (rad * 1.15f + 40.0f), 0.25f, 1.0f);
        SpawnFoamRing(pIdx, centerX, pool.surfaceY,
                      ClampF(rad * 0.45f, 24.0f, 64.0f),
                      0.60f, ClampF(prox * (baseVel / 180.0f), 0.45f, 1.0f));

        const int sprayCount = 4 + static_cast<int>(ClampF(prox * 6.0f, 0.0f, 6.0f));
        for (int k = 0; k < sprayCount; ++k) {
            const float sx = ClampF(centerX + NextRandRange(-rad * 0.42f, rad * 0.42f),
                                    pool.x1 + 3.0f, pool.x2 - 3.0f);
            const float pushDir = (sx >= worldX) ? 1.0f : -1.0f;
            const float vx = pushDir * NextRandRange(20.0f, 75.0f);
            const float vy = -NextRandRange(85.0f, 195.0f) * prox;
            SpawnDroplet(sx, pool.surfaceY - 1.5f, vx, vy, pool.surfaceY,
                         NextRandRange(1.5f, 3.0f), NextRandRange(0.36f, 0.66f));
        }
    }
}

void WaterSurfaceSim::Draw(float camX, float camY, float viewW, float viewH,
                           float globalTime, bool isCyberInk, int inkMood) const {
    if (m_poolCount <= 0 && GetActiveDropletCount() == 0) return;

    const WaterPalette pal = SelectWaterPalette(isCyberInk, inkMood);
    constexpr float kCullPadX = 24.0f;
    constexpr float kCullPadY = 28.0f;

    // Identify visible pools once so Pass 1 (alpha) & Pass 2 (additive HDR) share identical culling.
    int visPools[kMaxPools]{};
    int visCount = 0;
    for (int pIdx = 0; pIdx < m_poolCount; ++pIdx) {
        const WaterPool& pool = m_pools[pIdx];
        if (pool.colCount < 2) continue;
        if (pool.x2 < camX - kCullPadX || pool.x1 > camX + viewW + kCullPadX) continue;
        if (pool.bottomY < camY - kCullPadY || pool.surfaceY > camY + viewH + kCullPadY) continue;
        visPools[visCount++] = pIdx;
    }

    // Check whether any active droplets or foam rings are visible.
    bool anyVisDroplet = false;
    for (int i = 0; i < kMaxDroplets; ++i) {
        const WaterDroplet& d = m_droplets[i];
        if (!d.active) continue;
        const float sx = d.x - camX;
        const float sy = d.y - camY;
        if (sx >= -20.0f && sx <= viewW + 20.0f && sy >= -20.0f && sy <= viewH + 20.0f) {
            anyVisDroplet = true;
            break;
        }
    }
    bool anyVisFoam = false;
    for (int i = 0; i < kMaxFoamRings; ++i) {
        const WaterFoamRing& r = m_foamRings[i];
        if (!r.active || r.poolIdx < 0 || r.poolIdx >= m_poolCount) continue;
        const float sx = r.x - camX;
        const float sy = r.y - camY;
        if (sx + r.radius >= -16.0f && sx - r.radius <= viewW + 16.0f &&
            sy >= -24.0f && sy <= viewH + 24.0f) {
            anyVisFoam = true;
            break;
        }
    }

    if (visCount == 0 && !anyVisDroplet && !anyVisFoam) return;

    // Stack-cached screen wave curves for visible pools (zero heap allocations)
    float cachedSx[kMaxPools][kMaxColumns]{};
    float cachedSy[kMaxPools][kMaxColumns]{};
    float cachedEnergy[kMaxPools][kMaxColumns]{};
    float cachedShimmer[kMaxPools][kMaxColumns]{};

    for (int v = 0; v < visCount; ++v) {
        const WaterPool& pool = m_pools[visPools[v]];
        const int n = pool.colCount;
        const float spanW = pool.x2 - pool.x1;
        const float invStep = (n > 1) ? (1.0f / static_cast<float>(n - 1)) : 0.0f;

        for (int i = 0; i < n; ++i) {
            const float wx = pool.x1 + static_cast<float>(i) * invStep * spanW;
            const float amb = EvalAmbientRipple(pool, i, globalTime);
            const float disp = ClampF(pool.height[i] + amb, -kMaxDisp, kMaxDisp);
            cachedSx[v][i] = wx - camX;
            cachedSy[v][i] = (pool.surfaceY + disp) - camY;
            cachedEnergy[v][i] = ClampF(std::fabs(pool.height[i]) / 6.5f + std::fabs(pool.vel[i]) / 185.0f,
                                        0.0f, 1.0f);
            cachedShimmer[v][i] = 0.84f + 0.16f * std::sin(wx * 0.105f - globalTime * 3.6f + pool.phase);
        }
    }

    // -------------------------------------------------------------------------
    // PASS 1: Translucent Alpha-Blended Wave Body & Sub-Meniscus Depth Ribbon
    // -------------------------------------------------------------------------
    WinPlatform::SetAdditiveBlending(false);

    for (int v = 0; v < visCount; ++v) {
        const WaterPool& pool = m_pools[visPools[v]];
        const int n = pool.colCount;
        const float poolBotScreen = pool.bottomY - camY;
        const float baseStripBot = std::min(poolBotScreen, (pool.surfaceY + kStripDepth) - camY);

        for (int i = 0; i < n - 1; ++i) {
            const float x0 = cachedSx[v][i];
            const float x1 = cachedSx[v][i + 1];
            const float y0 = cachedSy[v][i];
            const float y1 = cachedSy[v][i + 1];
            const float e0 = cachedEnergy[v][i];
            const float e1 = cachedEnergy[v][i + 1];

            // Keep wave volume strip cleanly above pool bottom without vertical inversion on deep troughs
            const float b0 = std::min(poolBotScreen, std::max(baseStripBot, y0 + 4.5f));
            const float b1 = std::min(poolBotScreen, std::max(baseStripBot, y1 + 4.5f));

            const Color4 topC0 = LerpColor(pal.bodyTop, pal.crestCore, e0 * 0.32f);
            const Color4 topC1 = LerpColor(pal.bodyTop, pal.crestCore, e1 * 0.32f);

            // 1A. Dynamic undulating top-wave volume strip (surfaceY + h[i] down to surfaceY + 14px)
            WinPlatform::DrawPolyQuad(
                x0, y0, topC0,
                x1, y1, topC1,
                x1, b1, pal.bodyBot,
                x0, b0, pal.bodyBot
            );

            // 1B. Crisp refractive dark sub-meniscus band directly beneath the bright foam crest
            const float subTop0 = std::min(b0, y0 + 1.4f);
            const float subTop1 = std::min(b1, y1 + 1.4f);
            const float subBot0 = std::min(b0, y0 + 4.8f);
            const float subBot1 = std::min(b1, y1 + 4.8f);
            const Color4 subZero = ScaleAlpha(pal.subSurfaceLine, 0.0f);

            WinPlatform::DrawPolyQuad(
                x0, subTop0, pal.subSurfaceLine,
                x1, subTop1, pal.subSurfaceLine,
                x1, subBot1, subZero,
                x0, subBot0, subZero
            );
        }
    }

    // 1C. Crisp translucent droplet silhouette bodies (readable against both light paper & dark skies)
    if (anyVisDroplet) {
        for (int i = 0; i < kMaxDroplets; ++i) {
            const WaterDroplet& d = m_droplets[i];
            if (!d.active) continue;
            const float sx = d.x - camX;
            const float sy = d.y - camY;
            if (sx < -20.0f || sx > viewW + 20.0f || sy < -20.0f || sy > viewH + 20.0f) continue;

            const float fade = ClampF((d.life / std::max(0.05f, d.maxLife)) * 2.2f, 0.0f, 1.0f);
            const Color4 bodyCol = ScaleAlpha(pal.bodyTop, 0.95f * fade);
            const Color4 bodyTail = ScaleAlpha(pal.bodyTop, 0.10f * fade);
            DrawTaperedDrop(sx, sy, d.vx, d.vy, d.size * 1.05f, bodyCol, bodyTail, 0.90f);
        }
    }

    // -------------------------------------------------------------------------
    // PASS 2: HDR Additive Luminous Meniscus Crest, Glow, Foam Rings & Droplets
    // -------------------------------------------------------------------------
    WinPlatform::SetAdditiveBlending(true);

    for (int v = 0; v < visCount; ++v) {
        const WaterPool& pool = m_pools[visPools[v]];
        const int n = pool.colCount;
        const float poolBotScreen = pool.bottomY - camY;

        for (int i = 0; i < n - 1; ++i) {
            const float x0 = cachedSx[v][i];
            const float x1 = cachedSx[v][i + 1];
            const float y0 = cachedSy[v][i];
            const float y1 = cachedSy[v][i + 1];
            const float e0 = cachedEnergy[v][i];
            const float e1 = cachedEnergy[v][i + 1];
            const float sh0 = cachedShimmer[v][i];
            const float sh1 = cachedShimmer[v][i + 1];

            // 2A. Soft 4.5px HDR glow ribbon underneath the meniscus curve (feeds 3-tier HDR Bloom)
            const float glowTop0 = y0 + 0.4f;
            const float glowTop1 = y1 + 0.4f;
            const float glowBot0 = std::min(poolBotScreen, glowTop0 + 4.5f + e0 * 2.0f);
            const float glowBot1 = std::min(poolBotScreen, glowTop1 + 4.5f + e1 * 2.0f);
            const Color4 glowC0 = ScaleAlpha(pal.crestGlow, sh0 * (0.88f + 0.52f * e0));
            const Color4 glowC1 = ScaleAlpha(pal.crestGlow, sh1 * (0.88f + 0.52f * e1));
            const Color4 glowZero = ScaleAlpha(pal.crestGlow, 0.0f);

            WinPlatform::DrawPolyQuad(
                x0, glowTop0, glowC0,
                x1, glowTop1, glowC1,
                x1, glowBot1, glowZero,
                x0, glowBot0, glowZero
            );

            // 2B. Crisp 2.2px luminous undulating surface meniscus foam ribbon
            const float halfThick0 = 1.1f + 0.55f * e0;
            const float halfThick1 = 1.1f + 0.55f * e1;
            const Color4 crestTop0 = ScaleAlpha(pal.crestCore, sh0 * (0.90f + 0.30f * e0));
            const Color4 crestTop1 = ScaleAlpha(pal.crestCore, sh1 * (0.90f + 0.30f * e1));
            const Color4 crestBot0 = ScaleAlpha(pal.crestCore, sh0 * (0.52f + 0.32f * e0));
            const Color4 crestBot1 = ScaleAlpha(pal.crestCore, sh1 * (0.52f + 0.32f * e1));

            WinPlatform::DrawPolyQuad(
                x0, y0 - halfThick0, crestTop0,
                x1, y1 - halfThick1, crestTop1,
                x1, y1 + halfThick1, crestBot1,
                x0, y0 + halfThick0, crestBot0
            );
        }
    }

    // 2C. Expanding horizontal surface foam rings riding on the live spring-wave curve
    if (anyVisFoam) {
        for (int i = 0; i < kMaxFoamRings; ++i) {
            const WaterFoamRing& r = m_foamRings[i];
            if (!r.active || r.poolIdx < 0 || r.poolIdx >= m_poolCount) continue;
            const WaterPool& pool = m_pools[r.poolIdx];
            const float lx = ClampF(r.x - r.radius, pool.x1 + 1.5f, pool.x2 - 1.5f);
            const float rx = ClampF(r.x + r.radius, pool.x1 + 1.5f, pool.x2 - 1.5f);
            if (rx <= lx + 2.0f) continue;

            const float sxL = lx - camX;
            const float sxR = rx - camX;
            const float cxW = 0.5f * (lx + rx);
            const float sxC = cxW - camX;
            if (sxR < -16.0f || sxL > viewW + 16.0f) continue;

            const float syL = (pool.surfaceY + SamplePoolDispAtX(pool, lx, globalTime)) - camY;
            const float syC = (pool.surfaceY + SamplePoolDispAtX(pool, cxW, globalTime)) - camY;
            const float syR = (pool.surfaceY + SamplePoolDispAtX(pool, rx, globalTime)) - camY;
            if (syC < -24.0f || syC > viewH + 24.0f) continue;

            const float remain = ClampF(r.life / std::max(0.01f, r.maxLife), 0.0f, 1.0f);
            const float alpha = remain * remain * r.intensity;
            const float halfH = 1.15f + 0.75f * remain;

            const Color4 tipCol = ScaleAlpha(pal.foamCol, alpha);
            const Color4 midCol = ScaleAlpha(pal.foamCol, alpha * 0.42f);

            // Left half of expanding meniscus ring (bright leading ripple crest at outer tip)
            WinPlatform::DrawPolyQuad(
                sxL, syL - halfH, tipCol,
                sxC, syC - halfH * 0.65f, midCol,
                sxC, syC + halfH * 0.65f, midCol,
                sxL, syL + halfH, tipCol
            );
            // Right half of expanding meniscus ring
            WinPlatform::DrawPolyQuad(
                sxC, syC - halfH * 0.65f, midCol,
                sxR, syR - halfH, tipCol,
                sxR, syR + halfH, tipCol,
                sxC, syC + halfH * 0.65f, midCol
            );
        }
    }

    // 2D. Luminous tapered airborne splash droplets + soft HDR bloom halos
    if (anyVisDroplet) {
        for (int i = 0; i < kMaxDroplets; ++i) {
            const WaterDroplet& d = m_droplets[i];
            if (!d.active) continue;
            const float sx = d.x - camX;
            const float sy = d.y - camY;
            if (sx < -20.0f || sx > viewW + 20.0f || sy < -20.0f || sy > viewH + 20.0f) continue;

            const float fade = ClampF((d.life / std::max(0.05f, d.maxLife)) * 2.2f, 0.0f, 1.0f);

            // Soft outer HDR bloom halo diamond
            const Color4 haloHead = ScaleAlpha(pal.dropletGlow, 0.85f * fade);
            const Color4 haloTail = ScaleAlpha(pal.dropletGlow, 0.0f);
            DrawTaperedDrop(sx, sy, d.vx, d.vy, d.size * 1.75f, haloHead, haloTail, 0.75f);

            // Crisp bright tapered water droplet core
            const Color4 coreHead = ScaleAlpha(pal.dropletCore, fade);
            const Color4 coreTail = ScaleAlpha(pal.dropletCore, 0.08f * fade);
            DrawTaperedDrop(sx, sy, d.vx, d.vy, d.size * 0.92f, coreHead, coreTail, 1.0f);
        }
    }

    WinPlatform::SetAdditiveBlending(false);
}

float WaterSurfaceSim::QueryMaxDisplacement() const {
    float maxDisp = 0.0f;
    for (int pIdx = 0; pIdx < m_poolCount; ++pIdx) {
        const WaterPool& pool = m_pools[pIdx];
        for (int i = 0; i < pool.colCount; ++i) {
            const float a = std::fabs(pool.height[i]);
            if (a > maxDisp) maxDisp = a;
        }
    }
    return maxDisp;
}

int WaterSurfaceSim::GetActiveDropletCount() const {
    int count = 0;
    for (int i = 0; i < kMaxDroplets; ++i) {
        if (m_droplets[i].active) ++count;
    }
    return count;
}

float WaterSurfaceSim::QuerySurfaceYAt(float worldX, float worldY, float globalTime) const {
    int bestPool = -1;
    float bestDy = 1e9f;
    for (int pIdx = 0; pIdx < m_poolCount; ++pIdx) {
        const WaterPool& pool = m_pools[pIdx];
        if (worldX < pool.x1 || worldX > pool.x2) continue;
        const float dy = std::fabs(worldY - pool.surfaceY);
        if (dy < bestDy) {
            bestDy = dy;
            bestPool = pIdx;
        }
    }
    if (bestPool < 0) return worldY;
    const WaterPool& pool = m_pools[bestPool];
    return pool.surfaceY + SamplePoolDispAtX(pool, worldX, globalTime);
}

float WaterSurfaceSim::EvalAmbientRipple(const WaterPool& pool, int colIdx, float globalTime) {
    if (pool.colCount <= 2) return 0.0f;
    const float u = static_cast<float>(colIdx) / static_cast<float>(pool.colCount - 1);
    const float edgeRaw = ClampF(std::min(u, 1.0f - u) * 7.0f, 0.0f, 1.0f);
    const float edgeFade = edgeRaw * edgeRaw * (3.0f - 2.0f * edgeRaw);

    const float wx = pool.x1 + u * (pool.x2 - pool.x1);
    const float wave1 = 0.56f * std::sin(wx * 0.062f - globalTime * 2.35f + pool.phase);
    const float wave2 = 0.30f * std::sin(wx * 0.135f + globalTime * 3.40f - pool.phase * 1.7f);
    const float swell = 0.16f * std::cos(wx * 0.028f - globalTime * 1.15f + pool.phase * 0.5f);
    return (wave1 + wave2 + swell) * edgeFade;
}

float WaterSurfaceSim::SamplePoolDispAtX(const WaterPool& pool, float worldX, float globalTime) {
    if (pool.colCount < 2) return 0.0f;
    const float spanW = std::max(1.0f, pool.x2 - pool.x1);
    const float fIdx = ClampF((worldX - pool.x1) / spanW, 0.0f, 1.0f) * static_cast<float>(pool.colCount - 1);
    const int i0 = std::max(0, std::min(pool.colCount - 1, static_cast<int>(fIdx)));
    const int i1 = std::min(pool.colCount - 1, i0 + 1);
    const float frac = fIdx - static_cast<float>(i0);

    const float d0 = pool.height[i0] + EvalAmbientRipple(pool, i0, globalTime);
    const float d1 = pool.height[i1] + EvalAmbientRipple(pool, i1, globalTime);
    return ClampF(d0 + (d1 - d0) * frac, -kMaxDisp, kMaxDisp);
}

float WaterSurfaceSim::NextRand01() {
    uint32_t x = m_rngState;
    x ^= (x << 13);
    x ^= (x >> 17);
    x ^= (x << 5);
    m_rngState = x;
    return static_cast<float>(x & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

float WaterSurfaceSim::NextRandRange(float lo, float hi) {
    return lo + (hi - lo) * NextRand01();
}

void WaterSurfaceSim::SpawnDroplet(float x, float y, float vx, float vy,
                                   float surfaceY, float size, float maxLife) {
    WaterDroplet& d = m_droplets[m_dropletCursor];
    m_dropletCursor = (m_dropletCursor + 1) % kMaxDroplets;
    d.active = true;
    d.plunged = false;
    d.x = x;
    d.y = y;
    d.vx = vx;
    d.vy = vy;
    d.surfaceY = surfaceY;
    d.size = size;
    d.life = maxLife;
    d.maxLife = maxLife;
}

void WaterSurfaceSim::SpawnFoamRing(int poolIdx, float x, float y,
                                    float maxRadius, float maxLife, float intensity) {
    WaterFoamRing& r = m_foamRings[m_foamCursor];
    m_foamCursor = (m_foamCursor + 1) % kMaxFoamRings;
    r.active = true;
    r.poolIdx = poolIdx;
    r.x = x;
    r.y = y;
    r.radius = 2.5f;
    r.maxRadius = maxRadius;
    r.life = maxLife;
    r.maxLife = maxLife;
    r.intensity = ClampF(intensity, 0.1f, 1.25f);
}
