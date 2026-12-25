#pragma once
#include "game/InkEngineRenderer.h"
#include "game/InkMechanismCatalog.h"
#include "game/InkEdition.h"
#include "platform/win_platform.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace InkRendererDetail {

inline constexpr float kInkPi = 3.14159265f;
inline constexpr float kInkDegToRad = kInkPi / 180.0f;
inline constexpr float kInkRadToDeg = 180.0f / kInkPi;

// Universal Cyber-Ink Gameplay Color Grammar:
//   Parryable incoming projectile  -> Rich Cobalt-Azure Blue + Crisp Dark Ink Outline
//   Unparryable lethal projectile  -> Alert Crimson-Red + Crisp Dark Ink Outline
//   Reflected friendly projectile  -> Blazing Gold-White
//   Safe bounce / dash-reset props -> Emerald-Jade + Warm Gold
inline constexpr Color4 kParryBlue     { 0.08f, 0.56f, 0.98f, 1.0f };
inline constexpr Color4 kParryBlueHi   { 0.62f, 0.94f, 1.00f, 1.0f };
inline constexpr Color4 kProjInkRim    { 0.04f, 0.06f, 0.11f, 0.98f };
inline constexpr Color4 kLethalRed     { 0.94f, 0.16f, 0.22f, 1.0f };
inline constexpr Color4 kLethalRedHi   { 1.00f, 0.64f, 0.48f, 1.0f };
inline constexpr Color4 kReflectedGold { 1.00f, 0.84f, 0.24f, 1.0f };
inline constexpr Color4 kSafeJade      { 0.14f, 0.90f, 0.42f, 1.0f };
inline constexpr Color4 kSafeGold      { 1.00f, 0.86f, 0.34f, 1.0f };

inline Color4 SemProjCol(bool parryable, bool reflected, float alpha = 1.0f) {
    if (reflected) return { kReflectedGold.r, kReflectedGold.g, kReflectedGold.b, alpha };
    if (parryable) return { kParryBlue.r, kParryBlue.g, kParryBlue.b, alpha };
    return { kLethalRed.r, kLethalRed.g, kLethalRed.b, alpha };
}

inline void SubtractSpan(std::vector<std::pair<float, float>>& spans, float cutA, float cutB) {
    if (cutB <= cutA) return;
    std::vector<std::pair<float, float>> next;
    next.reserve(spans.size() + 1);
    for (const auto& s : spans) {
        if (cutB <= s.first || cutA >= s.second) {
            next.push_back(s);
        } else {
            if (cutA > s.first) next.push_back({ s.first, cutA });
            if (cutB < s.second) next.push_back({ cutB, s.second });
        }
    }
    spans.swap(next);
}

inline void DrawWireBox(float sx, float sy, float w, float h, const Color4& col) {
    WinPlatform::DrawQuad(sx, sy, w, 1.0f, col);
    WinPlatform::DrawQuad(sx, sy + h - 1.0f, w, 1.0f, col);
    WinPlatform::DrawQuad(sx, sy, 1.0f, h, col);
    WinPlatform::DrawQuad(sx + w - 1.0f, sy, 1.0f, h, col);
}

inline void DrawInkCircleApprox(float cx, float cy, float diam, const Color4& col) {
    WinPlatform::DrawRotatedQuad(cx, cy, diam, diam, 0.0f, col);
    WinPlatform::DrawRotatedQuad(cx, cy, diam * 0.96f, diam * 0.96f, 45.0f, col);
}

inline void DrawInkSoftHalo(float cx, float cy, float r, const Color4& coreCol, const Color4& edgeCol, int segs = 16) {
    constexpr float kTwoPi = 6.2831853f;
    for (int i = 0; i < segs; ++i) {
        float a0 = (float)i * (kTwoPi / (float)segs);
        float a1 = (float)(i + 1) * (kTwoPi / (float)segs);
        WinPlatform::DrawTriangle(cx, cy, coreCol,
                                  cx + std::cos(a0) * r, cy + std::sin(a0) * r, edgeCol,
                                  cx + std::cos(a1) * r, cy + std::sin(a1) * r, edgeCol);
    }
}

inline void DrawRotPoint(float px, float py, float cx, float cy, float cosA, float sinA,
                         float lx, float ly, float w, float h, float localAngDeg,
                         float baseAngDeg, const Color4& col) {
    float rx = lx * cosA - ly * sinA;
    float ry = lx * sinA + ly * cosA;
    WinPlatform::DrawRotatedQuad(cx + rx, cy + ry, w, h, baseAngDeg + localAngDeg, col);
    (void)px;
    (void)py;
}

inline void DrawPointedLeaf(float nx, float ny, float angDeg, float len, float halfW,
                            const Color4& baseCol, const Color4& tipCol) {
    const float rad = angDeg * kInkDegToRad;
    const float fx = std::sin(rad);
    const float fy = -std::cos(rad);
    const float rx = -fy;
    const float ry = fx;
    const float midDist = len * 0.36f;
    WinPlatform::DrawPolyQuad(
        nx, ny, baseCol,
        nx + fx * midDist - rx * halfW, ny + fy * midDist - ry * halfW, baseCol,
        nx + fx * len, ny + fy * len, tipCol,
        nx + fx * midDist + rx * halfW, ny + fy * midDist + ry * halfW, baseCol);
}

inline void DrawBambooLeafCluster(float nx, float ny, float side, float baseAng, float scale, const Color4& col) {
    const float angles[3] = { side * 50.0f, side * 80.0f, side * 112.0f };
    const float lens[3]   = { 11.5f * scale, 14.5f * scale, 9.8f * scale };
    const float halfWs[3] = { 1.35f * scale, 1.65f * scale, 1.15f * scale };
    const Color4 baseCol{ col.r * 0.72f, col.g * 0.78f, col.b * 0.76f, col.a };
    for (int i = 0; i < 3; ++i) {
        DrawPointedLeaf(nx, ny, baseAng + angles[i], lens[i], halfWs[i], baseCol, col);
    }
}

inline void MergeExposedEdges(std::vector<InkEngineRenderer::ExposedEdge>& edges) {
    if (edges.size() <= 1) return;
    std::sort(edges.begin(), edges.end(), [](const InkEngineRenderer::ExposedEdge& lhs,
                                             const InkEngineRenderer::ExposedEdge& rhs) {
        if (std::fabs(lhs.fixedCoord - rhs.fixedCoord) > 1e-3f) return lhs.fixedCoord < rhs.fixedCoord;
        return lhs.a < rhs.a;
    });
    std::vector<InkEngineRenderer::ExposedEdge> merged;
    merged.reserve(edges.size());
    size_t start = 0;
    while (start < edges.size()) {
        size_t end = start + 1;
        while (end < edges.size() && edges[end].fixedCoord - edges[start].fixedCoord <= 1.5f) {
            ++end;
        }
        std::sort(edges.begin() + (ptrdiff_t)start, edges.begin() + (ptrdiff_t)end,
                  [](const InkEngineRenderer::ExposedEdge& lhs, const InkEngineRenderer::ExposedEdge& rhs) {
                      return lhs.a < rhs.a;
                  });
        InkEngineRenderer::ExposedEdge cur = edges[start];
        for (size_t k = start + 1; k < end; ++k) {
            const auto& next = edges[k];
            if (next.a <= cur.b + 2.0f) {
                cur.b = std::max(cur.b, next.b);
                cur.seed ^= (next.seed * 31 + 17);
            } else {
                merged.push_back(cur);
                cur = next;
            }
        }
        merged.push_back(cur);
        start = end;
    }
    edges.swap(merged);
}

inline bool IsInsideStaticCliff(float px, float py, const std::vector<GameRect>& rects,
                                const std::vector<size_t>& solidIndices) {
    for (size_t idx : solidIndices) {
        const GameRect& r = rects[idx];
        if (!r.active || !r.visible || r.rectColor.a <= 0.002f) continue;
        if (px >= r.x1 - 0.5f && px <= r.x2 + 0.5f && py >= r.y1 - 0.5f && py <= r.y2 + 0.5f) {
            return true;
        }
    }
    return false;
}

inline bool IsStrictlyInsideCliff(float px, float py, float margin, const std::vector<GameRect>& rects,
                                  const std::vector<size_t>& solidIndices) {
    return IsInsideStaticCliff(px, py, rects, solidIndices) &&
           IsInsideStaticCliff(px - margin, py, rects, solidIndices) &&
           IsInsideStaticCliff(px + margin, py, rects, solidIndices) &&
           IsInsideStaticCliff(px, py - margin, rects, solidIndices) &&
           IsInsideStaticCliff(px, py + margin, rects, solidIndices);
}

inline void DrawCalligraphyEdge(bool horizontal, float fixedScreen, float aScreen, float bScreen,
                                float worldA, int seed, float inwardSign, const Color4& inkCol) {
    const float len = bScreen - aScreen;
    if (len <= 1.0f) return;
    const int segs = std::max(1, std::min(48, (int)std::round(len / 20.0f)));
    const float phase = (float)((seed < 0 ? -seed : seed) % 97) * 0.13f;
    const Color4 feibaiCol{ 0.95f, 0.93f, 0.87f, 0.44f };

    auto evalKnot = [&](int k, float& outS, float& outOuter, float& outInner, float& outWave) {
        const float u = (float)k / (float)segs;
        const float s = aScreen + u * len;
        const float wCoord = worldA + u * len;
        const float endSwell = 0.85f * std::pow(std::fabs(2.0f * u - 1.0f), 6.0f);
        const float wave = 0.60f * std::sin(wCoord * 0.039f + phase) +
                           0.38f * std::cos(wCoord * 0.093f - phase * 0.7f);
        const float wobble = 0.50f * std::sin(wCoord * 0.057f + phase * 1.3f);
        const float halfOut = 0.95f + 0.25f * endSwell + 0.20f * std::max(0.0f, wave);
        float inDepth = 1.65f + endSwell + 0.65f * wave;
        if (inDepth < 1.0f) inDepth = 1.0f;
        if (inDepth > 3.2f) inDepth = 3.2f;
        outS = s;
        outOuter = fixedScreen - inwardSign * halfOut + wobble;
        outInner = fixedScreen + inwardSign * inDepth + wobble;
        outWave = wave;
    };

    float prevS = 0.0f, prevOut = 0.0f, prevIn = 0.0f, prevWave = 0.0f;
    evalKnot(0, prevS, prevOut, prevIn, prevWave);
    for (int k = 1; k <= segs; ++k) {
        float curS = 0.0f, curOut = 0.0f, curIn = 0.0f, curWave = 0.0f;
        evalKnot(k, curS, curOut, curIn, curWave);
        if (horizontal) {
            WinPlatform::DrawPolyQuad(prevS, prevOut, inkCol,
                                      curS, curOut, inkCol,
                                      curS, curIn, inkCol,
                                      prevS, prevIn, inkCol);
        } else {
            WinPlatform::DrawPolyQuad(prevOut, prevS, inkCol,
                                      curOut, curS, inkCol,
                                      curIn, curS, inkCol,
                                      prevIn, prevS, inkCol);
        }
        if (len >= 42.0f && k > 1 && k < segs && curWave < -0.32f) {
            const float f0 = prevOut + (prevIn - prevOut) * 0.34f;
            const float f1 = prevOut + (prevIn - prevOut) * 0.34f + inwardSign * 0.9f;
            const float g0 = curOut + (curIn - curOut) * 0.34f;
            const float g1 = curOut + (curIn - curOut) * 0.34f + inwardSign * 0.9f;
            if (horizontal) {
                WinPlatform::DrawPolyQuad(prevS, f0, feibaiCol,
                                          curS, g0, feibaiCol,
                                          curS, g1, feibaiCol,
                                          prevS, f1, feibaiCol);
            } else {
                WinPlatform::DrawPolyQuad(f0, prevS, feibaiCol,
                                          g0, curS, feibaiCol,
                                          g1, curS, feibaiCol,
                                          f1, prevS, feibaiCol);
            }
        }
        prevS = curS;
        prevOut = curOut;
        prevIn = curIn;
        prevWave = curWave;
    }
}

inline void ToHeroPt(float hcx, float hcy, float cosA, float sinA, float lx, float ly, float& ox, float& oy) {
    ox = hcx + (lx * cosA - ly * sinA);
    oy = hcy + (lx * sinA + ly * cosA);
}

} // namespace InkRendererDetail
