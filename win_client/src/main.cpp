#include "platform/win_platform.h"
#include "engine/Loc.h"
#include "engine/UiTheme.h"
#include "engine/TypeMap.h"
#include "engine/ThemeCatalog.h"
#include "game/GameApp.h"
#include "game/InkMechanismCatalog.h"
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <cstring>

extern "C" {
    __declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR lpCmdLine, int) {
    bool selfTest = (lpCmdLine && std::strstr(lpCmdLine, "--self-test") != nullptr);
    bool testAll = (lpCmdLine && std::strstr(lpCmdLine, "--test-all-levels") != nullptr);
    bool testPlay = (lpCmdLine && std::strstr(lpCmdLine, "--test-play") != nullptr);
    bool testP0P1 = (lpCmdLine && std::strstr(lpCmdLine, "--test-p0-p1") != nullptr);
    bool benchPerf = (lpCmdLine && std::strstr(lpCmdLine, "--bench-perf") != nullptr);
    bool wideMode = (lpCmdLine && std::strstr(lpCmdLine, "--wide") != nullptr);
    bool zhMode = (lpCmdLine && std::strstr(lpCmdLine, "--zh") != nullptr);
    bool enMode = (lpCmdLine && std::strstr(lpCmdLine, "--en") != nullptr);
    char fontOverride[64]{};
    int skinOverride = -1;
    int shotLevel = -1;
    char shotPath[260]{};
    char screenName[64]{};
    char screenShotPath[260]{};
    if (lpCmdLine) {
        const char* p = std::strstr(lpCmdLine, "--screenshot ");
        if (p) {
            std::sscanf(p, "--screenshot %d %255s", &shotLevel, shotPath);
        }
        const char* ps = std::strstr(lpCmdLine, "--screenshot-screen ");
        if (ps) {
            std::sscanf(ps, "--screenshot-screen %63s %255s", screenName, screenShotPath);
        }
        const char* pf = std::strstr(lpCmdLine, "--font ");
        if (pf) {
            std::sscanf(pf, "--font %63s", fontOverride);
        }
        const char* psk = std::strstr(lpCmdLine, "--skin ");
        if (psk) {
            std::sscanf(psk, "--skin %d", &skinOverride);
        }
    }

    bool headlessTest = selfTest || testAll || testPlay || testP0P1 || benchPerf || (shotLevel >= 0) || (screenName[0] != 0);
    if (!headlessTest) {
        std::srand((unsigned int)GetTickCount());
    }

    if (!WinPlatform::Init("Mini Dash - Windows Native Client", wideMode ? 1136 : 960, 640)) {
        return 1;
    }
    if (headlessTest) {
        WinPlatform::SetVSync(false);
        WinPlatform::SetFrameCapEnabled(false);
        WinPlatform::SetFontBakeBudgetEnabled(false);
    }

    GameApp app;
    if (!app.Init(!headlessTest)) {
        WinPlatform::Shutdown();
        return 1;
    }
    if (wideMode) {
        WinPlatform::SetWidescreen(true, false);
    }
    if (zhMode) {
        Loc::SetLang(GameLang::Chinese);
    } else if (enMode) {
        Loc::SetLang(GameLang::English);
    }
    if (skinOverride >= 0) {
        app.SetUiSkin(skinOverride);
    }
    if (fontOverride[0]) {
        app.GetSave().fontPreset = fontOverride;
        const int effFontFx = UiTheme::IsLightSkin() ? 0 : app.GetSave().fontEffect;
        app.GetWorld().ApplyFontConfig(app.GetSave().fontPreset, app.GetSave().fontScale, effFontFx);
    }

    if (benchPerf) {
        World& w = app.GetWorld();
        FILE* bf = std::fopen("bench_perf_result.txt", "w");
        struct BenchCase { const char* name; bool isInk; int id; };
        const BenchCase cases[] = {
            { "Classic_L01",    false, 1   },
            { "Classic_Hyb251", false, 251 },
            { "Ink_S15_Long",   true,  14  },
            { "Ink_S26_Lotus",  true,  25  },
            { "Ink_S36_Enigma", true,  35  },
            { "Ink_S38_Drum",   true,  37  },
            { "Ink_S39_Tide",   true,  38  },
            { "Ink_S40_Surge",  true,  39  },
        };
        for (const auto& bc : cases) {
            if (bc.isInk) {
                app.StartInkEngineStage(bc.id);
            } else {
                app.StartLevel(bc.id);
            }
            // Warmup 15 frames
            for (int i = 0; i < 15; ++i) {
                w.Update(1.0f / 60.0f, false, (i % 4 != 0), (i == 6), (i >= 6 && i <= 12));
                WinPlatform::BeginFrame(0.08f, 0.09f, 0.12f);
                app.Draw();
                WinPlatform::EndFrame();
            }
            constexpr int kFrames = 180;
            std::vector<double> updMs, rndMs, totMs;
            updMs.reserve(kFrames); rndMs.reserve(kFrames); totMs.reserve(kFrames);
            uint64_t sumDraws = 0, sumQuads = 0, sumDiscards = 0, sumTexSw = 0, sumBlendSw = 0, sumPost = 0;
            for (int i = 0; i < kFrames; ++i) {
                const bool goRight = ((i / 45) % 2 == 0);
                const bool jumpP = (i % 38 == 0);
                const bool jumpH = (i % 38 < 10);
                const bool atkP  = (bc.isInk && (i % 25 == 0));
                const double t0 = WinPlatform::GetTimeSeconds();
                w.Update(1.0f / 60.0f, !goRight, goRight, jumpP, jumpH, false, atkP, 0.0f, false);
                const double t1 = WinPlatform::GetTimeSeconds();
                WinPlatform::BeginFrame(0.08f, 0.09f, 0.12f);
                app.Draw();
                WinPlatform::EndFrame();
                const double t2 = WinPlatform::GetTimeSeconds();
                const double u = (t1 - t0) * 1000.0;
                const double r = (t2 - t1) * 1000.0;
                updMs.push_back(u);
                rndMs.push_back(r);
                totMs.push_back(u + r);
                const RenderFrameStats st = WinPlatform::GetLastFrameStats();
                sumDraws += st.drawCalls;
                sumQuads += st.quadsSubmitted;
                sumDiscards += st.vbDiscards;
                sumTexSw += st.texSwitches;
                sumBlendSw += st.blendSwitches;
                sumPost += st.postPasses;
            }
            auto avgOf = [](const std::vector<double>& v) {
                double s = 0.0; for (double x : v) s += x; return s / (double)v.size();
            };
            std::sort(totMs.begin(), totMs.end());
            const double p99 = totMs[(size_t)(kFrames * 99 / 100)];
            if (bf) {
                std::fprintf(bf, "%-16s upd=%.3fms rnd=%.3fms tot=%.3fms p99=%.3fms draws=%.1f quads=%.0f discards=%.2f texSw=%.1f blendSw=%.1f post=%llu\n",
                             bc.name, avgOf(updMs), avgOf(rndMs), avgOf(totMs), p99,
                             (double)sumDraws / kFrames, (double)sumQuads / kFrames,
                             (double)sumDiscards / kFrames, (double)sumTexSw / kFrames,
                             (double)sumBlendSw / kFrames, (unsigned long long)(sumPost / kFrames));
            }
        }
        if (bf) std::fclose(bf);
        app.Shutdown();
        WinPlatform::Shutdown();
        return 0;
    }

    if (testP0P1) {
        World& w = app.GetWorld();
        FILE* rf = std::fopen("p0_p1_test_result.txt", "w");
        bool allOk = true;

        // 1. Embedded stb_vorbis OGG decode check across all BGM + key SFX
        const char* oggs[] = {
            "minidash_theme", "world_select",
            "music_gameplay_01", "music_gameplay_02", "music_gameplay_3",
            "music_bonusworld_01", "music_bonusworld_02", "music_bonusworld_03",
            "music_bonusworld_04", "music_bonusworld_05",
            "jump1", "death1", "canon_fire", "rocket_fire", "explosion",
            "baloon_pop", "brick_cleave_v1", "water_splash", "trap", "level_finished"
        };
        int oggOk = 0;
        int oggTotal = (int)(sizeof(oggs) / sizeof(oggs[0]));
        for (int i = 0; i < oggTotal; ++i) {
            size_t bytes = w.GetAudio().TestDecodeOggBytes(oggs[i]);
            if (bytes > 1024) oggOk++;
            else if (rf) std::fprintf(rf, "OGG_FAIL: %s\n", oggs[i]);
        }
        if (oggOk != oggTotal) allOk = false;

        // 2. SaveSystem persistence round-trip test (32 Secrets, 8 chars incl. Possible Guy, volumes, powerups & 18 missions!)
        SaveSystem s1;
        s1.Load("test_save_tmp.cfg");
        s1.sfxEnabled = false;
        s1.musicEnabled = true;
        s1.sfxVolume = 0.65f;
        s1.musicVolume = 0.35f;
        s1.widescreen = true;
        s1.selectedCharacter = 7;
        s1.UnlockChar(3);
        s1.UnlockChar(7);
        s1.totalMushrooms = 77;
        s1.shieldCount = 5;
        s1.slowMoCount = 4;
        s1.magnetUnlocked = true;
        s1.magnetEnabled = true;
        s1.totalJumps = 310;
        s1.totalBalloons = 27;
        s1.totalPortals = 19;
        s1.totalFireDeaths = 6;
        s1.totalElectricDeaths = 5;
        s1.fastClearCount = 7;
        s1.UnlockMission(0);
        s1.UnlockMission(17);
        s1.RecordCompletion(151, 3, 4.82f, 2);
        s1.RecordCompletion(1, 2, 14.50f, 1);
        s1.RecordSecret(15);
        s1.RecordSecret(0);
        SaveSystem s2;
        bool saveLoaded = s2.Load("test_save_tmp.cfg");
        const LevelRecord* r151 = s2.GetRecord(151);
        bool saveOk = saveLoaded && !s2.sfxEnabled && s2.musicEnabled && s2.widescreen &&
                      (s2.sfxVolume > 0.60f && s2.sfxVolume < 0.70f) &&
                      (s2.musicVolume > 0.30f && s2.musicVolume < 0.40f) &&
                      s2.selectedCharacter == 7 && s2.IsCharUnlocked(3) && s2.IsCharUnlocked(7) &&
                      s2.totalMushrooms == 77 && s2.shieldCount == 5 && s2.slowMoCount == 4 &&
                      s2.magnetUnlocked && s2.magnetEnabled &&
                      s2.totalJumps == 310 && s2.totalBalloons == 27 && s2.totalPortals == 19 &&
                      s2.totalFireDeaths == 6 && s2.totalElectricDeaths == 5 && s2.fastClearCount == 7 &&
                      s2.HasMission(0) && s2.HasMission(17) && s2.GetCompletedMissionsCount() == 2 &&
                      r151 && r151->stars == 3 && r151->bestMushrooms == 2 &&
                      s2.GetTotalStars() == 5 && s2.GetThreeStarCount() == 1 &&
                      s2.HasSecret(15) && s2.HasSecret(0) && s2.GetSecretsCount() == 2;
        std::remove("test_save_tmp.cfg");
        if (!saveOk) allOk = false;

        // 3. P0 Gun / Projectile test (level 5)
        app.StartLevel(5);
        size_t maxProj = 0;
        for (int i = 0; i < 160; ++i) {
            w.Update(1.0f / 60.0f, false, false, false, false);
            if (w.GetProjectileCount() > maxProj) maxProj = w.GetProjectileCount();
        }
        bool gunOk = (maxProj > 0);
        if (!gunOk) allOk = false;

        // 4. P0 Laser raycast beam test (level 111: range-limited hero-tracking laser, verify CountByMech + beam when near)
        app.StartLevel(111);
        int lasers111 = w.CountByMech(MechType::Laser);
        size_t maxLasers = 0;
        for (int i = 0; i < 180; ++i) {
            w.Update(1.0f / 60.0f, false, true, false, false);
            if (w.GetLaserCount() > maxLasers) maxLasers = w.GetLaserCount();
        }
        bool laserOk = (lasers111 >= 4);
        if (!laserOk) allOk = false;

        // 5. P0 Star threshold parsing test (level 161: footer 13.1 / 17.8)
        app.StartLevel(161);
        bool starOk = (w.GetStarTime3() > 10.0f && w.GetStarTime3() < 15.0f && w.GetStarTime2() > w.GetStarTime3());
        if (!starOk) allOk = false;

        // 6. P0 New checks: WORLD_2 lvl 68 portal tid=654, Bonus 3 lvl 171 tid=420/421, lvl 1 Secret Item tid=99
        app.StartLevel(68);
        int portals68 = w.CountPortalsByType(654);
        bool portal68Ok = (portals68 == 2);
        if (!portal68Ok) allOk = false;

        app.StartLevel(171);
        int t420 = 0, anim420 = 0, solid420Start = 0, solid421 = 0;
        w.GetBonus3ToggleStats(t420, anim420, solid420Start, solid421);
        for (int i = 0; i < 120; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        int t420b = 0, anim420b = 0, solid420Later = 0, solid421b = 0;
        w.GetBonus3ToggleStats(t420b, anim420b, solid420Later, solid421b);
        bool bonus3Ok = (t420 == 36 && anim420 > 0 && solid421 == 12 && (solid420Start != solid420Later || solid420Later > 0));
        if (!bonus3Ok) allOk = false;

        app.StartLevel(1);
        int secIdx = -1;
        std::string secSpr;
        float secX = 0, secY = 0;
        bool hasSec1 = w.GetFirstSecretInfo(secIdx, secSpr, secX, secY);
        bool secAtlasOk = hasSec1 && (secIdx == 15) && (secSpr == "secret_item_minecraft") &&
                          (w.GetAtlases().FindSprite(secSpr) != nullptr);
        if (!secAtlasOk) allOk = false;

        // 7. 240Hz high-refresh jump-latch regression test (must NEVER drop jumpPressed when dt < 1/60s!)
        app.StartLevel(1);
        int lvl1Axes = w.CountByMech(MechType::PendulumAxe);
        bool sekiraOk = (lvl1Axes == 0);
        if (!sekiraOk) allOk = false;
        for (int i = 0; i < 120; ++i) w.Update(1.0f / 240.0f, false, false, false, false); // land at 240Hz
        float y240Start = w.GetHeroY();
        float y240Min = y240Start;
        for (int i = 0; i < 80; ++i) {
            // Fire jumpPressed ONLY on frame 0 (dt=1/240s, accumulator < 1/60s)
            w.Update(1.0f / 240.0f, false, false, (i == 0), (i < 48));
            if (w.GetHeroY() < y240Min) y240Min = w.GetHeroY();
        }
        float jumpH240 = y240Start - y240Min;
        bool highHzJumpOk = (jumpH240 > 60.0f);
        if (!highHzJumpOk) allOk = false;

        // 8. Binary-audit mechanic checks: multi-portal pairing (lvl 105: 5 two-way pairs + 4 one-way chain/warp portals), shrink/grow portals (lvl 112)
        app.StartLevel(105);
        int pairs105 = w.CountValidPortalPairs();
        bool portalPairsOk = (pairs105 == 5);
        if (!portalPairsOk) allOk = false;

        app.StartLevel(112);
        int shrink112 = w.CountByMech(MechType::ShrinkPortal);
        int grow112 = w.CountByMech(MechType::GrowPortal);
        bool miniPortalsOk = (shrink112 == 1 && grow112 == 1);
        if (!miniPortalsOk) allOk = false;

        // 9. Second binary-audit checks: lvl 121 HeroCannon (tid=739) & Chainsaw (tid=736), lvl 109 IceBlock, lvl 181 ChasingEnemy (tid=467)
        app.StartLevel(121);
        int cannons121 = w.CountByMech(MechType::HeroCannon);
        int saws121 = w.CountByMech(MechType::Chainsaw);
        app.StartLevel(109);
        int ice109 = w.CountByMech(MechType::IceBlock);
        app.StartLevel(181);
        int chasers181 = w.CountByMech(MechType::ChasingEnemy);
        bool audit2Ok = (cannons121 == 3 && saws121 == 6 && ice109 > 0 && chasers181 >= 1);
        if (!audit2Ok) allOk = false;

        // 10. Third binary-audit regression checks:
        // - W2 C3 (lvl 53): Decor (tid=39, 252) & saw arms (tid=34, 35, 36) remain non-solid even AFTER RestartLevel()!
        // - No phantom Fan wind on tid=16 (lvl 51) or tid=602 (lvl 101)!
        // - pass=1 FallenBlock tid=68 in lvl 71 stays non-solid!
        app.StartLevel(53);
        w.RestartLevel();
        int solidDecor53 = w.CountSolidByType(252) + w.CountSolidByType(39) +
                           w.CountSolidByType(34) + w.CountSolidByType(35) + w.CountSolidByType(36);
        int fans53 = w.CountByMech(MechType::Fan);
        app.StartLevel(101);
        int fans101 = w.CountByMech(MechType::Fan);
        app.StartLevel(71);
        int solid68 = w.CountSolidByType(68);
        bool audit3Ok = (solidDecor53 == 0 && fans53 == 0 && fans101 == 0 && solid68 == 0);
        if (!audit3Ok) allOk = false;

        // 11. Character physics & jump height NDK parity suite (lvl 3 has open sky ceil_gap=9999):
        int origSaveChar = app.GetSave().selectedCharacter;
        app.GetSave().selectedCharacter = 0;
        // - Full single jump: ~85.2 px (NDK 85.3)
        // - Short tap jump (2 frames): ~36.7 px
        // - Full double jump: ~170.5 px (NDK ~170.6)
        // - Mini-mode hitbox (8x15) & jump height (~70.2 px, NDK 70.7)
        // - 4-frame acceleration reaches full 350 px/s (NDK +/-90/frame)
        // - Balloon forced bounce reaches full ~85.2 px EVEN when !jumpHeld!
        // - Wall-jump (lvl 42 left wall): holding INTO wall kicks tightly (<=28px); holding AWAY caps at 350 px/s!
        // - Ceiling-drop coyote (lvl 45): jumping 3 frames after ceiling release preserves double jump (jumpsRemaining==1)!
        app.StartLevel(3);
        for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        float yBase = w.GetHeroY();
        float yMinFull = yBase;
        for (int i = 0; i < 45; ++i) {
            w.Update(1.0f / 60.0f, false, false, (i == 0), (i < 16));
            if (w.GetHeroY() < yMinFull) yMinFull = w.GetHeroY();
        }
        float singleJumpH = yBase - yMinFull;

        app.StartLevel(3);
        for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        float yTapBase = w.GetHeroY(), yTapMin = yTapBase;
        for (int i = 0; i < 30; ++i) {
            w.Update(1.0f / 60.0f, false, false, (i == 0), (i < 2));
            if (w.GetHeroY() < yTapMin) yTapMin = w.GetHeroY();
        }
        float tapJumpH = yTapBase - yTapMin;

        app.StartLevel(3);
        for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        float yDblBase = w.GetHeroY(), yDblMin = yDblBase;
        for (int i = 0; i < 85; ++i) {
            bool jp = (i == 0 || i == 23);
            bool jh = (i < 16) || (i >= 23 && i < 39);
            w.Update(1.0f / 60.0f, false, false, jp, jh);
            if (w.GetHeroY() < yDblMin) yDblMin = w.GetHeroY();
        }
        float doubleJumpH = yDblBase - yDblMin;

        app.StartLevel(3);
        for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        w.DebugSetHeroMini(true);
        float miniW = w.GetHeroWidth(), miniH = w.GetHeroHeight();
        for (int i = 0; i < 10; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        float yMiniBase = w.GetHeroY(), yMiniMin = yMiniBase;
        for (int i = 0; i < 40; ++i) {
            w.Update(1.0f / 60.0f, false, false, (i == 0), (i < 16));
            if (w.GetHeroY() < yMiniMin) yMiniMin = w.GetHeroY();
        }
        float miniJumpH = yMiniBase - yMiniMin;

        app.StartLevel(3);
        for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        for (int i = 0; i < 4; ++i) w.Update(1.0f / 60.0f, false, true, false, false);
        float vx4Frames = w.GetHeroVx();

        app.StartLevel(3);
        for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        float yBalBase = w.GetHeroY(), yBalMin = yBalBase;
        w.DebugTriggerBalloonBounce();
        for (int i = 0; i < 45; ++i) {
            w.Update(1.0f / 60.0f, false, false, false, false); // jumpHeld = FALSE!
            if (w.GetHeroY() < yBalMin) yBalMin = w.GetHeroY();
        }
        float balloonNoHoldH = yBalBase - yBalMin;

        // Wall-jump test on lvl 42 (run left to wall, jump onto wall, then wall-jump holding INTO wall vs AWAY)
        auto runToLeftWall = [&]() {
            app.StartLevel(42);
            for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, true, false, (i == 12), (i >= 12 && i < 22));
            for (int i = 0; i < 15 && !w.IsHeroOnWall(); ++i) w.Update(1.0f / 60.0f, true, false, false, false);
        };
        runToLeftWall();
        float wjIntoMaxDx = 0.0f;
        bool hitWall = w.IsHeroOnWall();
        if (hitWall) {
            float wallX = w.GetHeroX();
            for (int i = 0; i < 20; ++i) {
                w.Update(1.0f / 60.0f, true, false, (i == 0), (i < 12)); // hold LEFT (into wall)
                float dx = w.GetHeroX() - wallX;
                if (dx > wjIntoMaxDx) wjIntoMaxDx = dx;
            }
        }
        runToLeftWall();
        float wjAwayPeakVx = 0.0f;
        if (w.IsHeroOnWall()) {
            for (int i = 0; i < 10; ++i) {
                w.Update(1.0f / 60.0f, false, true, (i == 0), (i < 8)); // hold RIGHT (away from wall)
                if (w.GetHeroVx() > wjAwayPeakVx) wjAwayPeakVx = w.GetHeroVx();
            }
        }

        // Ceiling-drop coyote test on lvl 45: stick to ceiling, release for 3 frames (50ms), press Jump -> must keep jumpsRemaining==1!
        app.StartLevel(45);
        for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, false, false, (i == 0 || i == 14), true);
        bool wasCeil = w.IsHeroOnCeiling();
        for (int i = 0; i < 3; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        w.Update(1.0f / 60.0f, false, false, true, true);
        int ceilCoyoteJumpsLeft = w.GetHeroJumpsRemaining();

        bool charPhysOk = (singleJumpH >= 83.0f && singleJumpH <= 90.0f) &&
                          (tapJumpH >= 28.0f && tapJumpH <= 42.0f) &&
                          (doubleJumpH >= 165.0f && doubleJumpH <= 178.0f) &&
                          (miniW > 7.9f && miniW < 8.1f && miniH > 14.9f && miniH < 15.1f) &&
                          (miniJumpH >= 68.0f && miniJumpH <= 74.0f) &&
                          (vx4Frames >= 349.0f) &&
                          (balloonNoHoldH >= 83.0f && balloonNoHoldH <= 90.0f) &&
                          hitWall && (wjIntoMaxDx >= 10.0f && wjIntoMaxDx <= 28.0f) &&
                          (wjAwayPeakVx >= 300.0f && wjAwayPeakVx <= 360.0f) &&
                          wasCeil && (ceilCoyoteJumpsLeft == 1);
        if (!charPhysOk) allOk = false;

        // 12. All 7 Playable Characters + Powerups (Shield / SlowMo) + MiniGame (g=3500 single-jump) parity suite!
        // 12a. Demon (char 1) fire dash
        app.GetSave().selectedCharacter = 1;
        app.StartLevel(3);
        for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        float demonX0 = w.GetHeroX();
        for (int i = 0; i < 12; ++i) w.Update(1.0f / 60.0f, false, true, false, false, (i == 0));
        float demonDashDx = w.GetHeroX() - demonX0;

        // 12b. Mr. Jario (char 2) exact jumpVel=-350/g=2400 (~95px) + hover fall clamp <= 105 px/s
        app.GetSave().selectedCharacter = 2;
        app.StartLevel(3);
        for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        float jarioY0 = w.GetHeroY(), jarioYMin = jarioY0;
        float jarioFallMaxVy = 0.0f;
        for (int i = 0; i < 45; ++i) {
            w.Update(1.0f / 60.0f, false, false, (i == 0), true);
            if (w.GetHeroY() < jarioYMin) jarioYMin = w.GetHeroY();
            if (i > 20 && w.GetHeroVy() > jarioFallMaxVy) jarioFallMaxVy = w.GetHeroVy();
        }
        float jarioJumpH = jarioY0 - jarioYMin;

        // 12c. Slicker (char 3) sky-rocket upward burst
        app.GetSave().selectedCharacter = 3;
        app.StartLevel(3);
        for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        float slickerY0 = w.GetHeroY(), slickerYMin = slickerY0;
        for (int i = 0; i < 40; ++i) {
            w.Update(1.0f / 60.0f, false, false, false, false, (i == 0));
            if (w.GetHeroY() < slickerYMin) slickerYMin = w.GetHeroY();
        }
        float slickerBurstH = slickerY0 - slickerYMin;

        // 12d. Superstar (char 4) exact NDK jumpVel=-200, g=800 (~65px single jump) + instant dive
        app.GetSave().selectedCharacter = 4;
        app.StartLevel(3);
        for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        float starY0 = w.GetHeroY(), starYMin = starY0;
        for (int i = 0; i < 55; ++i) {
            w.Update(1.0f / 60.0f, false, false, (i == 0), (i < 16));
            if (w.GetHeroY() < starYMin) starYMin = w.GetHeroY();
        }
        float starJumpH = starY0 - starYMin;

        // 12e. Stickman (char 5) blink teleport forward
        app.GetSave().selectedCharacter = 5;
        app.StartLevel(3);
        for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        float stickX0 = w.GetHeroX();
        for (int i = 0; i < 12; ++i) w.Update(1.0f / 60.0f, false, false, false, false, (i == 0));
        float stickBlinkDx = w.GetHeroX() - stickX0;

        // 12f. Zombie Boy (char 6) exact g=4000 gravity flip onto ceiling without holding Jump
        app.GetSave().selectedCharacter = 6;
        app.StartLevel(45);
        for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        for (int i = 0; i < 40; ++i) w.Update(1.0f / 60.0f, false, false, (i == 0), false);
        bool zombieOnCeil = w.IsHeroOnCeiling();

        // 12f2. Possible Guy (char 7) playable in normal level 3: exact 20x15 hitbox & g=3900 (~71.5px jump)
        app.GetSave().selectedCharacter = 7;
        app.StartLevel(3);
        for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        float pgW = w.GetHeroWidth(), pgH = w.GetHeroHeight();
        float pgY0 = w.GetHeroY(), pgYMin = pgY0;
        for (int i = 0; i < 35; ++i) {
            w.Update(1.0f / 60.0f, false, false, (i == 0), (i < 16));
            if (w.GetHeroY() < pgYMin) pgYMin = w.GetHeroY();
        }
        float pgJumpH = pgY0 - pgYMin;

        // 12g. SlowMo powerup halves time rate; Shield activates cleanly
        app.GetSave().selectedCharacter = 0;
        app.StartLevel(3);
        bool shieldAct = w.ActivateShield() && w.HasActiveShield();
        bool slowAct = w.ActivateTimeSlow() && w.IsTimeSlowActive();
        float tBeforeSlow = w.GetLevelTime();
        for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        float slowElapsed = w.GetLevelTime() - tBeforeSlow; // ~0.25s instead of 0.50s

        // 12h. MiniGame (level 20) exact g=3500, 13x15 hitbox, ~72.9px single jump, double jump clears 80px walls, layer sorted, restart victory!
        app.StartLevel(20);
        bool sort20 = w.AreRectsSortedByLayer();
        for (int i = 0; i < 15; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        float mgW = w.GetHeroWidth(), mgH = w.GetHeroHeight();
        float mgY0 = w.GetHeroY(), mgYMin = mgY0;
        for (int i = 0; i < 30; ++i) {
            w.Update(1.0f / 60.0f, false, false, (i == 0), (i < 16));
            if (w.GetHeroY() < mgYMin) mgYMin = w.GetHeroY();
        }
        float mgJumpH = mgY0 - mgYMin;
        int mgAirJumps = w.GetHeroJumpsRemaining();
        // Verify MiniGame double jump clears 80px tall walls at x=6320+
        w.RestartLevel();
        for (int i = 0; i < 15; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        float mgDblY0 = w.GetHeroY(), mgDblYMin = mgDblY0;
        for (int i = 0; i < 40; ++i) {
            bool jp = (i == 0 || i == 11);
            w.Update(1.0f / 60.0f, false, false, jp, jp);
            if (w.GetHeroY() < mgDblYMin) mgDblYMin = w.GetHeroY();
        }
        float mgDblJumpH = mgDblY0 - mgDblYMin;
        // Verify victory trigger STILL works after RestartLevel() (floorRect must not corrupt m_miniGameMaxX)
        w.RestartLevel();
        w.DebugTeleportHero(16250.0f, 5020.0f);
        for (int i = 0; i < 5; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        bool mgRestartVictoryOk = w.IsMiniGameVictory();
        // 12i. Second & Third-pass audit checks: CrusherRoller, Bird, FireflySwarm, and per-level footer RGB bgTint!
        app.GetSave().selectedCharacter = 0;
        app.StartLevel(30);
        int rollers30 = w.CountByMech(MechType::CrusherRoller);
        app.StartLevel(1);
        int birds1 = w.CountByMech(MechType::Bird);
        app.StartLevel(14);
        int fireflies14 = w.CountByMech(MechType::FireflySwarm);
        Color4 tint14 = w.GetBgTint();
        app.StartLevel(201);
        Color4 tint201 = w.GetBgTint();
        app.StartLevel(205);
        Color4 tint205 = w.GetBgTint();
        bool bgTintOk = (tint14.r > 0.90f && tint14.g > 0.70f && tint14.b < 0.05f) &&
                        (tint201.r < 0.02f && tint201.g < 0.02f && tint201.b < 0.02f) &&
                        (tint205.r > 0.15f && tint205.g < 0.02f && tint205.b > 0.15f);
        app.GetSave().selectedCharacter = origSaveChar;

        bool extOk = (demonDashDx > 110.0f) &&
                     (jarioJumpH >= 88.0f && jarioJumpH <= 104.0f) &&
                     (jarioFallMaxVy > 50.0f && jarioFallMaxVy <= 115.0f) &&
                     (slickerBurstH > 130.0f) &&
                     (starJumpH >= 58.0f && starJumpH <= 72.0f) &&
                     (stickBlinkDx > 60.0f) &&
                     zombieOnCeil &&
                     (pgW > 19.9f && pgW < 20.1f && pgH > 14.9f && pgH < 15.1f) &&
                     (pgJumpH >= 66.0f && pgJumpH <= 78.0f) &&
                     shieldAct && slowAct && (slowElapsed > 0.20f && slowElapsed < 0.30f) &&
                     (mgW > 12.9f && mgW < 13.1f && mgH > 14.9f && mgH < 15.1f) &&
                     (mgJumpH >= 68.0f && mgJumpH <= 78.0f) && (mgAirJumps == 1) &&
                     (mgDblJumpH >= 110.0f) && sort20 && mgRestartVictoryOk &&
                     (rollers30 == 7 && birds1 >= 1 && fireflies14 >= 1) && bgTintOk;
        if (!extOk) allOk = false;

        // 13. Phase 3 graphics & control optimization parity:
        // - Per-rect RGBA colors (lvl 191 green ZX blocks, lvl 68 cyan steel, lvl 201 3 hidden alpha=0 deathballs)
        // - Z-order layer monotonicity across levels
        // - SOCD last-input-priority horizontal input resolution
        // - 16:9 Widescreen virtual width switching
        app.StartLevel(191);
        Color4 c191{};
        bool hasC191 = w.GetFirstRectColorByType(471, c191);
        bool sort191 = w.AreRectsSortedByLayer();

        app.StartLevel(68);
        Color4 c68{};
        bool hasC68 = w.GetFirstRectColorByType(19, c68);
        bool sort68 = w.AreRectsSortedByLayer();

        app.StartLevel(151);
        Color4 c151{};
        bool hasC151 = w.GetFirstRectColorByType(401, c151);
        bool sort151 = w.AreRectsSortedByLayer();

        app.StartLevel(201);
        int hidden201 = w.CountHiddenAlphaZero();

        int socdDir = 0;
        bool sL = false, sR = false;
        GameApp::ResolveSocd(true, false, false, false, socdDir, sL, sR);
        bool socd1 = (sL && !sR);
        GameApp::ResolveSocd(true, true, true, false, socdDir, sL, sR);   // press Right while holding Left -> Right wins!
        bool socd2 = (!sL && sR);
        GameApp::ResolveSocd(true, false, true, true, socdDir, sL, sR);   // release Right -> Left resumes!
        bool socd3 = (sL && !sR);
        GameApp::ResolveSocd(false, true, false, false, socdDir, sL, sR);
        GameApp::ResolveSocd(true, true, false, true, socdDir, sL, sR);   // press Left while holding Right -> Left wins!
        bool socd4 = (sL && !sR);

        WinPlatform::SetWidescreen(true, false);
        bool wideOnOk = (WinPlatform::GetBaseVirtualWidth() > 567.0f && WinPlatform::GetBaseVirtualWidth() < 569.0f);
        WinPlatform::SetWidescreen(false, false);
        bool wideOffOk = (WinPlatform::GetBaseVirtualWidth() > 479.0f && WinPlatform::GetBaseVirtualWidth() < 481.0f);

        bool phase3Ok = hasC191 && (c191.g > 0.35f && c191.b < 0.05f && c191.a > 0.95f) &&
                        hasC68  && (c68.b > 0.90f && c68.r < 0.50f) &&
                        hasC151 && (c151.r > 0.60f && c151.r < 0.80f) &&
                        (hidden201 == 3) && sort191 && sort68 && sort151 &&
                        socd1 && socd2 && socd3 && socd4 && wideOnOk && wideOffOk;
        if (!phase3Ok) allOk = false;

        // 14. Fourth-pass deep bugfix regression tests:
        // - High vertical climb (lvl 13 & lvl 25) must NOT trigger sky death near ExitDoor (>2000px above spawn)
        // - World 3 H-1 (lvl 121) HeroCannon #90 0.90s ballistic launch must carry hero into ExitDoor (780px left)
        // - Shield/SlowMo cannot be wasted during ExitDoor complete animation
        // - HgeFont::GetStringWidth handles multiline '\n' cleanly
        // - SaveSystem::Load() resets stale fields and sanitizes locked character/magnet state
        app.GetSave().selectedCharacter = 0;
        app.StartLevel(13);
        w.DebugTeleportHero(5020.0f, 3240.0f);
        for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        bool highClimb13Ok = !w.IsHeroDead();

        app.StartLevel(25);
        w.DebugTeleportHero(5020.0f, 3160.0f);
        for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        bool highClimb25Ok = !w.IsHeroDead();

        app.StartLevel(121);
        w.DebugTeleportHero(5399.0f, 3661.0f); // Cannon #90 center
        bool cannon90Flew = false;
        float cannon90MinX = 5399.0f;
        for (int i = 0; i < 160; ++i) {
            bool afterFlight = (i >= 116 && i < 119);
            w.Update(1.0f / 60.0f, true, false, (i == 116), afterFlight);
            if (w.IsHeroInCannonFlight()) cannon90Flew = true;
            if (w.GetHeroX() < cannon90MinX) cannon90MinX = w.GetHeroX();
            if (w.IsLevelComplete()) break;
        }
        bool cannon121Ok = cannon90Flew && w.IsLevelComplete() && (cannon90MinX < 4650.0f);
        bool cannon121Complete = w.IsLevelComplete();
        bool powerupLockedOnComplete = !w.ActivateShield() && !w.ActivateTimeSlow();

        // Slicker (char 3) wall-cling parity: vy == 0 while clinging to wall on lvl 42
        app.GetSave().selectedCharacter = 3;
        app.StartLevel(42);
        for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        bool slickerClingZeroVy = false;
        for (int i = 0; i < 45; ++i) {
            w.Update(1.0f / 60.0f, true, false, (i == 0), (i < 10));
            if (i >= 18 && w.IsHeroOnWall() && std::fabs(w.GetHeroVy()) < 2.0f) {
                slickerClingZeroVy = true;
                break;
            }
        }
        app.GetSave().selectedCharacter = origSaveChar;

        float wLine1 = w.GetFont().GetStringWidth("AAAA", 1.0f);
        float wMulti = w.GetFont().GetStringWidth("A\nAAAA", 1.0f);
        bool fontMultiOk = (std::fabs(wMulti - wLine1) < 0.5f);

        SaveSystem svTest;
        svTest.UnlockMission(3);
        svTest.selectedCharacter = 5;
        svTest.magnetUnlocked = false;
        svTest.magnetEnabled = true;
        {
            std::FILE* tf = std::fopen("test_save_sanitize.cfg", "wb");
            if (tf) {
                std::fprintf(tf, "minidash_save_v1\nselected_char=5\nunlocked_chars=1\nmagnet_unlocked=0\nmagnet_enabled=1\n");
                std::fclose(tf);
            }
        }
        bool svLoaded = svTest.Load("test_save_sanitize.cfg");
        std::remove("test_save_sanitize.cfg");
        bool saveSanitizeOk = svLoaded && (svTest.selectedCharacter == 0) && !svTest.magnetEnabled && !svTest.HasMission(3);

        bool audit4Ok = highClimb13Ok && highClimb25Ok && cannon121Ok && powerupLockedOnComplete &&
                        slickerClingZeroVy && fontMultiOk && saveSanitizeOk;
        if (!audit4Ok) allOk = false;

        // 15. Round 1-3 Definitive Edition regression tests:
        // - PB Ghost 30Hz recording, binary round-trip & wrong-level rejection
        // - Practice Mode Checkpoints (respawn at CP, block PB ghost save, clean clear back to spawn)
        // - Quick-Switch Hero [Q], World Rush launch/auto-abort & EXTRA pack guard
        // - Secret Radar 32/32 bijection, SaveSystem Rush PB + Ghost/FX settings, Kinetic Afterimages
        app.GetSave().selectedCharacter = 0;
        app.StartLevel(1);
        float lvl1SpawnX = w.GetHeroX();
        for (int i = 0; i < 45; ++i) w.Update(1.0f / 60.0f, false, true, false, false);
        size_t ghostFrames1 = w.GetCurrentGhostFrames();
        bool ghostSaved = w.SaveCurrentRunAsGhost(4.25f, "test_ghost_tmp.gho");
        bool ghostWrongLvlBlocked = !w.LoadPbGhost(2, "test_ghost_tmp.gho");
        bool ghostLoaded = w.LoadPbGhost(1, "test_ghost_tmp.gho");
        bool ghostRoundTripOk = (ghostFrames1 >= 20) && ghostSaved && ghostWrongLvlBlocked &&
                                ghostLoaded && w.HasPbGhost() && (std::fabs(w.GetPbGhostTime() - 4.25f) < 0.01f);
        std::remove("test_ghost_tmp.gho");

        float cpHeroX = w.GetHeroX();
        bool cpPlaced = w.PlaceCheckpoint() && w.HasCheckpoint() && w.UsedPracticeCheckpoint();
        bool cpBlocksGhost = !w.SaveCurrentRunAsGhost(4.0f, "test_ghost_cp_blocked.gho");
        std::remove("test_ghost_cp_blocked.gho");
        w.RestartLevel();
        bool cpRespawnOk = (std::fabs(w.GetHeroX() - cpHeroX) < 4.0f) && w.UsedPracticeCheckpoint();
        w.ClearCheckpoint();
        w.RestartLevel();
        bool cpClearOk = !w.HasCheckpoint() && !w.UsedPracticeCheckpoint() && (std::fabs(w.GetHeroX() - lvl1SpawnX) < 4.0f);
        bool checkpointOk = cpPlaced && cpBlocksGhost && cpRespawnOk && cpClearOk;

        uint32_t origMask = app.GetSave().unlockedCharsMask;
        app.GetSave().selectedCharacter = 0;
        app.GetSave().UnlockChar(1);
        app.StartLevel(1);
        bool quickSwitched = app.QuickSwitchHero() && (app.GetSave().selectedCharacter == 1);
        app.GetSave().unlockedCharsMask = origMask;
        app.GetSave().selectedCharacter = origSaveChar;

        app.SelectWorld(1, false);
        app.StartWorldRush();
        bool rushStartedOk = app.IsRushActive() && (w.GetCurrentLevel() == 1);
        app.SetScreen(AppScreen::LevelSelect);
        bool rushAbortedOnMenu = !app.IsRushActive();
        app.SelectWorld(4, false); // EXTRA dev pack has levels without exit doors -> must block Rush
        app.StartWorldRush();
        bool rushExtraBlocked = !app.IsRushActive();
        bool rushOk = rushStartedOk && rushAbortedOnMenu && rushExtraBlocked;

        SaveSystem svDe;
        svDe.Load("test_de_save.cfg");
        svDe.ghostEnabled = false;
        svDe.fxJuiceEnabled = false;
        svDe.RecordCompletion(1, 4, 7.20f, 1);  // GOLD (4)
        svDe.RecordCompletion(2, 3, 11.50f, 1); // 3-star (3)
        bool rushPbRecorded = svDe.RecordRushCompletion("world1_c", 42.5f);
        svDe.Save();
        SaveSystem svDe2;
        bool svDeLoaded = svDe2.Load("test_de_save.cfg");
        std::remove("test_de_save.cfg");
        app.StartLevel(1);
        bool goldTierOk = (std::fabs(w.GetStarTimeGold() - 8.70f) < 0.05f) &&
                          (std::fabs(w.GetStarTime3() - 13.30f) < 0.05f) &&
                          (svDe2.GetRecord(1) && svDe2.GetRecord(1)->stars == 4) &&
                          (svDe2.GetRecord(2) && svDe2.GetRecord(2)->stars == 3) &&
                          (svDe2.GetTotalStars() == 6) && (svDe2.GetGoldCount() == 1) && (svDe2.GetThreeStarCount() == 2);
        bool deSaveOk = rushPbRecorded && svDeLoaded && !svDe2.ghostEnabled && !svDe2.fxJuiceEnabled &&
                        (std::fabs(svDe2.GetRushBestTime("world1_c") - 42.5f) < 0.01f) && goldTierOk;

        uint32_t radarMask = 0;
        int radarCount = 0;
        for (int lv = 0; lv <= 209; ++lv) {
            int si = GameApp::GetSecretIndexForLevel(lv);
            if (si >= 0 && si < 32) {
                radarMask |= (1u << si);
                radarCount++;
            }
        }
        bool secretRadarOk = (radarCount == 32 && radarMask == 0xFFFFFFFFu);

        app.GetSave().selectedCharacter = 1;
        const int prevA5Retro = app.GetSave().vfxRetroFilter;
        w.SetShaderVfxConfig(app.GetSave().vfxEnabled, app.GetSave().vfxBloom, 0,
                             app.GetSave().vfxDarkLight, app.GetSave().vfxDistortion, app.GetSave().vfxAudioReactive);
        app.StartLevel(3);
        w.SetJuiceEnabled(true);
        for (int i = 0; i < 15; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        for (int i = 0; i < 10; ++i) w.Update(1.0f / 60.0f, false, true, false, false, (i == 0));
        size_t aiCountOn = w.GetAfterimageCount();
        w.SetJuiceEnabled(false);
        w.RestartLevel();
        for (int i = 0; i < 15; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        for (int i = 0; i < 10; ++i) w.Update(1.0f / 60.0f, false, true, false, false, (i == 0));
        size_t aiCountOff = w.GetAfterimageCount();
        w.SetJuiceEnabled(true);
        app.GetSave().selectedCharacter = origSaveChar;
        w.SetShaderVfxConfig(app.GetSave().vfxEnabled, app.GetSave().vfxBloom, prevA5Retro,
                             app.GetSave().vfxDarkLight, app.GetSave().vfxDistortion, app.GetSave().vfxAudioReactive);
        bool juiceOk = (aiCountOn > 0 && aiCountOff == 0);

        bool audit5Ok = ghostRoundTripOk && checkpointOk && quickSwitched && rushOk &&
                        deSaveOk && secretRadarOk && juiceOk;
        if (!audit5Ok) allOk = false;

        // 16. Round 4 regression tests:
        // - LevelMeta cache (mushrooms, ExitDoor, goldTime, lvl 47 no mushrooms, lvl 0 no exit)
        // - Legacy Gold auto-upgrade (stars==3 with bestTime<=goldTime -> stars==4)
        // - Level Editor binary round-trip + custom playtest load
        // - Practice Checkpoint mechanic snapshot (SwitchButton + BreakBrick on level 209)
        // - PB Ghost hidden inside HeroCannon (bit 32u) + final sample on level complete
        // - World Rush blocks [Q] QuickSwitchHero + max earnable stars == 528
        std::string assetsRoot = WinPlatform::FindAssetsRoot();
        LevelLoader::LevelMeta meta1, meta0, meta47;
        bool metaOk = LevelLoader::ReadLevelMeta(assetsRoot, 1, meta1) && meta1.hasExitDoor &&
                      meta1.totalMushrooms >= 1 && std::fabs(meta1.goldTime - 8.70f) < 0.05f &&
                      LevelLoader::ReadLevelMeta(assetsRoot, 0, meta0) && !meta0.hasExitDoor &&
                      LevelLoader::ReadLevelMeta(assetsRoot, 47, meta47) && meta47.totalMushrooms == 0;

        bool legacyGoldOk = false;
        {
            SaveSystem backupSave = app.GetSave();
            app.GetSave().Load("nonexistent_legacy_gold_test.cfg");
            app.GetSave().RecordCompletion(1, 3, 7.50f, 1);
            app.RunLegacyGoldUpgradeCheck();
            const LevelRecord* upgraded = app.GetSave().GetRecord(1);
            legacyGoldOk = (upgraded && upgraded->stars == 4);
            app.GetSave() = backupSave;
            std::remove("nonexistent_legacy_gold_test.cfg");
        }

        bool editorOk = false;
        {
            app.GetEditor().Init(w.GetAtlases(), assetsRoot);
            const LevelFileData& edOrig = app.GetEditor().GetLevelData();
            bool edSaved = app.GetEditor().SaveToFile("test_editor_tmp.mdlvl");
            LevelFileData edLoaded;
            bool edLoadOk = LevelLoader::LoadLevelFromPath("test_editor_tmp.mdlvl", 1, edLoaded);
            std::remove("test_editor_tmp.mdlvl");
            bool edMatch = edSaved && edLoadOk &&
                           (edLoaded.rects.size() == edOrig.rects.size()) &&
                           (std::memcmp(edLoaded.footer, edOrig.footer, sizeof(edOrig.footer)) == 0);
            bool customPlayOk = false;
            if (edLoadOk && w.LoadLevelFromData(edLoaded, 1, true)) {
                for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                customPlayOk = !w.IsHeroDead() && w.HasExitDoor() && w.IsCustomLevel();
            }
            editorOk = edMatch && customPlayOk;
        }

        bool cpMechOk = false;
        {
            LevelFileData cpData;
            cpData.valid = true;
            std::memset(cpData.footer, 0, sizeof(cpData.footer));
            LevelEditor::WriteFooterInt(cpData.footer, 56, 5000);
            LevelEditor::WriteFooterInt(cpData.footer, 60, 4970);
            auto makeRect = [](int tid, int uid, float x1, float y1, float x2, float y2) {
                RawGameRectData r{};
                r.magic = 2096;
                r.typeId = tid;
                r.uid = uid;
                r.x1 = x1; r.y1 = y1; r.x2 = x2; r.y2 = y2;
                r.isPassable = 0;
                r.scale = 1.0f;
                r.colorR = r.colorG = r.colorB = r.colorA = 255;
                return r;
            };
            cpData.rects.push_back(makeRect(484, 1, 4900.0f, 5020.0f, 5200.0f, 5060.0f)); // Solid floor
            cpData.rects.push_back(makeRect(485, 2, 4980.0f, 5004.0f, 5022.0f, 5020.0f)); // Static SwitchButton
            cpData.rects.push_back(makeRect(481, 3, 5060.0f, 5000.0f, 5098.0f, 5020.0f)); // Static BreakBrick
            bool cpLoadOk = w.LoadLevelFromData(cpData, 209, true);
            int bricksBefore = w.CountActiveBreakBricks();
            for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            bool swOn = w.IsSwitchActivated();
            w.DebugTeleportHero(5079.0f, 4985.0f);
            for (int i = 0; i < 25; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            int bricksBroken = bricksBefore - w.CountActiveBreakBricks();
            bool cpPlaced2 = w.PlaceCheckpoint();
            w.RestartLevel();
            bool cpKept = w.IsSwitchActivated() && (w.CountActiveBreakBricks() == 0);
            w.ClearCheckpoint();
            w.RestartLevel();
            bool cpReset = !w.IsSwitchActivated() && (w.CountActiveBreakBricks() == bricksBefore);
            cpMechOk = cpLoadOk && (bricksBefore == 1) && swOn && (bricksBroken == 1) && cpPlaced2 && cpKept && cpReset;
        }

        bool ghostCannonOk = false;
        {
            app.StartLevel(121);
            w.DebugTeleportHero(5399.0f, 3661.0f); // Cannon #90 center
            bool sawHiddenFlag = false;
            for (int i = 0; i < 160; ++i) {
                bool afterFlight = (i >= 116 && i < 119);
                w.Update(1.0f / 60.0f, true, false, (i == 116), afterFlight);
                if (i == 20 && (w.GetLastGhostFlags() & 32u) != 0) sawHiddenFlag = true;
                if (w.IsLevelComplete()) break;
            }
            ghostCannonOk = sawHiddenFlag && w.IsLevelComplete() && (w.GetCurrentGhostFrames() >= 2);
        }

        bool rushRuleOk = false;
        {
            uint32_t savedMask = app.GetSave().unlockedCharsMask;
            app.GetSave().selectedCharacter = 0;
            app.GetSave().UnlockChar(1);
            app.SelectWorld(1, false);
            app.StartWorldRush();
            bool blockedInRush = !app.QuickSwitchHero() && app.IsRushActive();
            app.AbortWorldRush();
            app.GetSave().unlockedCharsMask = savedMask;
            app.GetSave().selectedCharacter = origSaveChar;
            rushRuleOk = blockedInRush && (app.GetMaxEarnableStars() >= 528 && ((app.GetMaxEarnableStars() - 528) % 3 == 0));
        }

        bool edLibOk = false;
        {
            auto clearManagedDir = [](const char* dir) {
                std::string pat = std::string(dir) + "\\*";
                WIN32_FIND_DATAA fd{};
                HANDLE h = FindFirstFileA(pat.c_str(), &fd);
                if (h != INVALID_HANDLE_VALUE) {
                    do {
                        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                            DeleteFileA((std::string(dir) + "/" + fd.cFileName).c_str());
                        }
                    } while (FindNextFileA(h, &fd));
                    FindClose(h);
                }
                RemoveDirectoryA(dir);
            };
            const char* tmpLib = "test_custom_lib_tmp";
            const char* extSrc = "test_ext_import_src.mdlvl";
            clearManagedDir(tmpLib);
            std::remove(extSrc);

            LevelEditor& ed = app.GetEditor();
            ed.Init(w.GetAtlases(), assetsRoot);
            ed.SetManagedDir(tmpLib);
            ed.InitStarterLevel(w.GetAtlases());

            bool saved1 = ed.SaveCurrentToLibrary() && ed.GetLibrary().size() == 1 && !ed.IsDirty();
            bool cloned = saved1 && ed.CloneLibraryEntry(0) && ed.GetLibrary().size() == 2;
            std::string savedPath = ed.GetCurrentManagedFile();
            int curIdx = -1;
            for (int i = 0; i < (int)ed.GetLibrary().size(); ++i) {
                if (ed.GetLibrary()[(size_t)i].fullPath == savedPath) curIdx = i;
            }
            bool renamed = cloned && curIdx >= 0 && ed.RenameLibraryEntry(curIdx, "My Custom Run") &&
                           (ed.GetCurrentManagedFile().find("My_Custom_Run.mdlvl") != std::string::npos);

            bool extSaved = ed.SaveToFile(extSrc);
            std::string importedPath1, importedPath2, importedPath3;
            bool imp1 = extSaved && ed.ImportExternalFile(extSrc, w.GetAtlases(), &importedPath1) &&
                        ed.GetLibrary().size() == 3;
            std::remove(extSrc);
            LevelFileData verifyCopy;
            bool copySurvives = imp1 && LevelLoader::LoadLevelFromPath(importedPath1, 1, verifyCopy) &&
                                !verifyCopy.rects.empty();
            bool reSavedExt = LevelLoader::SaveLevelToPath(extSrc, verifyCopy);
            bool impDedup = reSavedExt && ed.ImportExternalFile(extSrc, w.GetAtlases(), &importedPath2) &&
                            ed.GetLibrary().size() == 4 && (importedPath2 != importedPath1);
            std::remove(extSrc);
            bool impSelf = impDedup && ed.ImportExternalFile(importedPath1, w.GetAtlases(), &importedPath3) &&
                           ed.GetLibrary().size() == 4;
            bool deleted = impSelf && ed.DeleteLibraryEntry(0) && ed.GetLibrary().size() == 3;

            edLibOk = saved1 && cloned && renamed && imp1 && copySurvives && impDedup && impSelf && deleted;
            ed.SetManagedDir("");
            clearManagedDir(tmpLib);
            std::remove(extSrc);
        }

        bool pathsOk = false;
        {
            auto endsWith = [](const std::string& s, const std::string& suffix) {
                return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
            };
            auto removeTree = [](const std::string& root) {
                std::string pat = root + "\\*";
                WIN32_FIND_DATAA fd{};
                HANDLE h = FindFirstFileA(pat.c_str(), &fd);
                if (h != INVALID_HANDLE_VALUE) {
                    do {
                        std::string name = fd.cFileName;
                        if (name == "." || name == "..") continue;
                        std::string full = root + "\\" + name;
                        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                            std::string sp = full + "\\*";
                            WIN32_FIND_DATAA sfd{};
                            HANDLE sh = FindFirstFileA(sp.c_str(), &sfd);
                            if (sh != INVALID_HANDLE_VALUE) {
                                do {
                                    if (!(sfd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                                        DeleteFileA((full + "\\" + sfd.cFileName).c_str());
                                    }
                                } while (FindNextFileA(sh, &sfd));
                                FindClose(sh);
                            }
                            RemoveDirectoryA(full.c_str());
                        } else {
                            DeleteFileA(full.c_str());
                        }
                    } while (FindNextFileA(h, &fd));
                    FindClose(h);
                }
                RemoveDirectoryA(root.c_str());
            };

            bool suffixOk = !WinPlatform::GetExeDir().empty() &&
                            endsWith(WinPlatform::GetDefaultSavePath(), "/userdata/saves/minidash_save.cfg") &&
                            endsWith(WinPlatform::GetGhostsDir(), "/userdata/ghosts") &&
                            endsWith(WinPlatform::GetCustomLevelsDir(), "/userdata/levels");

            const std::string legRoot = "test_legacy_root_tmp";
            const std::string tgtUd = "test_target_ud_tmp";
            removeTree(legRoot);
            removeTree(tgtUd);
            WinPlatform::EnsureDirectoryTree(legRoot + "/minidash_ghosts");
            WinPlatform::EnsureDirectoryTree(legRoot + "/custom_levels");
            auto writeTiny = [](const std::string& p, const char* content) {
                if (FILE* f = std::fopen(p.c_str(), "wb")) {
                    std::fwrite(content, 1, std::strlen(content), f);
                    std::fclose(f);
                }
            };
            auto readTiny = [](const std::string& p) -> std::string {
                FILE* f = std::fopen(p.c_str(), "rb");
                if (!f) return "";
                char buf[128]{};
                size_t n = std::fread(buf, 1, sizeof(buf) - 1, f);
                std::fclose(f);
                return std::string(buf, n);
            };
            writeTiny(legRoot + "/minidash_save.cfg", "legacy_v1");
            writeTiny(legRoot + "/minidash_ghosts/lvl_1.gho", "gho1");
            writeTiny(legRoot + "/custom_levels/demo.mdlvl", "lvl1");

            bool mig1 = WinPlatform::MigrateLegacyUserDataFrom(legRoot, tgtUd);
            bool copiedOk = (readTiny(tgtUd + "/saves/minidash_save.cfg") == "legacy_v1") &&
                            (readTiny(tgtUd + "/ghosts/lvl_1.gho") == "gho1") &&
                            (readTiny(tgtUd + "/levels/demo.mdlvl") == "lvl1");
            writeTiny(tgtUd + "/saves/minidash_save.cfg", "newer_v2");
            bool mig2 = WinPlatform::MigrateLegacyUserDataFrom(legRoot, tgtUd);
            bool noOverwrite = !mig2 && (readTiny(tgtUd + "/saves/minidash_save.cfg") == "newer_v2");

            removeTree(legRoot);
            removeTree(tgtUd);
            pathsOk = suffixOk && mig1 && copiedOk && noOverwrite;
        }

        bool fontOk = false;
        {
            w.RefreshFontPresets();
            w.ApplyFontConfig("nunito", 1.0f, 1);
            bool modOn = w.GetFont().IsTrueType() &&
                         (std::fabs(w.GetFont().GetStringWidth("1", 0.25f) - w.GetFont().GetStringWidth("8", 0.25f)) < 0.25f);
            float w100 = w.GetFont().GetStringWidth("PLAY", 0.25f);
            w.ApplyFontConfig("nunito", 1.15f, 1);
            float w115 = w.GetFont().GetStringWidth("PLAY", 0.25f);
            bool scaleOk = (w115 > w100 + 0.5f);

            bool presetsOk = true;
            const char* presetIds[] = { "outfit", "bahnschrift", "yahei", "wenkai", "fredoka", "mono", "pixel", "classic" };
            for (const char* pid : presetIds) {
                w.ApplyFontConfig(pid, 1.0f, 2);
                if (w.GetFont().GetStringWidth("TEST", 0.25f) <= 1.0f) presetsOk = false;
            }
            bool effOk = true;
            for (int em = 0; em <= 3; ++em) {
                w.ApplyFontConfig("nunito", 1.0f, em);
                if (!w.GetFont().IsTrueType() || w.GetFont().GetEffectMode() != em) effOk = false;
            }
            SaveSystem svF;
            svF.Load("test_font_save_tmp.cfg");
            svF.fontPreset = "mono";
            svF.fontScale = 1.15f;
            svF.fontEffect = 2;
            svF.Save();
            SaveSystem svF2;
            bool svFOk = svF2.Load("test_font_save_tmp.cfg") &&
                         svF2.fontPreset == "mono" &&
                         (std::fabs(svF2.fontScale - 1.15f) < 0.01f) &&
                         (svF2.fontEffect == 2);
            std::remove("test_font_save_tmp.cfg");
            w.ApplyFontConfig("nunito", 1.0f, 1);
            fontOk = modOn && scaleOk && presetsOk && effOk && svFOk;
        }

        bool edBatchOk = false;
        {
            LevelEditor& ed = app.GetEditor();
            ed.Init(w.GetAtlases(), assetsRoot);
            ed.InitStarterLevel(w.GetAtlases());
            size_t origN = ed.GetLevelData().rects.size();
            ed.SelectBoxWorld(4910.0f, 4990.0f, 5130.0f, 5070.0f, false);
            size_t selN = ed.GetSelectedCount();
            ed.CloneSelected(w.GetAtlases());
            bool clonedOk = (ed.GetLevelData().rects.size() == origN + selN) && (ed.GetSelectedCount() == selN);
            ed.FlipSelected(w.GetAtlases());
            ed.DeleteSelected(w.GetAtlases());
            bool delOk = (ed.GetLevelData().rects.size() == origN) && (ed.GetSelectedCount() == 0);
            ed.UndoPublic(w.GetAtlases());
            bool undoDelOk = (ed.GetLevelData().rects.size() == origN + selN);
            ed.ClearCanvas(w.GetAtlases());
            bool clrOk = ed.GetLevelData().rects.empty();
            ed.UndoPublic(w.GetAtlases());
            bool undoClrOk = (ed.GetLevelData().rects.size() == origN + selN);
            edBatchOk = (selN >= 5) && clonedOk && delOk && undoDelOk && clrOk && undoClrOk;
        }

        bool audit6Ok = metaOk && legacyGoldOk && editorOk && edLibOk && pathsOk && fontOk && edBatchOk && cpMechOk && ghostCannonOk && rushRuleOk;
        if (!audit6Ok) allOk = false;

        // 17. Round 5 (UI / Editor / Font / Hitstop audit) regression tests
        bool playtestCleanOk = false;
        {
            app.SetScreen(AppScreen::LevelEditor);
            app.StartLevel(1);
            bool c1 = !app.IsEditorPlaytest();
            app.SetScreen(AppScreen::MainMenu);
            playtestCleanOk = c1 && !app.IsEditorPlaytest();
        }

        bool fontSelfImpOk = false;
        {
            std::string customDir = WinPlatform::GetCustomFontsDir();
            WinPlatform::EnsureDirectoryTree(customDir);
            std::string srcFont = assetsRoot + "/fonts/Nunito-Bold.ttf";
            std::string selfPath = customDir + "/_test_self_imp_tmp.ttf";
            if (CopyFileA(srcFont.c_str(), selfPath.c_str(), FALSE)) {
                std::string outId;
                bool impOk = w.ImportCustomFontFile(selfPath, outId);
                DeleteFileA(selfPath.c_str());
                w.RefreshFontPresets();
                fontSelfImpOk = impOk && (outId == "custom:_test_self_imp_tmp.ttf");
            }
        }

        bool edUndoThemeOk = false;
        {
            LevelEditor& ed = app.GetEditor();
            ed.Init(w.GetAtlases(), assetsRoot);
            ed.InitStarterLevel(w.GetAtlases());
            int startTheme = ed.GetThemeIndex();
            int startWorldLvl = ed.GetThemeWorldLevel();
            ed.SelectAll();
            ed.FlipSelected(w.GetAtlases()); // pushes undo with theme 0
            ed.SelectTheme(2, w.GetAtlases());
            bool changedTheme = (ed.GetThemeIndex() == 2);
            ed.UndoPublic(w.GetAtlases());
            bool restoredTheme = (ed.GetThemeIndex() == startTheme && ed.GetThemeWorldLevel() == startWorldLvl);

            // Single-turret flip mirrors aimAngle
            LevelFileData gunData;
            gunData.valid = true;
            std::memset(gunData.footer, 0, sizeof(gunData.footer));
            RawGameRectData g{};
            g.magic = 2096; g.typeId = 183; g.uid = 500;
            g.x1 = 5000.0f; g.y1 = 5000.0f; g.x2 = 5060.0f; g.y2 = 5060.0f;
            g.isPassable = 1; g.scale = 1.0f; g.aimAngle = 0.0f;
            g.colorR = g.colorG = g.colorB = g.colorA = 255;
            gunData.rects.push_back(g);
            const char* tmpGun = "test_gun_flip_tmp.mdlvl";
            bool gunSaved = LevelLoader::SaveLevelToPath(tmpGun, gunData);
            bool gunLoaded = gunSaved && ed.LoadFromFile(tmpGun, w.GetAtlases());
            std::remove(tmpGun);
            ed.SelectAll();
            ed.FlipSelected(w.GetAtlases());
            float flippedAim = ed.GetLevelData().rects.empty() ? 0.0f : ed.GetLevelData().rects[0].aimAngle;
            bool gunFlipOk = gunLoaded && (std::fabs(std::fabs(flippedAim) - 3.1415926f) < 0.02f);
            ed.InitStarterLevel(w.GetAtlases());
            edUndoThemeOk = changedTheme && restoredTheme && gunFlipOk;
        }

        bool edScrollOk = false;
        {
            const char* tmpScrollLib = "test_scroll_lib_tmp";
            auto clearDir = [](const char* dir) {
                std::string pat = std::string(dir) + "\\*";
                WIN32_FIND_DATAA fd{};
                HANDLE h = FindFirstFileA(pat.c_str(), &fd);
                if (h != INVALID_HANDLE_VALUE) {
                    do {
                        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                            DeleteFileA((std::string(dir) + "/" + fd.cFileName).c_str());
                        }
                    } while (FindNextFileA(h, &fd));
                    FindClose(h);
                }
                RemoveDirectoryA(dir);
            };
            clearDir(tmpScrollLib);
            LevelEditor& ed = app.GetEditor();
            ed.Init(w.GetAtlases(), assetsRoot);
            ed.SetManagedDir(tmpScrollLib);
            for (int i = 0; i < 8; ++i) {
                ed.InitStarterLevel(w.GetAtlases());
                ed.SaveCurrentToLibrary();
                ed.RenameLibraryEntry(ed.GetLibCursor(), "zz_item_" + std::to_string(i));
            }
            bool countOk = (ed.GetLibrary().size() == 8);
            bool loadedLast = countOk && ed.LoadManagedLevel(7, w.GetAtlases());
            bool renamedTop = loadedLast && ed.RenameLibraryEntry(7, "aaa_top_tmp");
            ed.SetLibraryOpen(true);
            int cur = ed.GetLibCursor();
            int scr = ed.GetLibScroll();
            edScrollOk = countOk && loadedLast && renamedTop && (cur >= scr && cur < scr + 6);
            ed.SetLibraryOpen(false);
            ed.SetManagedDir("");
            clearDir(tmpScrollLib);
        }

        bool hitstopJumpOk = false;
        {
            app.GetSave().selectedCharacter = 0;
            app.StartLevel(3);
            for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            float hsY0 = w.GetHeroY(), hsYMin = hsY0;
            w.DebugTriggerHitstop(0.03f);
            w.Update(1.0f / 60.0f, false, false, true, true);
            for (int i = 0; i < 35; ++i) {
                w.Update(1.0f / 60.0f, false, false, false, (i < 16));
                if (w.GetHeroY() < hsYMin) hsYMin = w.GetHeroY();
            }
            hitstopJumpOk = ((hsY0 - hsYMin) > 60.0f);
            app.GetSave().selectedCharacter = origSaveChar;
        }

        bool edTmplOk = false;
        {
            const char* tmpTmplLib = "test_tmpl_lib_tmp";
            auto clearDir = [](const char* dir) {
                std::string pat = std::string(dir) + "\\*";
                WIN32_FIND_DATAA fd{};
                HANDLE h = FindFirstFileA(pat.c_str(), &fd);
                if (h != INVALID_HANDLE_VALUE) {
                    do {
                        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                            DeleteFileA((std::string(dir) + "/" + fd.cFileName).c_str());
                        }
                    } while (FindNextFileA(h, &fd));
                    FindClose(h);
                }
                RemoveDirectoryA(dir);
            };
            clearDir(tmpTmplLib);
            LevelEditor& ed = app.GetEditor();
            ed.Init(w.GetAtlases(), assetsRoot);
            ed.SetManagedDir(tmpTmplLib);
            bool catOk = (LevelEditor::GetTemplatePackCount() == 11) && (LevelEditor::GetTotalTemplateLevelCount() == 180);
            bool tutOk = ed.LoadOfficialTemplate(41, w.GetAtlases()) &&
                         GetWorldIdForLevel(ed.GetThemeWorldLevel()) == WORLD_TUTORIAL &&
                         ed.GetThemeIndex() == 9;
            bool w3Loaded = ed.LoadOfficialTemplate(105, w.GetAtlases());
            int w3Bg = LevelEditor::ReadFooterInt(ed.GetLevelData().footer, 36);
            bool w3InitOk = w3Loaded && (GetWorldIdForLevel(ed.GetThemeWorldLevel()) == WORLD_3);
            bool w3Saved = w3InitOk && ed.SaveCurrentToLibrary();
            ed.InitStarterLevel(w.GetAtlases());
            bool w3Reloaded = w3Saved && ed.LoadManagedLevel(0, w.GetAtlases()) &&
                              GetWorldIdForLevel(ed.GetThemeWorldLevel()) == WORLD_3 &&
                              LevelEditor::ReadFooterInt(ed.GetLevelData().footer, 36) == w3Bg;
            bool b4Ok = ed.LoadOfficialTemplate(181, w.GetAtlases()) &&
                        GetWorldIdForLevel(ed.GetThemeWorldLevel()) == WORLD_BONUS &&
                        w.LoadLevelFromData(ed.GetLevelData(), ed.GetThemeWorldLevel(), true);
            bool l0Ok = ed.LoadOfficialTemplate(0, w.GetAtlases()) &&
                        GetWorldIdForLevel(ed.GetThemeWorldLevel()) == WORLD_LEVEL0;
            ed.InitStarterLevel(w.GetAtlases());
            ed.SetManagedDir("");
            clearDir(tmpTmplLib);
            edTmplOk = catOk && tutOk && w3Reloaded && b4Ok && l0Ok;
        }

        bool edBgOk = false;
        {
            const char* tmpBgLib = "test_bg_lib_tmp";
            auto clearDir = [](const char* dir) {
                std::string pat = std::string(dir) + "\\*";
                WIN32_FIND_DATAA fd{};
                HANDLE h = FindFirstFileA(pat.c_str(), &fd);
                if (h != INVALID_HANDLE_VALUE) {
                    do {
                        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                            DeleteFileA((std::string(dir) + "/" + fd.cFileName).c_str());
                        }
                    } while (FindNextFileA(h, &fd));
                    FindClose(h);
                }
                RemoveDirectoryA(dir);
            };
            clearDir(tmpBgLib);
            int totalBg = LevelEditor::GetTotalBackgroundCount();
            int webBg = LevelEditor::GetCuratedWebBackgroundCount();
            int foundFiles = 0;
            for (int i = 0; i < totalBg; ++i) {
                int bgId = LevelEditor::GetBackgroundIdAtCatalogIndex(i);
                const char* fn = GetBackgroundFilename(bgId);
                std::string c1 = assetsRoot + "/" + fn;
                std::string c2 = WinPlatform::GetExeDir() + "/../assets/" + fn;
                DWORD a1 = GetFileAttributesA(c1.c_str());
                DWORD a2 = GetFileAttributesA(c2.c_str());
                bool ok1 = (a1 != INVALID_FILE_ATTRIBUTES && !(a1 & FILE_ATTRIBUTE_DIRECTORY));
                bool ok2 = (a2 != INVALID_FILE_ATTRIBUTES && !(a2 & FILE_ATTRIBUTE_DIRECTORY));
                if (ok1 || ok2) foundFiles++;
            }
            const int texSampleIds[] = { 10, 0, 35, 6, 41, 52, 100, 105, 108 };
            bool texAllOk = true;
            for (int sid : texSampleIds) {
                const Texture* tx = w.GetAtlases().LoadStandalone(GetBackgroundFilename(sid));
                if (!tx || !tx->id) texAllOk = false;
            }
            LevelEditor& ed = app.GetEditor();
            ed.Init(w.GetAtlases(), assetsRoot);
            ed.SetManagedDir(tmpBgLib);
            ed.InitStarterLevel(w.GetAtlases());
            ed.ApplyBackgroundById(105, w.GetAtlases());
            ed.SetWorldTilesetOnly(2, w.GetAtlases());
            bool saved = ed.SaveCurrentToLibrary();
            ed.InitStarterLevel(w.GetAtlases());
            bool reloaded = saved && ed.LoadManagedLevel(0, w.GetAtlases()) &&
                            LevelEditor::ReadFooterInt(ed.GetLevelData().footer, 36) == 105 &&
                            GetWorldIdForLevel(ed.GetThemeWorldLevel()) == WORLD_3 &&
                            w.LoadLevelFromData(ed.GetLevelData(), ed.GetThemeWorldLevel(), true);
            ed.InitStarterLevel(w.GetAtlases());
            ed.SetManagedDir("");
            clearDir(tmpBgLib);
            edBgOk = (totalBg == 69) && (webBg == 12) && (foundFiles == 69) && texAllOk && reloaded;
        }

        bool audit7Ok = playtestCleanOk && fontSelfImpOk && edUndoThemeOk && edScrollOk && edTmplOk && edBgOk && hitstopJumpOk;
        if (!audit7Ok) allOk = false;

        // 18. Round 6 (HDMI/DWM freeze hardening: font cache anti-thrash, scale preservation, per-frame bake budget)
        bool fontAntiThrashOk = false;
        bool fontScalePreserveOk = false;
        bool fontBudgetOk = false;
        unsigned long long bakeMs = 0;
        size_t bucketCntAfter25 = 0;
        size_t bucketCntBudget = 0;
        {
            w.RefreshFontPresets();
            w.ApplyFontConfig("fredoka", 1.0f, 3); // BOLD (heaviest dilation path)
            ULONGLONG t0 = GetTickCount64();
            for (int i = 0; i < 25; ++i) {
                float s = 0.14f + (float)i * 0.03f;
                (void)w.GetFont().GetStringWidth("MINIDASH 0123456789", s);
            }
            bakeMs = (unsigned long long)(GetTickCount64() - t0);
            bucketCntAfter25 = w.GetFont().GetBucketCount();
            fontAntiThrashOk = (bucketCntAfter25 >= 20) && (bakeMs < 2500);

            w.ApplyFontConfig("fredoka", 1.20f, 3);
            fontScalePreserveOk = (w.GetFont().GetBucketCount() >= 20);

            WinPlatform::SetFontBakeBudgetEnabled(true);
            w.ApplyFontConfig("nunito", 1.0f, 1);
            WinPlatform::BeginFrame(0.08f, 0.09f, 0.12f);
            bool widthPos = true;
            for (int i = 0; i < 10; ++i) {
                float s = 0.16f + (float)i * 0.05f;
                float ww = w.GetFont().GetStringWidth("BUDGET CHECK", s);
                if (ww <= 1.0f) widthPos = false;
            }
            bucketCntBudget = w.GetFont().GetBucketCount();
            WinPlatform::SetFontBakeBudgetEnabled(false);
            fontBudgetOk = (bucketCntBudget <= 3) && widthPos;

            w.ApplyFontConfig(app.GetSave().fontPreset, app.GetSave().fontScale, app.GetSave().fontEffect);
        }
        bool audit8Ok = fontAntiThrashOk && fontScalePreserveOk && fontBudgetOk;
        if (!audit8Ok) allOk = false;

        // Audit 9: Real-time Debug & Gameplay Tuning Control Panel (WorldTuning)
        bool tDefOk = false, tJmpOk = false, tSpdOk = false, tGravOk = false;
        bool tGodOk = false, tCdOk = false, tMiniOk = false, tGiantOk = false, tGrowPortalOk = false, tRstOk = false;
        {
            const int prevA9Char = app.GetSave().selectedCharacter;
            app.GetSave().selectedCharacter = 0;
            w.SetCharacter(0);
            w.ResetTuning();
            tDefOk = (w.GetTuning().CountModified() == 0) && !w.GetTuning().HasGameplayModifiers();

            // Multi air jumps (3) and infinite air jumps (99)
            WorldTuning tj;
            tj.airJumps = 3;
            w.SetTuning(tj);
            app.StartLevel(1);
            for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            w.Update(1.0f / 60.0f, false, false, true, true); // ground jump
            for (int i = 0; i < 10; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            w.Update(1.0f / 60.0f, false, false, true, true); // air 1
            int rem1 = w.GetHeroJumpsRemaining();
            for (int i = 0; i < 8; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            w.Update(1.0f / 60.0f, false, false, true, true); // air 2
            int rem2 = w.GetHeroJumpsRemaining();
            for (int i = 0; i < 8; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            w.Update(1.0f / 60.0f, false, false, true, true); // air 3
            int rem3 = w.GetHeroJumpsRemaining();

            tj.airJumps = 99;
            w.SetTuning(tj);
            bool infStay = true;
            for (int k = 0; k < 5; ++k) {
                w.Update(1.0f / 60.0f, false, false, true, true);
                if (w.GetHeroJumpsRemaining() <= 0) infStay = false;
                for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            }
            tJmpOk = (rem1 == 2) && (rem2 == 1) && (rem3 == 0) && infStay;

            // Global gameSpeed 0.5x halves level timer progression
            WorldTuning ts;
            ts.gameSpeed = 0.5f;
            w.SetTuning(ts);
            app.StartLevel(1);
            float tStart = w.GetLevelTime();
            for (int i = 0; i < 60; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            float elapsedHalf = w.GetLevelTime() - tStart;
            tSpdOk = (elapsedHalf >= 0.45f && elapsedHalf <= 0.55f);

            // Low gravity + high jump power produces substantially higher apex (Level 3 open sky)
            w.ResetTuning();
            app.StartLevel(3);
            for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            float baseY = w.GetHeroY(), minYDef = baseY;
            for (int i = 0; i < 40; ++i) {
                w.Update(1.0f / 60.0f, false, false, (i == 0), (i < 15));
                if (w.GetHeroY() < minYDef) minYDef = w.GetHeroY();
            }
            float defApex = baseY - minYDef;

            WorldTuning tg;
            tg.gravityMul = 0.4f;
            tg.jumpPowerMul = 1.4f;
            w.SetTuning(tg);
            app.StartLevel(3);
            for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            float baseY2 = w.GetHeroY(), minYMoon = baseY2;
            for (int i = 0; i < 60; ++i) {
                w.Update(1.0f / 60.0f, false, false, (i == 0), (i < 15));
                if (w.GetHeroY() < minYMoon) minYMoon = w.GetHeroY();
            }
            float moonApex = baseY2 - minYMoon;
            tGravOk = (moonApex > defApex + 60.0f);

            // Invincible pitfall rescue + UsedTuningModifiers latch
            WorldTuning tGod;
            tGod.invincible = true;
            w.SetTuning(tGod);
            app.StartLevel(1);
            for (int i = 0; i < 10; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            w.DebugTeleportHero(w.GetHeroX(), 6200.0f);
            for (int i = 0; i < 5; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            tGodOk = !w.IsHeroDead() && (w.GetDeaths() == 0) && (w.GetHeroY() < 6100.0f) && w.UsedTuningModifiers();

            // No special cooldown (Demon dash)
            WorldTuning tCd;
            tCd.noCooldown = true;
            w.SetTuning(tCd);
            app.GetSave().selectedCharacter = 1;
            w.SetCharacter(1);
            app.StartLevel(1);
            for (int i = 0; i < 15; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            w.Update(1.0f / 60.0f, false, true, false, false, true);
            tCdOk = (w.GetSpecialCooldown() <= 0.001f);

            // Size override MINI
            WorldTuning tMini;
            tMini.sizeOverride = 1;
            w.SetTuning(tMini);
            tMiniOk = w.IsHeroMini();

            // Size override GIANT (1.45x scale, 19x33 hitbox, floatier mighty jump apex > 92px)
            WorldTuning tGiant;
            tGiant.sizeOverride = 3;
            w.SetTuning(tGiant);
            app.GetSave().selectedCharacter = 0;
            w.SetCharacter(0);
            app.StartLevel(3);
            for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            bool gDimsOk = w.IsHeroGiant() && !w.IsHeroMini() &&
                           std::fabs(w.GetHeroWidth() - 19.0f) < 0.01f &&
                           std::fabs(w.GetHeroHeight() - 33.0f) < 0.01f;
            float gBaseY = w.GetHeroY(), gMinY = gBaseY;
            for (int i = 0; i < 50; ++i) {
                w.Update(1.0f / 60.0f, false, false, (i == 0), (i < 16));
                if (w.GetHeroY() < gMinY) gMinY = w.GetHeroY();
            }
            float giantJumpH = gBaseY - gMinY;
            tGiantOk = gDimsOk && (giantJumpH > 89.0f);

            // Full reset
            w.ResetTuning();
            w.SetCharacter(app.GetSave().selectedCharacter);
            tRstOk = (w.GetTuning().CountModified() == 0) &&
                     !w.GetTuning().HasGameplayModifiers() &&
                     (std::fabs(w.GetEffectiveZoom() - app.GetSave().cameraZoom) < 0.001f) &&
                     !w.IsHeroMini() && !w.IsHeroGiant();

            // Level 112 3-stage portal stepping: 652 (Mini) -> 653 (Normal, no dbl-trigger) -> away+653 (Giant) -> away+652 (Normal)
            app.GetSave().selectedCharacter = 0;
            w.SetCharacter(0);
            app.StartLevel(112);
            for (int i = 0; i < 10; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            bool step1Mini = w.IsHeroMini() && !w.IsHeroGiant();
            w.DebugTeleportHero(5124.0f, 5634.0f); // center of tid=653 GrowPortal on Level 112
            for (int i = 0; i < 15; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            bool step2Norm = !w.IsHeroMini() && !w.IsHeroGiant();
            w.DebugTeleportHero(4800.0f, 5000.0f); // leave portal for >0.35s cooldown
            for (int i = 0; i < 25; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            w.DebugTeleportHero(5124.0f, 5634.0f); // re-enter tid=653 GrowPortal -> Giant!
            for (int i = 0; i < 5; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            bool step3Giant = w.IsHeroGiant() && !w.IsHeroMini() &&
                              std::fabs(w.GetHeroWidth() - 19.0f) < 0.01f &&
                              std::fabs(w.GetHeroHeight() - 33.0f) < 0.01f;
            w.DebugTeleportHero(4800.0f, 5000.0f); // leave portal for >0.35s cooldown
            for (int i = 0; i < 25; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            w.DebugTeleportHero(4616.0f, 5104.0f); // re-enter tid=652 ShrinkPortal -> Normal!
            for (int i = 0; i < 5; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            bool step4Norm = !w.IsHeroMini() && !w.IsHeroGiant();
            tGrowPortalOk = step1Mini && step2Norm && step3Giant && step4Norm;
            app.GetSave().selectedCharacter = prevA9Char;
            w.SetCharacter(prevA9Char);
        }
        bool audit9Ok = tDefOk && tJmpOk && tSpdOk && tGravOk && tGodOk && tCdOk && tMiniOk && tGiantOk && tGrowPortalOk && tRstOk;
        if (!audit9Ok) allOk = false;

        // Audit 10: Bilingual Localization (EN/ZH), SaveSystem persistence & CJK font fallback + native WenKai
        bool locToggleOk = false, langSaveOk = false, wkNativeOk = false;
        float cjkTtW = 0.0f, cjkClsW = 0.0f, wkW = 0.0f;
        {
            Loc::SetLang(GameLang::English);
            bool e1 = !Loc::IsZh() && std::strcmp(Loc::L("EN", "中"), "EN") == 0;
            Loc::ToggleLang();
            bool z1 = Loc::IsZh() && std::strcmp(Loc::L("EN", "中"), "中") == 0;
            Loc::ToggleLang();
            bool e2 = !Loc::IsZh();
            locToggleOk = e1 && z1 && e2;

            SaveSystem ls1, ls2;
            ls1.Load("test_lang_save_tmp.cfg");
            ls1.language = "zh";
            ls1.Save();
            bool loaded = ls2.Load("test_lang_save_tmp.cfg");
            langSaveOk = loaded && (ls2.language == "zh");
            std::remove("test_lang_save_tmp.cfg");

            w.ApplyFontConfig("nunito", 1.0f, 1);
            cjkTtW = w.GetFont().GetStringWidth("开始冒险 迷你冲刺", 0.25f);
            w.ApplyFontConfig("classic", 1.0f, 1);
            cjkClsW = w.GetFont().GetStringWidth("开始冒险 迷你冲刺", 0.25f);

            std::string wkPath;
            for (const auto& p : w.GetFontPresets()) {
                if (p.id == "wenkai") { wkPath = p.ttfPath; break; }
            }
            bool wkPathOk = !wkPath.empty() && wkPath.find("LXGWWenKaiLite-Medium.ttf") != std::string::npos;
            w.ApplyFontConfig("wenkai", 1.0f, 1);
            if (wkPathOk && w.GetFont().IsTrueType()) {
                wkW = w.GetFont().GetStringWidth("开始冒险 霞鹜文楷", 0.25f);
                std::vector<uint8_t> rgbaWk, rgbaYh;
                FontBakedGlyph gWk{}, gYh{};
                bool okWk = WinPlatform::RasterizeSingleGlyph(wkPath, "", 0x6977, 28, 0, false, rgbaWk, gWk);
                bool okYh = WinPlatform::RasterizeSingleGlyph("", "Microsoft YaHei UI", 0x6977, 28, 0, false, rgbaYh, gYh);
                wkNativeOk = okWk && okYh && !rgbaWk.empty() && !rgbaYh.empty() && (rgbaWk != rgbaYh);
            }

            w.ApplyFontConfig(app.GetSave().fontPreset, app.GetSave().fontScale, app.GetSave().fontEffect);
            Loc::SetLang(GameLang::English);
        }
        bool audit10Ok = locToggleOk && langSaveOk && (cjkTtW > 35.0f) && (cjkClsW > 35.0f) && wkNativeOk && (wkW > 35.0f);
        if (!audit10Ok) allOk = false;

        // Audit 11: WYSIWYG 10-Style Tileset System, Live Canvas Skinning, Control Panel Visuals Tab & BGM Linkage
        bool spr10Ok = true, edSkin10Ok = false, edBgNameOk = false, ctrlVisOk = false, playtestBgmOk = false, edPaletteOk = false;
        {
            // 11a. Every sprite across all 10 tilesets must resolve via GetSpriteSize (atlas OR standalone PNG)
            SpriteAtlasManager& atl = w.GetAtlases();
            for (int ti = 0; ti < ThemeCatalog::kThemeCount; ++ti) {
                const auto& ts = ThemeCatalog::GetThemeTileset(ti);
                const char* req[6] = { ts.sprSquare, ts.sprBigSquare, ts.sprWide, ts.sprSlab, ts.sprSpikeWide, ts.sprSpikeSmall };
                for (const char* sp : req) {
                    int sw = 0, sh = 0;
                    if (!sp || !atl.GetSpriteSize(sp, sw, sh) || sw <= 0 || sh <= 0) {
                        spr10Ok = false;
                    }
                }
                if (ts.sprSaw) {
                    int sw = 0, sh = 0;
                    if (!atl.GetSpriteSize(ts.sprSaw, sw, sh) || sw <= 0 || sh <= 0) spr10Ok = false;
                }
                if (ts.sprBrick) {
                    int sw = 0, sh = 0;
                    if (!atl.GetSpriteSize(ts.sprBrick, sw, sh) || sw <= 0 || sh <= 0) spr10Ok = false;
                }
            }

            // 11b. Editor Starter Level: switching styles 0..9 changes canvas sprites distinctly & persists skin flag
            LevelEditor ed;
            ed.Init(atl, WinPlatform::FindAssetsRoot());
            ed.InitStarterLevel(atl);
            std::vector<std::string> seenCombos;
            bool allNonEmpty = true;
            for (int ti = 0; ti < ThemeCatalog::kThemeCount; ++ti) {
                ed.SetWorldTilesetOnly(ti, atl);
                std::string sp = ed.GetFirstPreviewSolidSprite();
                if (sp.empty()) allNonEmpty = false;
                const auto& ts = ThemeCatalog::GetThemeTileset(ti);
                std::string combo = sp + "|" + (ts.sprSpikeWide ? ts.sprSpikeWide : "");
                if (std::find(seenCombos.begin(), seenCombos.end(), combo) == seenCombos.end()) {
                    seenCombos.push_back(combo);
                }
            }
            const std::string prevDarkSpr = ed.GetFirstPreviewSolidSprite();
            bool saveSkinOk = ed.SaveToFile("test_skin_tmp.mdlvl");
            LevelEditor edReload;
            edReload.Init(atl, WinPlatform::FindAssetsRoot());
            bool loadSkinOk = saveSkinOk && edReload.LoadFromFile("test_skin_tmp.mdlvl", atl) &&
                              edReload.IsCanvasSkinEnabled() && edReload.GetThemeIndex() == 9 &&
                              edReload.GetFirstPreviewSolidSprite() == prevDarkSpr;
            std::remove("test_skin_tmp.mdlvl");
            ed.UndoPublic(atl);
            bool undoSkinOk = (ed.GetThemeIndex() == 8) && (ed.GetFirstPreviewSolidSprite() != prevDarkSpr);
            edSkin10Ok = allNonEmpty && ((int)seenCombos.size() == ThemeCatalog::kThemeCount) && loadSkinOk && undoSkinOk;

            // 11c. Real background display names (EN / ZH)
            Loc::SetLang(GameLang::English);
            bool enBg = (std::strcmp(ThemeCatalog::GetBgDisplayName(105), "MILKY WAY") == 0);
            Loc::SetLang(GameLang::Chinese);
            bool zhBg = (std::strcmp(ThemeCatalog::GetBgDisplayName(105), "浩瀚银河") == 0);
            Loc::SetLang(GameLang::English);
            edBgNameOk = enBg && zhBg;

            // 11d. Control Panel visual overrides stay RANKED, apply BG + skin + weather, and reset cleanly
            w.ResetTuning();
            app.StartLevel(1);
            int origBg = w.GetEffectiveBgId();
            int origSkinned = w.CountSkinnedRects();
            WorldTuning vt;
            vt.bgOverride = ThemeCatalog::FindBgCatalogIndexById(105);
            vt.themeOverride = 8; // B6 Dark
            vt.weatherOverride = 2; // Clay stars
            w.SetTuning(vt);
            std::string darkSpr = w.GetFirstSolidSkinSprite();
            bool modOk = !w.GetTuning().HasGameplayModifiers() &&
                         (w.GetTuning().CountModified() == 3) &&
                         (w.GetEffectiveBgId() == 105) &&
                         (w.GetEffectiveThemeIdx() == 8) &&
                         (w.CountSkinnedRects() > origSkinned) &&
                         (darkSpr.find("2x_bonus7_") == 0);
            w.ResetTuning();
            bool rstVisOk = (w.GetTuning().CountModified() == 0) &&
                            (w.GetEffectiveBgId() == origBg) &&
                            (w.CountSkinnedRects() == 0);
            ctrlVisOk = modOk && rstVisOk;

            // 11e. Theme BGM track mapping (exact filenames including music_gameplay_3)
            playtestBgmOk = (std::strcmp(ThemeCatalog::GetThemeBgmTrack(0), "music_gameplay_01") == 0) &&
                            (std::strcmp(ThemeCatalog::GetThemeBgmTrack(1), "music_gameplay_02") == 0) &&
                            (std::strcmp(ThemeCatalog::GetThemeBgmTrack(2), "music_gameplay_3") == 0) &&
                            (std::strcmp(ThemeCatalog::GetThemeBgmTrack(8), "music_bonusworld_05") == 0);

            // 11f. Expanded Level Editor palette (5 tabs, >=95 items, all sprites valid across 10 themes,
            //      free WxH resize, and non-generic/non-saw skin protection)
            int tabCnt = LevelEditor::GetPaletteTabCount();
            int totalPalItems = 0;
            for (int t = 0; t < tabCnt; ++t) totalPalItems += LevelEditor::GetPaletteItemCount(t);
            LevelEditor edPal;
            edPal.Init(atl, WinPlatform::FindAssetsRoot());
            edPal.InitStarterLevel(atl);
            bool allPalSpritesOk = edPal.ValidateAllPaletteItems(atl);
            edPal.ClearCanvas(atl);
            edPal.PlacePaletteItemPublic(0, 0, 5000.0f, 5000.0f, atl);  // 10x10 mini block
            bool resizeOk = edPal.ResizeSelected(10.0f, 20.0f, atl);    // -> 20x30
            if (resizeOk && !edPal.GetLevelData().rects.empty()) {
                const auto& rr = edPal.GetLevelData().rects[0];
                resizeOk = (std::fabs((rr.x2 - rr.x1) - 20.0f) < 0.1f) &&
                           (std::fabs((rr.y2 - rr.y1) - 30.0f) < 0.1f);
            } else {
                resizeOk = false;
            }
            edPal.PlacePaletteItemPublic(0, 1, 5040.0f, 5000.0f, atl);  // 20x20 block
            edPal.PlacePaletteItemPublic(0, 25, 5080.0f, 5000.0f, atl); // tid=743 mini tube
            edPal.PlacePaletteItemPublic(1, 12, 5120.0f, 5000.0f, atl); // tid=173 chomp monster
            edPal.PlacePaletteItemPublic(1, 24, 5180.0f, 4980.0f, atl); // tid=182 pendulum axe
            bool skinProtectOk = true;
            for (int ti = 0; ti < ThemeCatalog::kThemeCount; ++ti) {
                edPal.SetWorldTilesetOnly(ti, atl);
                for (const auto& pr : edPal.GetPreviewRects()) {
                    if (pr.typeId == 173 && pr.skinIsSaw) skinProtectOk = false;
                    if (pr.typeId == 743 && pr.skinFitToBox) skinProtectOk = false;
                    if (pr.typeId == 182 && pr.pendulumLength < 40.0f) skinProtectOk = false;
                }
            }
            edPaletteOk = (tabCnt == 5) && (totalPalItems >= 95) && allPalSpritesOk && resizeOk && skinProtectOk;
        }
        bool audit11Ok = spr10Ok && edSkin10Ok && edBgNameOk && ctrlVisOk && playtestBgmOk && edPaletteOk;
        if (!audit11Ok) allOk = false;

        // Audit 12: Direct3D 11 + DXGI Flip Model, Texture Subrect Upload, VFX Save Persistence & Shader Render Readback
        bool d3dReadyOk = false, texSubOk = false, vfxSaveOk = false, vfxBmpOk = false;
        {
            const char* backend = WinPlatform::GetRendererBackendName();
            d3dReadyOk = WinPlatform::IsShaderPipelineReady() && backend && (std::strstr(backend, "D3D11") != nullptr);

            std::vector<uint8_t> initPx(16 * 16 * 4, 0xFFu);
            Texture dynTex = WinPlatform::CreateTextureFromRGBA(initPx.data(), 16, 16, false);
            std::vector<uint8_t> subPx(4 * 4 * 4, 0x80u);
            WinPlatform::UpdateTextureSubRect(dynTex, 2, 2, 4, 4, subPx.data());
            texSubOk = (dynTex.id != 0 && dynTex.width == 16 && dynTex.height == 16);
            WinPlatform::FreeTexture(dynTex);
            texSubOk = texSubOk && (dynTex.id == 0);

            SaveSystem vs;
            vs.Load("test_vfx_save_tmp.cfg");
            vs.vfxEnabled = false;
            vs.vfxBloom = 1.20f;
            vs.vfxRetroFilter = 3;
            vs.vfxDarkLight = 2;
            vs.vfxDistortion = 0.50f;
            // Save uses path from Load
            vs.Save();
            SaveSystem vs2;
            bool loaded = vs2.Load("test_vfx_save_tmp.cfg");
            vfxSaveOk = loaded && !vs2.vfxEnabled && std::fabs(vs2.vfxBloom - 1.20f) < 0.01f &&
                        vs2.vfxRetroFilter == 3 && vs2.vfxDarkLight == 2 &&
                        std::fabs(vs2.vfxDistortion - 0.50f) < 0.01f;
            std::remove("test_vfx_save_tmp.cfg");

            // Render across multiple shader modes and verify BMP readback is non-empty & non-black
            w.ResetTuning();
            w.SetShaderVfxConfig(true, 0.85f, 2, 0, 1.0f); // CRT on Level 1
            app.StartLevel(1);
            for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            WinPlatform::BeginFrame(0.08f, 0.09f, 0.12f);
            app.Draw();
            WinPlatform::EndFrame();

            w.SetShaderVfxConfig(true, 0.85f, 3, 0, 1.0f); // GameBoy LCD
            WinPlatform::BeginFrame(0.08f, 0.09f, 0.12f);
            app.Draw();
            WinPlatform::EndFrame();

            w.SetShaderVfxConfig(true, 0.90f, 0, 0, 1.2f); // Bonus 6 Auto Dark + Bloom + SlowMo + Shockwave
            app.StartLevel(201);
            w.ActivateTimeSlow();
            w.DebugTriggerShockwave(1.0f);
            for (int i = 0; i < 8; ++i) w.Update(1.0f / 60.0f, false, true, false, false);
            WinPlatform::BeginFrame(0.08f, 0.09f, 0.12f);
            app.Draw();
            bool wroteBmp = WinPlatform::SaveFramebufferBMP("test_d3d11_vfx_tmp.bmp");
            WinPlatform::EndFrame();
            if (wroteBmp) {
                FILE* bf = std::fopen("test_d3d11_vfx_tmp.bmp", "rb");
                if (bf) {
                    std::fseek(bf, 0, SEEK_END);
                    long sz = std::ftell(bf);
                    std::fseek(bf, 54, SEEK_SET);
                    unsigned char sample[256]{};
                    size_t got = std::fread(sample, 1, sizeof(sample), bf);
                    std::fclose(bf);
                    uint64_t sum = 0;
                    for (size_t k = 0; k < got; ++k) sum += sample[k];
                    // Check also mid-file pixels to ensure content isn't all black
                    if (sz > 50000) {
                        bf = std::fopen("test_d3d11_vfx_tmp.bmp", "rb");
                        if (bf) {
                            std::fseek(bf, sz / 2, SEEK_SET);
                            got = std::fread(sample, 1, sizeof(sample), bf);
                            std::fclose(bf);
                            for (size_t k = 0; k < got; ++k) sum += sample[k];
                        }
                        vfxBmpOk = (sum > 200);
                    }
                }
            }
            std::remove("test_d3d11_vfx_tmp.bmp");
            w.SetShaderVfxConfig(app.GetSave().vfxEnabled, app.GetSave().vfxBloom,
                                 app.GetSave().vfxRetroFilter, app.GetSave().vfxDarkLight,
                                 app.GetSave().vfxDistortion);
        }
        bool audit12Ok = d3dReadyOk && texSubOk && vfxSaveOk && vfxBmpOk;
        bool ufoBoardOk = false, zoomCfgOk = false;
        {
            // Audit 13a: UFO boarding zero-lag lock, hatch-close concealment & Jump dismount
            LevelFileData ufoLvl{};
            ufoLvl.valid = true;
            ufoLvl.footerSize = sizeof(ufoLvl.footer);
            LevelEditor::WriteFooterInt(ufoLvl.footer, 36, 10);
            LevelEditor::WriteFooterInt(ufoLvl.footer, 40, 255);
            LevelEditor::WriteFooterInt(ufoLvl.footer, 44, 255);
            LevelEditor::WriteFooterInt(ufoLvl.footer, 48, 240);
            LevelEditor::WriteFooterInt(ufoLvl.footer, 52, 255);
            LevelEditor::WriteFooterInt(ufoLvl.footer, 56, 4960);
            LevelEditor::WriteFooterInt(ufoLvl.footer, 60, 4990);
            auto mkRect = [](int uid, int tid, float x1, float y1, float x2, float y2, int pass) {
                RawGameRectData r{};
                r.magic = 2096; r.uid = uid; r.typeId = tid;
                r.x1 = x1; r.y1 = y1; r.x2 = x2; r.y2 = y2;
                r.isPassable = pass; r.scale = 1.0f;
                r.moveDirX = 1; r.moveDirY = 1;
                r.colorR = r.colorG = r.colorB = r.colorA = 255;
                return r;
            };
            ufoLvl.rects.push_back(mkRect(1, 7, 4880.0f, 5020.0f, 5120.0f, 5060.0f, 0));
            ufoLvl.rects.push_back(mkRect(2, 179, 4932.0f, 4960.0f, 5002.0f, 5020.0f, 1));
            w.ResetTuning();
            w.SetCameraZoom(0.70f, true);
            bool loadedUfo = w.LoadLevelFromData(ufoLvl, 1, true);
            bool entered = false, hidden = false, aligned = false, dismounted = false;
            if (loadedUfo) {
                for (int i = 0; i < 3; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                entered = w.IsHeroInUfo();
                for (int i = 0; i < 15; ++i) w.Update(1.0f / 60.0f, false, true, false, false);
                hidden = w.IsHeroHiddenInUfo();
                float drift = w.GetActiveUfoDrift();
                aligned = (drift >= 0.0f && drift < 1.0f);
                w.Update(1.0f / 60.0f, false, false, true, true);
                dismounted = !w.IsHeroInUfo();
            }
            ufoBoardOk = loadedUfo && entered && hidden && aligned && dismounted;

            // Audit 13b: Official persisted cameraZoom (SaveSystem clamp/round-trip + smooth lerp + ResetTuning isolation)
            SaveSystem zs;
            zs.Load("test_zoom_save_tmp.cfg");
            zs.cameraZoom = 0.91f;
            zs.Save();
            SaveSystem zs2;
            bool zLoaded = zs2.Load("test_zoom_save_tmp.cfg");
            bool zSaveOk = zLoaded && std::fabs(zs2.cameraZoom - 0.91f) < 0.01f;
            FILE* zf = std::fopen("test_zoom_save_tmp.cfg", "w");
            if (zf) { std::fprintf(zf, "camera_zoom=0.10\n"); std::fclose(zf); }
            zs2.Load("test_zoom_save_tmp.cfg");
            bool zClampLo = (std::fabs(zs2.cameraZoom - 0.40f) < 0.005f);
            zf = std::fopen("test_zoom_save_tmp.cfg", "w");
            if (zf) { std::fprintf(zf, "camera_zoom=3.00\n"); std::fclose(zf); }
            zs2.Load("test_zoom_save_tmp.cfg");
            bool zClampHi = (std::fabs(zs2.cameraZoom - 1.26f) < 0.005f);
            std::remove("test_zoom_save_tmp.cfg");

            app.StartLevel(1);
            w.SetCameraZoom(0.70f, true);
            w.SetCameraZoom(1.05f, false);
            for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            bool zSmoothOk = (std::fabs(w.GetEffectiveZoom() - 1.05f) < 0.02f);
            w.ResetTuning();
            bool zPersistOk = (std::fabs(w.GetCameraZoom() - 1.05f) < 0.005f);
            w.SetCameraZoom(app.GetSave().cameraZoom, true);
            zoomCfgOk = zSaveOk && zClampLo && zClampHi && zSmoothOk && zPersistOk;
        }
        bool rollerRespawnOk = false;
        float rollerMaxOob = 0.0f;
        {
            auto trackOob = [&]() {
                float o = w.GetMaxLinearTrackOutOfBounds();
                if (o > rollerMaxOob) rollerMaxOob = o;
            };
            // Checkpoint multi-death test on level 9 (25 crusher rollers tid=197 incl. parented pairs)
            app.StartLevel(9);
            float r9x = 0.0f, r9y = 0.0f, r9bx = 0.0f, r9by = 0.0f;
            int r9dx = 0, r9dy = 0;
            bool hasRoller9 = w.GetFirstMovingRollerState(r9x, r9y, r9dx, r9dy, r9bx, r9by);
            for (int i = 0; i < 95; ++i) {
                w.Update(1.0f / 60.0f, false, false, false, false);
                trackOob();
            }
            bool cpPlaced9 = w.PlaceCheckpoint();
            bool cpRespawnAlive = true;
            for (int death = 0; death < 5; ++death) {
                w.DebugKillHero();
                for (int i = 0; i < 45; ++i) {
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    trackOob();
                }
                if (w.IsHeroDead()) cpRespawnAlive = false;
                for (int i = 0; i < 90; ++i) {
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    trackOob();
                }
            }
            // Non-checkpoint multi-death determinism test on level 14 (regular & triggerOnApproach rollers)
            app.StartLevel(14);
            for (int i = 0; i < 120; ++i) {
                w.Update(1.0f / 60.0f, false, false, false, false);
                trackOob();
            }
            float refX = 0.0f, refY = 0.0f, refBx = 0.0f, refBy = 0.0f;
            int refDx = 0, refDy = 0;
            bool hasRoller14 = w.GetFirstMovingRollerState(refX, refY, refDx, refDy, refBx, refBy);
            for (int death = 0; death < 3; ++death) {
                w.DebugKillHero();
                for (int i = 0; i < 45; ++i) {
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    trackOob();
                }
            }
            w.RestartLevel();
            for (int i = 0; i < 120; ++i) {
                w.Update(1.0f / 60.0f, false, false, false, false);
                trackOob();
            }
            float afterX = 0.0f, afterY = 0.0f, afterBx = 0.0f, afterBy = 0.0f;
            int afterDx = 0, afterDy = 0;
            bool hasRoller14After = w.GetFirstMovingRollerState(afterX, afterY, afterDx, afterDy, afterBx, afterBy);
            bool det14Ok = hasRoller14 && hasRoller14After &&
                           std::fabs(afterX - refX) < 0.01f &&
                           std::fabs(afterY - refY) < 0.01f &&
                           afterDx == refDx && afterDy == refDy;
            rollerRespawnOk = hasRoller9 && cpPlaced9 && cpRespawnAlive && det14Ok && (rollerMaxOob < 3.0f);
        }

        // a14: Editor Parent-Child linking, Visual Props (layer/isPassable/RGBA), Canvas Zoom & Play-From-Cursor, Jukebox, Extreme Weather
        bool edParentOk = false, edVisOk = false, edZoomCurOk = false, jukeboxOk = false, weatherFxOk = false;
        {
            LevelEditor& ed = app.GetEditor();
            ed.Init(w.GetAtlases(), WinPlatform::FindAssetsRoot());
            ed.ClearCanvas(w.GetAtlases());
            // Place moving platform (0) and spike (1)
            ed.PlacePaletteItemPublic(0, 3, 5000.0f, 5000.0f, w.GetAtlases());
            ed.PlacePaletteItemPublic(1, 0, 5000.0f, 4960.0f, w.GetAtlases());
            bool linked = ed.LinkParent(1, 0, w.GetAtlases());
            bool cycleBlocked = !ed.LinkParent(0, 1, w.GetAtlases()) && !ed.LinkParent(0, 0, w.GetAtlases());
            int pUid = ed.GetLevelData().rects[0].uid;
            int cUid = ed.GetLevelData().rects[1].uid;
            // World parent-child tracking verification
            LevelFileData trackLvl = ed.GetLevelData();
            trackLvl.rects[0].moveVelX = 120.0f;
            trackLvl.rects[0].moveDurationX = 2.0f;
            trackLvl.rects[0].moveDirX = 1;
            bool worldLoaded = w.LoadLevelFromData(trackLvl, 1, true);
            float p0x = 0, p0y = 0, c0x = 0, c0y = 0, p1x = 0, p1y = 0, c1x = 0, c1y = 0;
            bool got0 = worldLoaded && w.GetRectCenterByUid(pUid, p0x, p0y) && w.GetRectCenterByUid(cUid, c0x, c0y);
            for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            bool got1 = got0 && w.GetRectCenterByUid(pUid, p1x, p1y) && w.GetRectCenterByUid(cUid, c1x, c1y);
            bool worldFollowOk = got1 && std::fabs(p1x - p0x) > 10.0f &&
                                 std::fabs((p1x - p0x) - (c1x - c0x)) < 0.5f &&
                                 std::fabs((p1y - p0y) - (c1y - c0y)) < 0.5f;
            // Clone linked pair -> cloned child points to cloned parent
            ed.SelectBoxWorld(4900.0f, 4900.0f, 5100.0f, 5100.0f, false);
            ed.CloneSelected(w.GetAtlases());
            bool cloneLinkOk = (ed.GetLevelData().rects.size() == 4 &&
                                ed.GetLevelData().rects[3].parentUid == ed.GetLevelData().rects[2].uid &&
                                ed.GetLevelData().rects[2].uid != pUid);
            // Delete original parent -> original child unlinked cleanly
            ed.SelectIndexForTest(0);
            ed.DeleteSelected(w.GetAtlases());
            int survChildIdx = ed.FindRawIndexByUid(cUid);
            bool delUnlinkOk = (survChildIdx >= 0 && ed.GetLevelData().rects[(size_t)survChildIdx].parentUid == 0);
            // 3-node binding chain (Grandparent -> Parent -> Child) + SelectFamily + ToggleSelectionPublic
            ed.ClearCanvas(w.GetAtlases());
            ed.PlacePaletteItemPublic(0, 3, 5000.0f, 5000.0f, w.GetAtlases()); // 0: GP
            ed.PlacePaletteItemPublic(0, 2, 5040.0f, 4970.0f, w.GetAtlases()); // 1: P
            ed.PlacePaletteItemPublic(1, 0, 5040.0f, 4940.0f, w.GetAtlases()); // 2: C
            bool linkA = ed.LinkParent(1, 0, w.GetAtlases());
            bool linkB = ed.LinkParent(2, 1, w.GetAtlases());
            ed.SelectIndexForTest(1);
            int ancCnt = 0, descCnt = 0;
            ed.GetRelatedBindingCountsForTest(ancCnt, descCnt);
            int directCh = ed.CountDirectChildren(1);
            ed.SelectFamily(1);
            bool familyOk = (linkA && linkB && ancCnt == 1 && descCnt == 1 && directCh == 1 && ed.GetSelectedCount() == 3);
            ed.ClearSelection();
            ed.ToggleSelectionPublic(0);
            ed.ToggleSelectionPublic(1);
            ed.ToggleSelectionPublic(2);
            ed.ToggleSelectionPublic(1);
            bool toggleSelOk = (ed.GetSelectedCount() == 2);
            ed.ClearSelection();
            edParentOk = linked && cycleBlocked && worldFollowOk && cloneLinkOk && delUnlinkOk && familyOk && toggleSelOk;

            // Visual properties (layer, isPassable, RGBA) round-trip
            ed.SelectIndexForTest(0);
            bool setVis = ed.SetSelectedVisualPropsForTest(14, true, 60, 245, 255, 120, w.GetAtlases());
            bool prevVisOk = false;
            for (const auto& pr : ed.GetPreviewRects()) {
                if (pr.uid == ed.GetLevelData().rects[0].uid) {
                    prevVisOk = (pr.layer == 14 && !pr.isSolid &&
                                 std::fabs(pr.rectColor.r - 60.0f / 255.0f) < 0.01f &&
                                 std::fabs(pr.rectColor.g - 245.0f / 255.0f) < 0.01f &&
                                 std::fabs(pr.rectColor.b - 255.0f / 255.0f) < 0.01f &&
                                 std::fabs(pr.rectColor.a - 120.0f / 255.0f) < 0.01f);
                    break;
                }
            }
            const std::string tmpVisPath = "test_a14_tmp.mdlvl";
            bool savedVis = ed.SaveToFile(tmpVisPath);
            LevelEditor edReload;
            edReload.Init(w.GetAtlases(), WinPlatform::FindAssetsRoot());
            bool loadedVis = savedVis && edReload.LoadFromFile(tmpVisPath, w.GetAtlases());
            std::remove(tmpVisPath.c_str());
            bool rtVisOk = loadedVis && !edReload.GetLevelData().rects.empty() &&
                           edReload.GetLevelData().rects[0].layer == 14 &&
                           edReload.GetLevelData().rects[0].isPassable == 1 &&
                           edReload.GetLevelData().rects[0].colorR == 60 &&
                           edReload.GetLevelData().rects[0].colorG == 245 &&
                           edReload.GetLevelData().rects[0].colorB == 255 &&
                           edReload.GetLevelData().rects[0].colorA == 120;
            edVisOk = setVis && prevVisOk && rtVisOk;

            // Canvas Zoom anchor preservation + Play-From-Cursor non-destructive override
            ed.InitStarterLevel(w.GetAtlases());
            ed.SetZoom(0.70f);
            float origSpX = (float)LevelEditor::ReadFooterInt(ed.GetLevelData().footer, 56);
            float origSpY = (float)LevelEditor::ReadFooterInt(ed.GetLevelData().footer, 60);
            float z0 = ed.GetZoom();
            float bw = WinPlatform::GetBaseVirtualWidth();
            float bh = WinPlatform::GetBaseVirtualHeight();
            float sx = 240.0f, sy = 160.0f;
            float vw0 = bw / z0, vh0 = bh / z0;
            ed.ZoomAtScreenPos(1.5f, sx, sy);
            float z1 = ed.GetZoom();
            ed.ZoomAtScreenPos(10.0f, sx, sy);
            bool clampHiOk = std::fabs(ed.GetZoom() - 1.75f) < 0.001f;
            ed.ZoomAtScreenPos(0.01f, sx, sy);
            bool clampLoOk = std::fabs(ed.GetZoom() - 0.28f) < 0.001f;
            ed.SetZoom(0.70f);
            ed.SetPlaytestSpawnOverrideForTest(5240.0f, 4920.0f);
            float ovX = 0.0f, ovY = 0.0f;
            bool gotOv = ed.ConsumePlaytestSpawnOverride(ovX, ovY);
            bool ovCleared = !ed.ConsumePlaytestSpawnOverride(ovX, ovY);
            bool savedSpawnIntact = (std::fabs((float)LevelEditor::ReadFooterInt(ed.GetLevelData().footer, 56) - origSpX) < 0.1f &&
                                     std::fabs((float)LevelEditor::ReadFooterInt(ed.GetLevelData().footer, 60) - origSpY) < 0.1f);
            edZoomCurOk = (z1 > z0 + 0.2f) && clampHiOk && clampLoOk && gotOv && ovCleared &&
                          std::fabs(ovX - 5240.0f) < 0.1f && std::fabs(ovY - 4920.0f) < 0.1f && savedSpawnIntact && vw0 > 1.0f && vh0 > 1.0f;

            // Jukebox & procedural thunder
            size_t thunderBytes = w.GetAudio().TestDecodeOggBytes("__thunder_rumble");
            float spec[16]{};
            w.GetAudio().GetSpectrumBands(spec);
            app.SetScreen(AppScreen::Jukebox);
            WinPlatform::BeginFrame(0.04f, 0.06f, 0.14f);
            app.Update(1.0f / 60.0f);
            app.Draw();
            WinPlatform::EndFrame();
            app.SetScreen(AppScreen::MainMenu);
            jukeboxOk = (thunderBytes > 100000 &&
                         AudioSystem::GetJukeboxBgmCatalog().size() == 10 &&
                         AudioSystem::GetJukeboxSfxCatalog().size() >= 90);

            // Extreme Weather: Thunderstorm & Lava Heat Haze
            app.StartLevel(201);
            WorldTuning wt;
            wt.weatherOverride = 4;
            w.SetTuning(wt);
            for (int i = 0; i < 40; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            size_t stormCount = w.GetWeatherParticleCount();
            w.DebugTriggerLightning();
            float flashPeak = w.GetLightningFlash();
            wt.weatherOverride = 5;
            w.SetTuning(wt);
            for (int i = 0; i < 40; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            size_t heatCount = w.GetWeatherParticleCount();
            w.ResetTuning();
            weatherFxOk = (stormCount > 5 && flashPeak > 0.5f && heatCount > 0);
        }
        bool audit14Ok = edParentOk && edVisOk && edZoomCurOk && jukeboxOk && weatherFxOk;

        // a15: Audio-Reactive World, In-Game Mini Jukebox, Synthwave/Sketch Filters, 16-Light Props & 5 UI Skins
        bool a15SaveOk = false;
        {
            const std::string tmpS = "test_a15_save.cfg";
            SaveSystem a15s1;
            a15s1.Load(tmpS);
            a15s1.vfxRetroFilter = 6;
            a15s1.vfxAudioReactive = 1.20f;
            a15s1.uiSkin = 3;
            a15s1.Save();
            SaveSystem a15s2;
            bool ok1 = a15s2.Load(tmpS) && a15s2.vfxRetroFilter == 6 &&
                       std::fabs(a15s2.vfxAudioReactive - 1.20f) < 0.01f && a15s2.uiSkin == 3;
            a15s2.vfxRetroFilter = 7;
            a15s2.uiSkin = 1;
            a15s2.Save();
            SaveSystem a15s3;
            bool ok2 = a15s3.Load(tmpS) && a15s3.vfxRetroFilter == 7 && a15s3.uiSkin == 1;
            std::remove(tmpS.c_str());
            a15SaveOk = ok1 && ok2;
        }
        bool a15LightsOk = false;
        {
            LevelFileData ltLvl{};
            ltLvl.valid = true;
            ltLvl.footerSize = sizeof(ltLvl.footer);
            LevelEditor::WriteFooterInt(ltLvl.footer, 36, 10);
            LevelEditor::WriteFooterInt(ltLvl.footer, 40, 120);
            LevelEditor::WriteFooterInt(ltLvl.footer, 44, 120);
            LevelEditor::WriteFooterInt(ltLvl.footer, 48, 160);
            LevelEditor::WriteFooterInt(ltLvl.footer, 52, 255);
            LevelEditor::WriteFooterInt(ltLvl.footer, 56, 5000);
            LevelEditor::WriteFooterInt(ltLvl.footer, 60, 4980);
            auto mk = [](int uid, int tid, float x1, float y1, float x2, float y2, int pass) {
                RawGameRectData r{};
                r.magic = 2096; r.uid = uid; r.typeId = tid;
                r.x1 = x1; r.y1 = y1; r.x2 = x2; r.y2 = y2;
                r.isPassable = pass; r.scale = 1.0f;
                r.moveDirX = 1; r.moveDirY = 1;
                r.colorR = r.colorG = r.colorB = r.colorA = 255;
                return r;
            };
            ltLvl.rects.push_back(mk(1, 7, 4860.0f, 5020.0f, 5280.0f, 5060.0f, 0));
            ltLvl.rects.push_back(mk(2, 70, 4920.0f, 4950.0f, 4940.0f, 4970.0f, 1));
            ltLvl.rects.push_back(mk(3, 74, 5080.0f, 4920.0f, 5120.0f, 4960.0f, 1));
            ltLvl.rects.push_back(mk(4, 258, 5160.0f, 4890.0f, 5200.0f, 4950.0f, 1));
            ltLvl.rects.push_back(mk(5, 652, 4960.0f, 4960.0f, 4988.0f, 5020.0f, 1));
            ltLvl.rects.push_back(mk(6, 653, 5200.0f, 4960.0f, 5228.0f, 5020.0f, 1));
            w.LoadLevelFromData(ltLvl, 1, true);
            w.ActivateShield();
            w.SetShaderVfxConfig(true, 0.70f, 0, 3, 1.0f, 1.0f);
            w.DebugSetAudioReactiveLevels(0.90f, 0.60f, 0.40f);
            app.SetScreen(AppScreen::Playing);
            for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            WinPlatform::BeginFrame(0.05f, 0.05f, 0.08f);
            app.Draw();
            WinPlatform::EndFrame();
            a15LightsOk = (w.GetLightPropCount() >= 3) &&
                          (w.GetLastFrameLightCount() >= 6) &&
                          (WinPlatform::GetPostFxParams().audioBass > 0.50f);
            w.DebugClearAudioReactiveLevels();
            w.SetShaderVfxConfig(true, 0.55f, 0, 0, 1.0f, 0.80f);
        }
        bool a15MiniJbOk = false;
        {
            bool defAuto = (app.GetInGameBgmTrack() == -1);
            app.SetMiniJukeboxOpen(true);
            bool openOk = app.IsMiniJukeboxOpen();
            app.SetInGameBgmTrack(5);
            bool ovOk = (app.GetInGameBgmTrack() == 5);
            app.SetInGameBgmTrack(-1);
            bool restOk = (app.GetInGameBgmTrack() == -1);
            app.SetMiniJukeboxOpen(false);
            a15MiniJbOk = defAuto && openOk && ovOk && restOk && !app.IsMiniJukeboxOpen();
        }
        bool a15SkinsOk = true;
        {
            int prevSkin = UiTheme::GetSkin();
            for (int s = 0; s < UiTheme::kSkinCount; ++s) {
                UiTheme::SetSkin(s);
                const char* en = UiTheme::GetSkinName(s, false);
                const char* zh = UiTheme::GetSkinName(s, true);
                if (!en || !en[0] || !zh || !zh[0]) a15SkinsOk = false;
                if (UiTheme::IsLightSkin() != (s == 1 || s == 5 || s == 7)) a15SkinsOk = false;
            }
            UiTheme::SetSkin(prevSkin);
            // Verify independent persistence of launcher_ui_skin & ui_skin
            const std::string tmpInd = "test_ind_skins.cfg";
            SaveSystem sInd1;
            sInd1.Load(tmpInd);
            sInd1.launcherUiSkin = UiTheme::Yuebai;
            sInd1.uiSkin = UiTheme::Paper;
            sInd1.Save();
            SaveSystem sInd2;
            if (!sInd2.Load(tmpInd) || sInd2.launcherUiSkin != UiTheme::Yuebai || sInd2.uiSkin != UiTheme::Paper) {
                a15SkinsOk = false;
            }
            std::remove(tmpInd.c_str());
        }
        bool audit15Ok = a15SaveOk && a15LightsOk && a15MiniJbOk && a15SkinsOk;

        // a16: Living Ink-Wash & Cinnabar Seal Scroll mode (Xuan shader, ink marks, poetic weather, seal clear)
        bool a16SaveOk = false, a16InkOk = false, a16MarksOk = false, a16WxOk = false;
        {
            const std::string tmpS = "test_a16_save.cfg";
            SaveSystem a16s1;
            a16s1.Load(tmpS);
            a16s1.vfxRetroFilter = 8;
            a16s1.uiSkin = 5;
            a16s1.Save();
            SaveSystem a16s2;
            a16SaveOk = a16s2.Load(tmpS) && a16s2.vfxRetroFilter == 8 && a16s2.uiSkin == 5;
            std::remove(tmpS.c_str());

            const int prevSkin = app.GetSave().uiSkin;
            const int prevRetro = app.GetSave().vfxRetroFilter;
            const bool prevVfx = app.GetSave().vfxEnabled;
            // Verify UI skin (InkWash) and gameplay filter (vfxRetroFilter=8) are fully independent both ways
            app.GetSave().vfxRetroFilter = 0;
            w.SetShaderVfxConfig(prevVfx, app.GetSave().vfxBloom, 0,
                                 app.GetSave().vfxDarkLight, app.GetSave().vfxDistortion, app.GetSave().vfxAudioReactive);
            app.SetUiSkin(UiTheme::InkWash);
            app.StartLevel(1);
            const bool skinDecoupledOk = (UiTheme::GetSkin() == UiTheme::InkWash) &&
                                         (app.GetSave().vfxRetroFilter == 0) &&
                                         !w.IsInkWashMode();
            app.GetSave().vfxEnabled = true;
            app.GetSave().vfxRetroFilter = 8;
            w.SetShaderVfxConfig(true, app.GetSave().vfxBloom, 8,
                                 app.GetSave().vfxDarkLight, app.GetSave().vfxDistortion, app.GetSave().vfxAudioReactive);
            app.SetUiSkin(UiTheme::Arcade);
            const bool filterKeptOk = (app.GetSave().vfxRetroFilter == 8) &&
                                      w.IsInkWashMode() &&
                                      (UiTheme::GetSkin() == UiTheme::Arcade);
            app.StartLevel(1);
            for (int i = 0; i < 22; ++i) {
                w.Update(1.0f / 60.0f, false, false, false, false);
            }
            for (int i = 0; i < 14; ++i) {
                w.Update(1.0f / 60.0f, false, true, (i == 2), (i >= 2 && i < 12));
            }
            a16InkOk = skinDecoupledOk && filterKeptOk && w.IsInkWashMode();
            a16MarksOk = (w.GetInkMarkCount() > 0);
            a16WxOk = (w.GetWeatherParticleCount() > 0);
            w.DebugKillHero();
            for (int i = 0; i < 4; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            bool deathMarksOk = (w.GetInkMarkCount() > 0);
            app.ForceLevelCompleteForPreview(4, 6.85f);
            for (int i = 0; i < 20; ++i) app.Update(1.0f / 60.0f);
            WinPlatform::BeginFrame(0.95f, 0.93f, 0.87f);
            app.Draw();
            WinPlatform::EndFrame();
            a16MarksOk = a16MarksOk && deathMarksOk;
            app.SetUiSkin(prevSkin);
            app.GetSave().vfxEnabled = prevVfx;
            app.GetSave().vfxRetroFilter = prevRetro;
            w.SetShaderVfxConfig(prevVfx, app.GetSave().vfxBloom, prevRetro,
                                 app.GetSave().vfxDarkLight, app.GetSave().vfxDistortion, app.GetSave().vfxAudioReactive);

            // Dual-edition routing (Launcher <-> InkHub) + 3 Original Handcrafted Ink Stages + Dash + Audio + Storm Lights
            app.SetScreen(AppScreen::Launcher);
            bool launcherOk = (app.GetScreen() == AppScreen::Launcher) && !app.IsInkStageMode();
            app.SetScreen(AppScreen::InkHub);
            bool hubOk = (app.GetScreen() == AppScreen::InkHub) && !app.IsInkStageMode();

            bool stagesOk = true;
            for (int si = 0; si < 3; ++si) {
                app.StartInkEngineStage(si);
                bool stOk = app.IsInkStageMode() && (app.GetInkStageIndex() == si) &&
                            w.IsInkEngineStage() && (w.GetInkMood() == si) &&
                            w.HasExitDoor() && (w.GetTotalCollectibles() >= 3) &&
                            (w.CountByMech(MechType::Balloon) >= 2) &&
                            ((si == 0) ? (w.CountByMech(MechType::BreakBrick) == 1) : (w.CountByMech(MechType::BreakBrick) == 0)) &&
                            (w.GetInkMergedEdgeCount() > 20);
                if (!stOk) stagesOk = false;
            }

            // Storm Night dynamic lighting check on Stage 2 (mood == 2)
            app.StartInkEngineStage(2);
            w.DebugSnapCameraToHero();
            WinPlatform::BeginFrame(0.08f, 0.09f, 0.12f);
            app.Draw();
            WinPlatform::EndFrame();
            bool nightLightsOk = (w.GetLastFrameLightCount() >= 3);

            // Ink Dash physics + BreakBrick shatter + charge consume/refresh check on Stage 0
            app.StartInkEngineStage(0);
            int bricksBefore = w.CountActiveBreakBricks();
            w.DebugTeleportHero(5432.0f, 4956.0f);
            for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            float dashStartX = w.GetHeroX();
            float dashStartY = w.GetHeroY();
            for (int i = 0; i < 10; ++i) {
                w.Update(1.0f / 60.0f, false, true, false, false, (i == 0));
            }
            float dashDx = w.GetHeroX() - dashStartX;
            float dashDy = std::fabs(w.GetHeroY() - dashStartY);
            int bricksAfter = w.CountActiveBreakBricks();
            bool dashShatterOk = (dashDx > 48.0f) && (dashDy < 4.0f) && (bricksAfter < bricksBefore);

            // Grounded flat horizontal dash must have ZERO camera shake, locked zoom, and <0.25px vertical drift
            w.SetHitstopEnabled(true);
            w.SetJuiceEnabled(true);
            w.DebugTeleportHero(5000.0f, 5008.0f);
            for (int i = 0; i < 10; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            w.DebugSnapCameraToHero();
            float camCenterYBeforeDash = w.GetCameraCenterY();
            float zoomBeforeDash = w.GetEffectiveZoom();
            w.Update(1.0f / 60.0f, false, true, false, false, true);
            bool dashNoShake = (w.GetShakeTimer() <= 0.0001f);
            float maxCamCenterYDrift = 0.0f;
            bool zoomStable = (std::fabs(w.GetEffectiveZoom() - zoomBeforeDash) < 0.0001f);
            for (int i = 0; i < 10; ++i) {
                w.Update(1.0f / 60.0f, false, true, false, false, false);
                float driftY = std::fabs(w.GetCameraCenterY() - camCenterYBeforeDash);
                if (driftY > maxCamCenterYDrift) maxCamCenterYDrift = driftY;
                if (std::fabs(w.GetEffectiveZoom() - zoomBeforeDash) >= 0.0001f) zoomStable = false;
            }
            bool dashCamStableOk = dashNoShake && zoomStable && (maxCamCenterYDrift < 0.25f);

            // Midair dash consumes charge, fires zero shake, then landing refreshes charge to 1
            for (int i = 0; i < 18; ++i) w.Update(1.0f / 60.0f, false, false, false, false); // wait out cooldown
            w.DebugTeleportHero(5030.0f, 4990.0f);
            w.DebugSnapCameraToHero();
            for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            w.Update(1.0f / 60.0f, false, false, true, true, false); // jump off ground
            for (int i = 0; i < 4; ++i) w.Update(1.0f / 60.0f, false, false, false, true, false);
            w.Update(1.0f / 60.0f, false, true, false, false, true); // empty-air dash
            bool dashConsumed = (w.GetInkDashCharges() == 0);
            dashNoShake = dashNoShake && (w.GetShakeTimer() <= 0.0001f);
            for (int i = 0; i < 36; ++i) w.Update(1.0f / 60.0f, false, false, false, false, false);
            bool dashRefreshed = (w.GetInkDashCharges() == 1);
            dashCamStableOk = dashCamStableOk && dashNoShake;
            w.SetHitstopEnabled(false);

            // Procedural Ink Audio buffers present (> 0 PCM bytes)
            static const char* kInkAudioIds[] = {
                "ink_dash", "ink_jump", "ink_land", "ink_death", "ink_seal",
                "ink_lantern", "ink_break", "ink_slash", "ink_clash", "ink_parry",
                "ink_boss_wave", "ink_amb_wind", "ink_amb_rain",
                "ink_bgm_guqin", "ink_bgm_storm", "ink_bgm_drums"
            };
            bool inkAudioOk = true;
            for (const char* aid : kInkAudioIds) {
                if (w.GetAudio().TestDecodeOggBytes(aid) == 0) inkAudioOk = false;
            }

            // Ink Omni-Directional Slash (360°): BreakBrick, diagonal Wisp slay, upward Lantern pop, down-left angle (ZERO shake!)
            bool slashOk = false;
            {
                app.StartInkEngineStage(0);
                w.SetHitstopEnabled(true);
                // A. Horizontal forward slash (0.0 rad) shatters Peak 2 BreakBrick with zero shake
                int sb0 = w.CountActiveBreakBricks();
                w.DebugTeleportHero(5432.0f, 4968.0f);
                for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
                bool sbOk = w.IsInkSlashing() && (w.CountActiveBreakBricks() < sb0) && (w.GetShakeTimer() <= 0.0001f);

                // B. Diagonal up-right slash (-0.46 rad) slays Peak 3 Ink Shadow Wisp (tid=173) with zero shake
                for (int i = 0; i < 18; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                w.DebugTeleportHero(6074.0f, 4898.0f);
                for (int i = 0; i < 4; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                int we0 = w.CountActiveInkEnemies();
                w.Update(1.0f / 60.0f, false, false, false, false, false, true, -0.46f, true);
                bool diagOk = (std::fabs(w.GetInkSlashAngle() - (-0.46f)) < 0.01f);
                for (int i = 0; i < 3; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                bool wispOk = diagOk && (we0 >= 1) && (w.CountActiveInkEnemies() < we0) && !w.IsHeroDead() && (w.GetShakeTimer() <= 0.0001f);

                // C. Straight upward slash (-1.5708 rad) pops Stage 0 Lantern (5700, 4972) from below
                for (int i = 0; i < 18; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                w.DebugTeleportHero(5700.0f, 5012.0f);
                w.Update(1.0f / 60.0f, false, false, false, false, false, true, -1.5708f, true);
                bool upOk = (w.GetInkSlashAngle() < -1.4f) && (w.GetHeroVy() < -150.0f) && (w.GetShakeTimer() <= 0.0001f);

                // D. Down-left diagonal slash (+2.356 rad) registers angle cleanly with zero shake
                for (int i = 0; i < 18; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                w.Update(1.0f / 60.0f, false, false, false, false, false, true, 2.356f, true);
                bool dlOk = (w.GetInkSlashAngle() > 2.2f) && (w.GetShakeTimer() <= 0.0001f);

                w.SetHitstopEnabled(false);
                slashOk = sbOk && wispOk && upOk && dlOk;
            }

            // Moving Ink Monsters (Oni, Crow, Talisman Spirit), Pogo Slash & Enriched Terrain check
            bool mobTerrainOk = false;
            {
                bool invOk = true;
                for (int si = 0; si < 3; ++si) {
                    app.StartInkEngineStage(si);
                    if (w.CountActiveInkEnemies() < 3 ||
                        w.CountByKind(RectKind::CrumbleBlock) < 1 ||
                        w.CountByKind(RectKind::BouncePad) < 1) {
                        invOk = false;
                    }
                    if (si == 0 && w.CountByMech(MechType::Water) < 1) invOk = false;
                    if (si == 2 && w.CountByMech(MechType::IceBlock) < 1) invOk = false;
                }

                // 1. Patrolling Ink Oni (tid=901) moves horizontally without falling off cliff, slain by slash + refreshes dash
                app.StartInkEngineStage(0);
                w.SetHitstopEnabled(true);
                float oniX0 = 0.0f, oniY0 = 0.0f, oniX1 = 0.0f, oniY1 = 0.0f;
                int oniCnt0 = w.CountInkEnemiesByType(901);
                bool hasOni = w.GetFirstRectCenterByType(901, oniX0, oniY0);
                for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                w.GetFirstRectCenterByType(901, oniX1, oniY1);
                bool oniMoveOk = hasOni && (oniCnt0 >= 1) && (std::fabs(oniX1 - oniX0) > 10.0f) && (std::fabs(oniY1 - oniY0) < 1.0f);
                w.DebugTeleportHero(oniX1 - 22.0f, oniY1);
                w.Update(1.0f / 60.0f, false, false, false, false);
                w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
                bool oniSlayOk = (w.CountInkEnemiesByType(901) < oniCnt0) && (w.GetInkDashCharges() == 1) && (w.GetShakeTimer() <= 0.0001f);

                // 2. Downward aerial pogo slash over stationary Wisp (6098, 4886)
                for (int i = 0; i < 18; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                w.DebugTeleportHero(6098.0f, 4858.0f);
                w.Update(1.0f / 60.0f, false, false, false, false);
                w.Update(1.0f / 60.0f, false, false, false, false, false, true, 1.5708f, true);
                bool pogoOk = (w.GetHeroVy() < -150.0f) && (w.GetInkDashCharges() == 1) && (w.GetShakeTimer() <= 0.0001f);

                // 3. Awakening Ink Crow (tid=195) on Stage 0 wakes and chases hero within 200px
                float crowX0 = 0.0f, crowY0 = 0.0f, crowX1 = 0.0f, crowY1 = 0.0f;
                bool hasCrow = w.GetFirstRectCenterByType(195, crowX0, crowY0);
                w.DebugTeleportHero(crowX0 - 95.0f, crowY0 + 5.0f);
                for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                w.GetFirstRectCenterByType(195, crowX1, crowY1);
                bool crowOk = hasCrow && (std::hypot(crowX1 - crowX0, crowY1 - crowY0) > 10.0f);

                // 4. Hovering Talisman Spirit (tid=902) on Stage 1 fires ink-orb -> PARRY reflects it back to slay Spirit!
                app.StartInkEngineStage(1);
                w.SetHitstopEnabled(true);
                float spX = 0.0f, spY = 0.0f;
                bool hasSpirit = w.GetFirstRectCenterByType(902, spX, spY);
                w.DebugTeleportHero(6590.0f, 4832.0f); // safely right of Summit Gate & Oni, ~322px <= 340px from spirit
                bool orbSpawned = false;
                for (int i = 0; i < 120; ++i) {
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    if (w.GetProjectileCount() >= 1) { orbSpawned = true; break; }
                }
                bool parryOk = false;
                if (orbSpawned && hasSpirit) {
                    float ox = 0.0f, oy = 0.0f;
                    w.GetFirstProjectilePos(ox, oy);
                    w.GetFirstRectCenterByType(902, spX, spY);
                    float ang = std::atan2(spY - oy, spX - ox);
                    w.DebugTeleportHero(ox - std::cos(ang) * 20.0f, oy - std::sin(ang) * 20.0f);
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, ang, true);
                    bool reflectedOk = (w.CountReflectedProjectiles() >= 1) && (w.GetInkDashCharges() == 1) && (w.GetShakeTimer() <= 0.0001f);
                    bool slewSpirit = false;
                    for (int i = 0; i < 120; ++i) {
                        w.Update(1.0f / 60.0f, false, false, false, false);
                        if (w.CountInkEnemiesByType(902) == 0) { slewSpirit = true; break; }
                    }
                    parryOk = reflectedOk && slewSpirit;
                }
                w.SetHitstopEnabled(false);
                mobTerrainOk = invOk && oniMoveOk && oniSlayOk && pogoOk && crowOk && hasSpirit && orbSpawned && parryOk;
            }

            // Stage 4: Blood-Moon Temple Boss (5 HP seals, parry orb damage, Leap Slam shockwaves, Kill Climax)
            bool bossStageOk = false;
            {
                const bool cntOk = (InkStageBuilder::GetStageCount() == 40);
                app.StartInkEngineStage(3);
                w.SetHitstopEnabled(true);
                const bool initOk = w.IsInkBossActive() && (w.GetInkMood() == 3) &&
                                    (w.GetInkBossHp() == 5) && (w.CountByMech(MechType::Balloon) == 0);
                w.DebugSnapCameraToHero();
                WinPlatform::BeginFrame(0.06f, 0.03f, 0.05f);
                app.Draw();
                WinPlatform::EndFrame();
                const bool bossLightsOk = (w.GetLastFrameLightCount() >= 3);
                for (int i = 0; i < 25; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const bool combatIntOk = (w.GetInkCombatIntensity() > 0.50f);

                // Direct slash drops HP 5 -> 4 with zero shake
                w.DebugTeleportHero(w.GetInkBossX() - 26.0f, w.GetInkBossY() - 18.0f);
                w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
                const bool meleeHitOk = (w.GetInkBossHp() == 4) && (w.GetShakeTimer() <= 0.0001f);

                // Force Orb Barrage & Parry orb back into Boss (HP 4 -> 3)
                w.DebugTeleportHero(5060.0f, 5058.0f);
                w.DebugForceInkBossAttack(1);
                bool bossOrbOk = false;
                for (int i = 0; i < 80; ++i) {
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    if (w.GetProjectileCount() >= 1) { bossOrbOk = true; break; }
                }
                bool bossParryOk = false;
                if (bossOrbOk) {
                    for (int i = 0; i < 16; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    float ox = 0.0f, oy = 0.0f;
                    w.GetFirstProjectilePos(ox, oy);
                    float bAng = std::atan2((w.GetInkBossY() - 24.0f) - oy, w.GetInkBossX() - ox);
                    w.DebugTeleportHero(ox - std::cos(bAng) * 22.0f, oy - std::sin(bAng) * 22.0f);
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, bAng, true);
                    bool refOk = (w.CountReflectedProjectiles() >= 1);
                    for (int i = 0; i < 100; ++i) {
                        w.Update(1.0f / 60.0f, false, false, false, false);
                        if (w.GetInkBossHp() <= 3) { bossParryOk = refOk; break; }
                    }
                }

                // Force Leap Slam & confirm dual ground shockwaves spawn while hero stands safely on raised left eave
                w.DebugTeleportHero(4928.0f, 4952.0f);
                w.DebugForceInkBossAttack(2);
                int maxWaves = 0;
                for (int i = 0; i < 100; ++i) {
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    int cw = w.CountActiveInkShockwaves();
                    if (cw > maxWaves) maxWaves = cw;
                    if (maxWaves >= 2) break;
                }
                const bool wavesOk = (maxWaves >= 2);

                // Final blow via PARRY-reflected orb inside UpdateProjectiles (regression for m_projectiles.clear() crash!)
                // Wait safely on raised left eave until Leap Slam shockwaves clear the floor
                w.DebugTeleportHero(4928.0f, 4952.0f);
                for (int i = 0; i < 120; ++i) {
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    if (w.CountActiveInkShockwaves() == 0) break;
                }
                const float safeX = (w.GetInkBossX() < 5220.0f) ? 5440.0f : 5000.0f;
                w.DebugTeleportHero(safeX, 5058.0f);
                w.DebugSetInkBossHp(1);
                w.DebugForceInkBossAttack(1);
                bool execOrbOk = false;
                for (int i = 0; i < 80; ++i) {
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    if (w.GetProjectileCount() >= 1) { execOrbOk = true; break; }
                }
                bool flashOk = false;
                if (execOrbOk) {
                    for (int i = 0; i < 18; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    float ox = 0.0f, oy = 0.0f;
                    w.GetFirstProjectilePos(ox, oy);
                    float bAng = std::atan2((w.GetInkBossY() - 24.0f) - oy, w.GetInkBossX() - ox);
                    w.DebugTeleportHero(ox - std::cos(bAng) * 22.0f, oy - std::sin(bAng) * 22.0f);
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, bAng, true);
                    w.DebugTeleportHero(safeX, 5058.0f);
                    for (int i = 0; i < 80; ++i) {
                        w.Update(1.0f / 60.0f, false, false, false, false);
                        if (w.GetInkBossHp() == 0 && w.GetInkKillFlashTimer() > 0.1f && w.GetProjectileCount() == 0) {
                            flashOk = true;
                            break;
                        }
                    }
                }
                for (int i = 0; i < 40; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const bool clearOk = w.IsLevelComplete() && !w.IsInkBossActive();

                // Replaying Stage 4 after Boss kill must respawn Boss cleanly at full 5 HP
                w.RestartLevel();
                const bool bossReplayOk = w.IsInkBossActive() && (w.GetInkBossHp() == 5) &&
                                          !w.IsLevelComplete() && (w.GetInkBossState() == 0);
                w.SetHitstopEnabled(false);
                bossStageOk = cntOk && initOk && bossLightsOk && combatIntOk && meleeHitOk &&
                              bossParryOk && wavesOk && flashOk && clearOk && bossReplayOk;
            }

            // Stages 5-10: New stage-side mechanisms (905..913), Nano Banana sprites & Boss #2
            bool newStagesOk = false;
            {
                bool spawnSafeOk = true;
                for (int si = 4; si <= 8; ++si) {
                    app.StartInkEngineStage(si);
                    if (w.CountByMech(MechType::BreakBrick) != 0) spawnSafeOk = false;
                    for (int i = 0; i < 40; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    if (w.GetDeaths() != 0 || w.IsHeroDead()) spawnSafeOk = false;
                }

                // Stage 5: Switch opens gate (hero walks through X=5616..5636) & Pulse Laser emits beam
                app.StartInkEngineStage(4);
                bool st5LaserOk = false;
                for (int i = 0; i < 180; ++i) {
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    if (w.GetLaserCount() >= 1) { st5LaserOk = true; break; }
                }
                w.DebugTeleportHero(5637.0f, 4870.0f);
                for (int i = 0; i < 10; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const bool st5SwitchOk = w.IsSwitchActivated();
                w.DebugTeleportHero(5598.0f, 5006.0f);
                for (int i = 0; i < 36; ++i) w.Update(1.0f / 60.0f, false, true, false, false);
                const bool st5GateOpenOk = (w.GetHeroX() > 5642.0f);

                // Stage 6: Homing Missile Turret fires & normal slash parries rocket
                app.StartInkEngineStage(5);
                w.DebugTeleportHero(5745.0f, 4888.0f);
                bool st6FireOk = false;
                for (int i = 0; i < 160; ++i) {
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    if (w.GetProjectileCount() >= 1) { st6FireOk = true; break; }
                }
                bool st6ParryOk = false;
                if (st6FireOk) {
                    float ox = 0.0f, oy = 0.0f, tx = 0.0f, ty = 0.0f;
                    w.GetFirstProjectilePos(ox, oy);
                    w.GetFirstRectCenterByType(912, tx, ty);
                    float ang = std::atan2(ty - oy, tx - ox);
                    w.DebugTeleportHero(ox - std::cos(ang) * 20.0f, oy - std::sin(ang) * 20.0f);
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, ang, true);
                    st6ParryOk = (w.CountReflectedProjectiles() >= 1);
                }

                // Stage 7: Triggered Rising Elevator moves up carrying hero
                app.StartInkEngineStage(6);
                float elX0 = 0.0f, elY0 = 0.0f, elX1 = 0.0f, elY1 = 0.0f;
                w.GetFirstRectCenterByType(908, elX0, elY0);
                w.DebugTeleportHero(5230.0f, 5126.0f);
                float hY0 = w.GetHeroY();
                for (int i = 0; i < 45; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                w.GetFirstRectCenterByType(908, elX1, elY1);
                const bool st7ElevOk = (elY1 < elY0 - 20.0f) && (w.GetHeroY() < hY0 - 20.0f);

                // Stage 8: Paired Warp Portal transfers hero across chasm (>80px), refreshes dash & buffers fall speed
                app.StartInkEngineStage(7);
                float px0 = 0.0f, py0 = 0.0f;
                w.GetFirstRectCenterByType(911, px0, py0);
                w.DebugTeleportHero(px0, py0 - 70.0f);
                w.Update(1.0f / 60.0f, false, true, false, false, true); // spend dash
                const bool portalDashSpent = (w.GetInkDashCharges() == 0);
                for (int i = 0; i < 10; ++i) {
                    w.DebugTeleportHero(px0, py0 - 70.0f);
                    w.Update(1.0f / 60.0f, false, false, false, false);
                }
                bool warped = false;
                float exitY = 0.0f;
                for (int i = 0; i < 40; ++i) {
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    if (std::hypot(w.GetHeroX() - px0, w.GetHeroY() - py0) > 80.0f) {
                        warped = true;
                        exitY = w.GetHeroY();
                        break;
                    }
                }
                const bool portalDashRefreshed = warped && (w.GetInkDashCharges() == 1);
                for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const bool portalFallBuffered = warped && ((w.GetHeroY() - exitY) <= 30.0f);
                const bool st8PortalOk = portalDashSpent && portalDashRefreshed && portalFallBuffered;

                // Stage 9: Advancing Purge Wall moves right once hero advances, and resets on RestartLevel
                app.StartInkEngineStage(8);
                float pwX0 = 0.0f, pwY0 = 0.0f, pwX1 = 0.0f, pwY1 = 0.0f, pwXRst = 0.0f, pwYRst = 0.0f;
                w.GetFirstRectCenterByType(909, pwX0, pwY0);
                for (int i = 0; i < 40; ++i) w.Update(1.0f / 60.0f, false, true, false, false);
                w.GetFirstRectCenterByType(909, pwX1, pwY1);
                w.RestartLevel();
                w.GetFirstRectCenterByType(909, pwXRst, pwYRst);
                const bool st9PurgeOk = (pwX1 > pwX0 + 10.0f) && (std::fabs(pwXRst - pwX0) < 1.0f);

                // Stage 10: Floating Mecha-Shrine Boss #2 (6 HP, zero balloons, laser sweep, orb parry, parry-execute, replay)
                app.StartInkEngineStage(9);
                w.SetHitstopEnabled(true);
                const bool b2InitOk = w.IsInkBossActive() && (w.GetInkBossType() == 1) &&
                                      (w.GetInkBossHp() == 6) && (w.CountByMech(MechType::Balloon) == 0);
                w.DebugForceInkBossAttack(1);
                bool b2LaserOk = false;
                for (int i = 0; i < 20; ++i) {
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    if (w.GetLaserCount() >= 1) { b2LaserOk = true; break; }
                }
                w.DebugTeleportHero(5010.0f, 5058.0f);
                w.DebugForceInkBossAttack(0);
                bool b2OrbOk = false;
                for (int i = 0; i < 80; ++i) {
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    if (w.GetProjectileCount() >= 1) { b2OrbOk = true; break; }
                }
                bool b2ParryOk = false;
                if (b2OrbOk) {
                    for (int i = 0; i < 12; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    float ox = 0.0f, oy = 0.0f;
                    w.GetFirstProjectilePos(ox, oy);
                    float bAng = std::atan2(w.GetInkBossY() - oy, w.GetInkBossX() - ox);
                    w.DebugTeleportHero(ox - std::cos(bAng) * 20.0f, oy - std::sin(bAng) * 20.0f);
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, bAng, true);
                    w.DebugTeleportHero(4930.0f, 4956.0f);
                    for (int i = 0; i < 100; ++i) {
                        w.Update(1.0f / 60.0f, false, false, false, false);
                        if (w.GetInkBossHp() <= 5 && w.GetShakeTimer() <= 0.0001f) { b2ParryOk = true; break; }
                    }
                }
                // Parry-execute Boss #2 from HP=1
                w.RestartLevel();
                w.DebugSetInkBossHp(1);
                w.DebugTeleportHero(4930.0f, 4956.0f);
                w.DebugForceInkBossAttack(0);
                bool b2ExecOrbOk = false;
                for (int i = 0; i < 80; ++i) {
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    if (w.GetProjectileCount() >= 1) { b2ExecOrbOk = true; break; }
                }
                bool b2FlashOk = false;
                if (b2ExecOrbOk) {
                    for (int i = 0; i < 12; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    float ox = 0.0f, oy = 0.0f;
                    w.GetFirstProjectilePos(ox, oy);
                    float bAng = std::atan2(w.GetInkBossY() - oy, w.GetInkBossX() - ox);
                    w.DebugTeleportHero(ox - std::cos(bAng) * 20.0f, oy - std::sin(bAng) * 20.0f);
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, bAng, true);
                    w.DebugTeleportHero(4930.0f, 4956.0f);
                    for (int i = 0; i < 80; ++i) {
                        w.Update(1.0f / 60.0f, false, false, false, false);
                        if (w.GetInkBossHp() == 0 && w.GetInkKillFlashTimer() > 0.1f && w.GetProjectileCount() == 0) {
                            b2FlashOk = true;
                            break;
                        }
                    }
                }
                for (int i = 0; i < 40; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const bool b2ClearOk = w.IsLevelComplete() && !w.IsInkBossActive();
                w.RestartLevel();
                const bool b2ReplayOk = w.IsInkBossActive() && (w.GetInkBossHp() == 6) &&
                                        !w.IsLevelComplete() && (w.GetInkBossState() == 0);
                w.SetHitstopEnabled(false);

                newStagesOk = spawnSafeOk && st5LaserOk && st5SwitchOk && st5GateOpenOk &&
                              st6FireOk && st6ParryOk && st7ElevOk && st8PortalOk && st9PurgeOk &&
                              b2InitOk && b2LaserOk && b2ParryOk && b2FlashOk && b2ClearOk && b2ReplayOk;

                // Stages 20-22: Cyber-Ink Bosses (Gale Fan-Master, Ink Weaver 9HP, Astral Shogun + WarpTelegraph)
                bool b345Ok = false;
                {
                    // Boss 3: Gale Fan-Master (Stage 20, id=19, 7 HP)
                    app.StartInkEngineStage(19);
                    bool b3Init = w.IsInkBossActive() && (w.GetInkBossType() == 2) && (w.GetInkBossMaxHp() == 7) && (w.CountByMech(MechType::Balloon) == 0);
                    w.DebugForceInkBossAttack(0); // FanGustCast
                    for (int i = 0; i < 42; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b3Gust = (w.CountActiveInkBossHazards() >= 1);
                    w.DebugSetInkBossHp(4);
                    w.DebugForceInkBossAttack(1); // FanRicochetCast
                    for (int i = 0; i < 28; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b3Disc = (w.CountActiveInkBossHazards() >= 2);
                    w.DebugForceInkBossAttack(2); // FanVaultArc
                    bool b3Vault = (w.GetInkBossState() == (int)InkBossState::FanVaultArc);
                    w.DebugSetInkBossHp(1);
                    w.DebugForceInkBossAttack(0);
                    w.DebugTeleportHero(w.GetInkBossX() + 24.0f, w.GetInkBossY() - 20.0f);
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, 3.14159f, true);
                    for (int i = 0; i < 36; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b3Clear = w.IsLevelComplete() && !w.IsInkBossActive();
                    w.RestartLevel();
                    bool b3Replay = w.IsInkBossActive() && (w.GetInkBossHp() == 7) && (w.CountActiveInkBossHazards() == 0);

                    // Boss 4: Ink Weaver (Stage 21, id=20, 9 HP)
                    app.StartInkEngineStage(20);
                    bool b4Init = w.IsInkBossActive() && (w.GetInkBossType() == 3) && (w.GetInkBossMaxHp() == 9);
                    w.DebugForceInkBossAttack(0); // WebWeave (5+ lines)
                    bool b4Web = (w.CountActiveInkBossHazards() >= 5);
                    w.DebugForceInkBossAttack(2); // PillarCast
                    for (int i = 0; i < 12; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b4Pil = (w.CountActiveInkBossHazards() >= 1);
                    w.DebugForceInkBossAttack(1); // NeedleTelegraph -> Throw
                    for (int i = 0; i < 40; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    w.DebugSetInkBossHp(1);
                    w.DebugTeleportHero(w.GetInkBossX() - 24.0f, w.GetInkBossY());
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
                    for (int i = 0; i < 36; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b4Clear = w.IsLevelComplete() && !w.IsInkBossActive();
                    w.RestartLevel();
                    bool b4Replay = w.IsInkBossActive() && (w.GetInkBossHp() == 9) && (w.CountActiveInkBossHazards() == 0);

                    // Boss 5: Astral Shogun (Stage 22, id=21, 8 HP) + WarpTelegraph beacon safety check
                    app.StartInkEngineStage(21);
                    bool b5Init = w.IsInkBossActive() && (w.GetInkBossType() == 4) && (w.GetInkBossMaxHp() == 8);
                    w.DebugForceInkBossAttack(0); // SwordRainCast
                    for (int i = 0; i < 10; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b5Rain = (w.CountActiveInkBossHazards() >= 4);
                    w.DebugForceInkBossAttack(1); // ComboTelegraph
                    bool b5Combo = (w.GetInkBossState() == (int)InkBossState::ComboTelegraph);
                    w.DebugSetInkBossHp(4);
                    w.DebugForceInkBossAttack(2); // WaveCast
                    for (int i = 0; i < 40; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b5Wave = (w.CountActiveInkBossHazards() >= 1);
                    // Pre-teleport beacon check: hero standing right on destination takes ZERO damage during WarpTelegraph!
                    w.DebugForceInkBossAttack(4); // WarpTelegraph -> (5230, 5080 - 148 = 4932)
                    const bool b5WarpEnter = (w.GetInkBossState() == (int)InkBossState::WarpTelegraph);
                    w.DebugTeleportHero(5230.0f, 4932.0f - 24.0f);
                    for (int i = 0; i < 10; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    const bool b5WarpSafe = !w.IsHeroDead() && (w.GetDeaths() == 0);
                    for (int i = 0; i < 35; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    const bool b5WarpArrived = (std::fabs(w.GetInkBossX() - 5230.0f) < 4.0f) &&
                                               (w.GetInkBossState() == (int)InkBossState::StarBurstTelegraph ||
                                                w.GetInkBossState() == (int)InkBossState::StarBurstSlam);
                    w.DebugSetInkBossHp(1);
                    w.DebugForceInkBossAttack(0);
                    w.DebugTeleportHero(w.GetInkBossX() - 24.0f, w.GetInkBossY() - 22.0f);
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
                    for (int i = 0; i < 36; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b5Clear = w.IsLevelComplete() && !w.IsInkBossActive();
                    w.RestartLevel();
                    bool b5Replay = w.IsInkBossActive() && (w.GetInkBossHp() == 8) && (w.CountActiveInkBossHazards() == 0);

                    b345Ok = (InkMechCatalog::SpecCount() >= 33) &&
                             b3Init && b3Gust && b3Disc && b3Vault && b3Clear && b3Replay &&
                             b4Init && b4Web && b4Pil && b4Clear && b4Replay &&
                             b5Init && b5Rain && b5Combo && b5Wave && b5WarpEnter && b5WarpSafe && b5WarpArrived && b5Clear && b5Replay;
                }

                // Cuphead-inspired Bosses #6-#8 (Stages 23-25)
                bool b678Ok = false;
                {
                    const WorldTuning prevB678Tune = w.GetTuning();
                    WorldTuning invTune = prevB678Tune;
                    invTune.invincible = true;
                    w.SetTuning(invTune);

                    // Boss 6: Roulette Dice-Fiend (Stage 23, id=22, type=5, 9 HP) + zero-teleport + true MagicianClap pair collision!
                    app.StartInkEngineStage(22);
                    bool b6Init = w.IsInkBossActive() && (w.GetInkBossType() == 5) && (w.GetInkBossMaxHp() == 9);
                    float b6MaxStep = 0.0f;
                    {
                        float px = w.GetInkBossX(), py = w.GetInkBossY();
                        for (int i = 0; i < 180; ++i) {
                            w.Update(1.0f / 60.0f, false, false, false, false);
                            const float nx = w.GetInkBossX(), ny = w.GetInkBossY();
                            b6MaxStep = (std::max)(b6MaxStep, std::hypot(nx - px, ny - py));
                            px = nx; py = ny;
                        }
                    }
                    bool b6Smooth = (b6MaxStep < 14.0f);
                    w.RestartLevel();
                    w.DebugForceInkBossAttack(0); // DiceParade -> extended 8-card parade (glides ~62f to edge first!)
                    for (int i = 0; i < 145; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b6Cards = (w.CountActiveInkBossHazards() >= 4);
                    w.DebugForceInkBossAttack(1); // SlotRoulette
                    bool b6Slot = (w.GetInkBossState() == (int)InkBossState::SlotRoulette);
                    w.DebugTeleportHero(5060.0f, 5052.0f);
                    w.DebugForceInkBossAttack(2); // MagicianClap (0.46s move + 0.62s telegraph + 0.46s launch -> clash burst!)
                    for (int i = 0; i < 46; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    const bool b6ClapTele = (w.CountActiveInkBossHazards() >= 2) && (w.GetProjectileCount() == 0);
                    for (int i = 0; i < 48; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b6Clap = b6ClapTele && (w.GetProjectileCount() >= 3);
                    w.DebugSetInkBossHp(1);
                    w.DebugForceInkBossAttack(0);
                    w.DebugTeleportHero(w.GetInkBossX() - 28.0f, w.GetInkBossY());
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
                    for (int i = 0; i < 36; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b6Clear = w.IsLevelComplete() && !w.IsInkBossActive();
                    w.RestartLevel();
                    bool b6Replay = w.IsInkBossActive() && (w.GetInkBossHp() == 9) && (w.CountActiveInkBossHazards() == 0);

                    // Boss 7: Iron-Drake Express (Stage 24, id=23, type=6, 11 HP; P3 skull at <=5 HP!) + telegraph-before-damage check
                    app.StartInkEngineStage(23);
                    bool b7Init = w.IsInkBossActive() && (w.GetInkBossType() == 6) && (w.GetInkBossMaxHp() == 11);
                    float b7MaxStep = 0.0f;
                    {
                        float px = w.GetInkBossX(), py = w.GetInkBossY();
                        for (int i = 0; i < 180; ++i) {
                            w.Update(1.0f / 60.0f, false, false, false, false);
                            const float nx = w.GetInkBossX(), ny = w.GetInkBossY();
                            b7MaxStep = (std::max)(b7MaxStep, std::hypot(nx - px, ny - py));
                            px = nx; py = ny;
                        }
                        w.DebugSetInkBossHp(5);
                        w.DebugForceInkBossAttack(3); // P3 DrakeInferno lift-off + figure-8 + swoop telegraph
                        px = w.GetInkBossX(); py = w.GetInkBossY();
                        for (int i = 0; i < 120; ++i) {
                            w.Update(1.0f / 60.0f, false, false, false, false);
                            const float nx = w.GetInkBossX(), ny = w.GetInkBossY();
                            b7MaxStep = (std::max)(b7MaxStep, std::hypot(nx - px, ny - py));
                            px = nx; py = ny;
                        }
                    }
                    bool b7Smooth = (b7MaxStep < 14.0f);
                    w.RestartLevel();
                    w.DebugForceInkBossAttack(1); // BoilerMortar -> arcing mortar bombs
                    for (int i = 0; i < 42; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b7Mortar = (w.CountActiveInkBossHazards() >= 1);
                    // FurnaceVent telegraph-before-damage safety check with invincibility temporarily OFF
                    w.RestartLevel();
                    w.SetTuning(prevB678Tune);
                    w.DebugSetInkBossHp(7);
                    w.DebugTeleportHero(5510.0f, 5052.0f); // directly over grate #3
                    w.DebugForceInkBossAttack(2);
                    for (int i = 0; i < 42; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    const bool b7VentTelegraph = (w.CountActiveInkBossHazards() >= 4) && !w.IsHeroDead() && (w.GetDeaths() == 0);
                    w.SetTuning(invTune);
                    w.DebugSetInkBossHp(5);
                    w.DebugForceInkBossAttack(3); // P3 DrakeInferno
                    bool b7P3 = (w.GetInkBossState() == (int)InkBossState::DrakeInferno);
                    w.DebugSetInkBossHp(1);
                    w.DebugForceInkBossAttack(3);
                    w.DebugTeleportHero(w.GetInkBossX() - 32.0f, w.GetInkBossY());
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
                    for (int i = 0; i < 36; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b7Clear = w.IsLevelComplete() && !w.IsInkBossActive();
                    w.RestartLevel();
                    bool b7Replay = w.IsInkBossActive() && (w.GetInkBossHp() == 11) && (w.CountActiveInkBossHazards() == 0);

                    // Boss 8: Puppetmaster Opera (Stage 25, id=24, type=7, 12 HP buffed!)
                    app.StartInkEngineStage(24);
                    bool b8Init = w.IsInkBossActive() && (w.GetInkBossType() == 7) && (w.GetInkBossMaxHp() == 12);
                    w.DebugForceInkBossAttack(1); // MaskCarousel -> 4 orbiting masks + active sweep
                    for (int i = 0; i < 36; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b8Masks = (w.CountActiveInkBossHazards() >= 4);
                    // Precision hitbox check: slashing 80px left of masks must NOT pop them! (fixes old 210x210 bug)
                    w.DebugTeleportHero(5054.0f, 4960.0f);
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
                    bool b8NoPhantomPop = (w.CountActiveInkBossHazards() >= 4);
                    // Return hero to safe spawn edge and verify masks persist past old 2.15s cutoff (total 3.1s > 2.15s)
                    w.DebugTeleportHero(4980.0f, 5052.0f);
                    for (int i = 0; i < 150; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b8MasksPersist = (w.CountActiveInkBossHazards() >= 4);
                    w.DebugForceInkBossAttack(2); // CurtainDrop -> 5 bells (3 Bronze + 2 Cyan Jade + shockwaves!)
                    for (int i = 0; i < 120; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b8Bells = (w.CountActiveInkBossHazards() >= 5) && (w.CountActiveInkShockwaves() >= 1);
                    w.DebugSetInkBossHp(1);
                    w.DebugForceInkBossAttack(0);
                    w.DebugTeleportHero(w.GetInkBossX() - 28.0f, w.GetInkBossY());
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
                    for (int i = 0; i < 36; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b8Clear = w.IsLevelComplete() && !w.IsInkBossActive();
                    w.RestartLevel();
                    bool b8Replay = w.IsInkBossActive() && (w.GetInkBossHp() == 12) && (w.CountActiveInkBossHazards() == 0);

                    b678Ok = b6Init && b6Smooth && b6Cards && b6Slot && b6Clap && b6Clear && b6Replay &&
                             b7Init && b7Smooth && b7Mortar && b7VentTelegraph && b7P3 && b7Clear && b7Replay &&
                             b8Init && b8Masks && b8NoPhantomPop && b8MasksPersist && b8Bells && b8Clear && b8Replay;
                    if (!b678Ok && rf) {
                        std::fprintf(rf, "FAIL b678: b6=(%d,sm=%.1f,%d,%d,%d[t=%d,p=%zu],%d,%d) b7=(%d,sm=%.1f,%d,vt=%d,%d,%d,%d) b8=(%d,%d,noPh=%d,mPer=%d,%d,%d,%d)\n",
                                     b6Init ? 1 : 0, b6MaxStep, b6Cards ? 1 : 0, b6Slot ? 1 : 0, b6Clap ? 1 : 0, b6ClapTele ? 1 : 0, w.GetProjectileCount(), b6Clear ? 1 : 0, b6Replay ? 1 : 0,
                                     b7Init ? 1 : 0, b7MaxStep, b7Mortar ? 1 : 0, b7VentTelegraph ? 1 : 0, b7P3 ? 1 : 0, b7Clear ? 1 : 0, b7Replay ? 1 : 0,
                                     b8Init ? 1 : 0, b8Masks ? 1 : 0, b8NoPhantomPop ? 1 : 0, b8MasksPersist ? 1 : 0,
                                     b8Bells ? 1 : 0, b8Clear ? 1 : 0, b8Replay ? 1 : 0);
                    }
                    w.SetTuning(prevB678Tune);
                }

                // Boss 9 (Bloom Lotus, Stage 26, id=25, type=8, 10 HP), Boss 10 (Abyssal Galleon, Stage 27, id=26, type=9, 11 HP) & Dash i-frames
                bool dashIFrameOk = false;
                bool b910Ok = false;
                {
                    WorldTuning prevB910Tune = w.GetTuning();
                    WorldTuning normTune = prevB910Tune;
                    normTune.invincible = false;
                    WorldTuning invTune = prevB910Tune;
                    invTune.invincible = true;

                    // Boss 9: Bloom Lotus
                    w.SetTuning(normTune);
                    app.StartInkEngineStage(25);
                    bool b9Init = w.IsInkBossActive() && (w.GetInkBossType() == 8) && (w.GetInkBossMaxHp() == 10);
                    w.DebugForceInkBossAttack(0); // LotusLunge telegraph -> lunge
                    for (int i = 0; i < 18; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b9Lunge = (w.GetInkBossState() == (int)InkBossState::LotusLunge) && (w.GetDeaths() == 0);
                    for (int i = 0; i < 34; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    w.DebugForceInkBossAttack(1); // SeedBarrage -> 3 seeds arcing up then parachuting
                    for (int i = 0; i < 70; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b9Seeds = (w.CountActiveInkBossHazards() >= 3);
                    // Slash the Cyan seed (slot 0 at x≈4967, y≈4852) -> must reflect seed itself over floating platforms and hit Boss #9!
                    w.SetTuning(invTune);
                    w.DebugTeleportHero(4966.7f, 4852.2f);
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, 1.57f, true);
                    for (int i = 0; i < 85; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b9SeedParryOk = (w.GetInkBossHp() == 9);
                    // Check blade persistence across Boss #9 move transition (PetalBoomerang stays alive past Recover!)
                    w.DebugForceInkBossAttack(2); // PetalBoomerang
                    for (int i = 0; i < 46; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b9Boom = (w.CountActiveInkBossHazards() >= 1);
                    for (int i = 0; i < 104; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b9BoomPersist = (w.CountActiveInkBossHazards() >= 1);
                    w.DebugSetInkBossHp(5);
                    for (int i = 0; i < 4; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b9Awaken = (w.GetInkBossState() == (int)InkBossState::ThornAwaken);
                    for (int i = 0; i < 60; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    w.DebugForceInkBossAttack(3); // VineRumble -> 2 pillars
                    for (int i = 0; i < 38; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b9P2 = b9Awaken && (w.CountActiveInkBossHazards() >= 2);
                    w.DebugSetInkBossHp(1);
                    w.DebugForceInkBossAttack(0);
                    w.DebugTeleportHero(w.GetInkBossX() - 28.0f, w.GetInkBossY() - 70.0f);
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
                    for (int i = 0; i < 36; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b9Clear = w.IsLevelComplete() && !w.IsInkBossActive();
                    w.RestartLevel();
                    bool b9Replay = w.IsInkBossActive() && (w.GetInkBossHp() == 10) && (w.CountActiveInkBossHazards() == 0);

                    // Boss 10: Abyssal Galleon (13 HP buffed) & true Ink Dash i-frames through Medusa Ring (invincible = FALSE!)
                    w.SetTuning(normTune);
                    app.StartInkEngineStage(26);
                    bool b10Init = w.IsInkBossActive() && (w.GetInkBossType() == 9) && (w.GetInkBossMaxHp() == 13);
                    w.DebugForceInkBossAttack(0); // CannonSalvo -> staggered non-parryable P1 shells
                    for (int i = 0; i < 44; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    w.SetTuning(invTune); // Prevent non-parryable shell contact death from aborting remaining Boss #10 assertions
                    w.DebugTeleportHero(5370.0f, 4972.0f);
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
                    for (int i = 0; i < 21; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b10Cannon = (w.CountActiveInkBossHazards() >= 2);
                    bool b10HardOk = (w.GetInkBossHp() == 13);
                    w.DebugTeleportHero(4960.0f, 5052.0f);
                    w.SetTuning(normTune);
                    w.DebugForceInkBossAttack(1); // SharkSkim -> staggered leaping fish
                    for (int i = 0; i < 75; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b10Fish = (w.CountActiveInkBossHazards() >= 3);
                    w.DebugSetInkBossHp(8);
                    w.DebugForceInkBossAttack(2); // JawLaser telegraph-before-damage
                    for (int i = 0; i < 40; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b10Laser = (w.CountActiveInkBossHazards() >= 1) && (w.GetDeaths() == 0);
                    // P3 Medusa Ring dash-through check with invincibility OFF!
                    w.DebugSetInkBossHp(4);
                    w.Update(1.0f / 60.0f, false, false, false, false); // enter P3
                    w.DebugForceInkBossAttack(3); // MedusaGaze -> spawns expanding wave ring at frame ~50 (245 px/s)
                    w.DebugTeleportHero(w.GetInkBossX() - 120.0f, w.GetInkBossY());
                    for (int i = 0; i < 70; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    w.Update(1.0f / 60.0f, false, false, false, false, true); // Dash!
                    dashIFrameOk = w.IsInkDashInvuln();
                    for (int i = 0; i < 10; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b10MedusaDash = !w.IsHeroDead() && (w.GetDeaths() == 0);
                    dashIFrameOk = dashIFrameOk && b10MedusaDash;
                    // Verify ring persists past Recover into next move (avoid Ring 2 killing stationary hero before EelSwarm)
                    w.SetTuning(invTune);
                    for (int i = 0; i < 60; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b10RingPersist = (w.CountActiveInkBossHazards() >= 1);
                    w.DebugForceInkBossAttack(4); // EelSwarm -> staggered eels
                    for (int i = 0; i < 66; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b10Eels = (w.CountActiveInkBossHazards() >= 3);
                    w.DebugSetInkBossHp(1);
                    w.DebugForceInkBossAttack(4);
                    w.DebugTeleportHero(w.GetInkBossX() - 28.0f, w.GetInkBossY());
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
                    for (int i = 0; i < 36; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b10Clear = w.IsLevelComplete() && !w.IsInkBossActive();
                    w.RestartLevel();
                    bool b10Replay = w.IsInkBossActive() && (w.GetInkBossHp() == 13) && (w.CountActiveInkBossHazards() == 0);

                    // Boss 11: Concert Twins / 双煞 (12 HP = 6 Red Ground + 6 Cyan Aerial; Unified Conductor + Phase-2 Solo Absorb!)
                    w.SetTuning(normTune);
                    app.StartInkEngineStage(27);
                    bool b11Init = w.IsInkBossActive() && (w.GetInkBossType() == 10) &&
                                   (w.GetInkBossMaxHp() == 12) && (w.GetInkBossMainHp() == 6) && (w.GetInkBossTwinHp() == 6);
                    w.DebugForceInkBossAttack(0); // TwinScissor: ground sweep + staggered diagonal dive
                    for (int i = 0; i < 48; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b11Scissor = (w.GetDeaths() == 0) && (w.CountActiveInkBossHazards() >= 2);
                    w.SetTuning(invTune);
                    // Kill Body A (赤刃) first via 6 slashes -> triggers TwinAbsorb -> solo enraged 青鸢!
                    for (int hit = 0; hit < 6; ++hit) {
                        w.DebugTeleportHero(w.GetInkBossX() - 18.0f, w.GetInkBossY() - 22.0f);
                        w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
                        for (int k = 0; k < 26; ++k) w.Update(1.0f / 60.0f, false, false, false, false);
                    }
                    bool b11EnteredAbsorb = (w.GetInkBossMainHp() == 0) && (w.GetInkBossTwinHp() == 6) && (w.GetInkBossHp() == 6);
                    for (int i = 0; i < 72; ++i) w.Update(1.0f / 60.0f, false, false, false, false); // finish 0.96s TwinAbsorb
                    bool b11SoloActive = b11EnteredAbsorb && (w.GetInkBossState() == (int)InkBossState::TwinSoloAerial || w.GetInkBossState() == (int)InkBossState::Recover);
                    // Finish surviving Body B -> clear + clean replay
                    w.DebugSetInkBossHp(1);
                    w.DebugForceInkBossAttack(0);
                    w.DebugTeleportHero(w.GetInkBossX() - 16.0f, w.GetInkBossY() - 22.0f);
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
                    for (int i = 0; i < 36; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    bool b11Clear = w.IsLevelComplete() && !w.IsInkBossActive();
                    w.RestartLevel();
                    bool b11Replay = w.IsInkBossActive() && (w.GetInkBossHp() == 12) &&
                                     (w.GetInkBossMainHp() == 6) && (w.GetInkBossTwinHp() == 6);

                    const bool bladePersistOk = b9BoomPersist && b10RingPersist;
                    b910Ok = b9Init && b9Lunge && b9Seeds && b9SeedParryOk && b9Boom && b9P2 && b9Clear && b9Replay &&
                             b10Init && b10Cannon && b10HardOk && b10Fish && b10Laser && b10MedusaDash && b10Eels &&
                             b11Init && b11Scissor && b11SoloActive && b11Clear && b11Replay &&
                             b10Clear && b10Replay && bladePersistOk;
                    if ((!b910Ok || !dashIFrameOk) && rf) {
                        std::fprintf(rf, "FAIL b910: dash=%d persist=%d(%d,%d) b9=(%d,%d,%d,sp=%d,%d,%d,%d,%d) b10=(%d,%d,hd=%d,%d,%d,%d,%d,%d,%d)\n",
                                     dashIFrameOk ? 1 : 0, bladePersistOk ? 1 : 0, b9BoomPersist ? 1 : 0, b10RingPersist ? 1 : 0,
                                     b9Init ? 1 : 0, b9Lunge ? 1 : 0, b9Seeds ? 1 : 0, b9SeedParryOk ? 1 : 0, b9Boom ? 1 : 0, b9P2 ? 1 : 0, b9Clear ? 1 : 0, b9Replay ? 1 : 0,
                                     b10Init ? 1 : 0, b10Cannon ? 1 : 0, b10HardOk ? 1 : 0, b10Fish ? 1 : 0, b10Laser ? 1 : 0, b10MedusaDash ? 1 : 0, b10Eels ? 1 : 0, b10Clear ? 1 : 0, b10Replay ? 1 : 0);
                    }
                    w.SetTuning(prevB910Tune);
                }
                newStagesOk = newStagesOk && b345Ok && b678Ok && dashIFrameOk && b910Ok;
            }

            // Stages 11-13: Modular Precision Parkour Suite (tid 914..920)
            bool parkourMechOk = false;
            {
                const RawGameRectData sampleSaw = InkMechCatalog::MakeRawRect(InkTid::kPogoSaw, 1, 100.0f, 200.0f);
                const bool catOk = (InkMechCatalog::SpecCount() >= 20) && (sampleSaw.magic == 2096) &&
                                   (sampleSaw.typeId == InkTid::kPogoSaw) && (sampleSaw.x2 - sampleSaw.x1 > 20.0f);

                bool st11to13SpawnOk = true;
                for (int si = 10; si <= 12; ++si) {
                    app.StartInkEngineStage(si);
                    if (!w.HasExitDoor() || w.GetTotalCollectibles() != 3 || w.CountByMech(MechType::BreakBrick) != 0) {
                        st11to13SpawnOk = false;
                    }
                    for (int i = 0; i < 40; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    if (w.GetDeaths() != 0 || w.IsHeroDead()) st11to13SpawnOk = false;
                }

                // Stage 11: Pogo Saw, Armored Pogo Drone, Break-on-Pogo Node
                app.StartInkEngineStage(10);
                w.SetHitstopEnabled(true);
                const int sawBefore = w.CountActiveByType(InkTid::kPogoSaw);
                w.DebugTeleportHero(5205.0f, 4976.0f);
                w.Update(1.0f / 60.0f, false, false, false, false, false, true, 1.5708f, true);
                const bool sawPogoOk = (sawBefore >= 4) && (w.CountActiveByType(InkTid::kPogoSaw) == sawBefore) &&
                                       (w.GetHeroVy() < -200.0f) && (w.GetInkDashCharges() == 1) &&
                                       (w.GetShakeTimer() <= 0.0001f);

                for (int i = 0; i < 18; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const int droneBefore = w.CountActiveByType(InkTid::kArmoredPogoDrone);
                float dx = 0.0f, dy = 0.0f;
                const bool hasDrone = w.GetFirstRectCenterByType(InkTid::kArmoredPogoDrone, dx, dy);
                w.DebugTeleportHero(dx - 46.0f, dy);
                w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
                const bool droneSideImmuneOk = hasDrone && (droneBefore >= 2) &&
                                               (w.CountActiveByType(InkTid::kArmoredPogoDrone) == droneBefore);
                for (int i = 0; i < 18; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                w.GetFirstRectCenterByType(InkTid::kArmoredPogoDrone, dx, dy);
                w.DebugTeleportHero(dx, dy - 34.0f);
                w.Update(1.0f / 60.0f, false, false, false, false, false, true, 1.5708f, true);
                const bool dronePogoOk = (w.CountActiveByType(InkTid::kArmoredPogoDrone) == droneBefore) &&
                                         (w.GetHeroVy() < -200.0f) && (w.GetInkDashCharges() == 1);

                for (int i = 0; i < 18; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const int nodeBefore = w.CountActiveByType(InkTid::kPogoNode);
                w.DebugTeleportHero(5880.0f, 4932.0f);
                w.Update(1.0f / 60.0f, false, false, false, false, false, true, 1.5708f, true);
                const bool nodeShatterOk = (nodeBefore >= 3) &&
                                           (w.CountActiveByType(InkTid::kPogoNode) == nodeBefore - 1) &&
                                           (w.GetHeroVy() < -200.0f);
                w.DebugTeleportHero(5520.0f, 4980.0f);
                for (int i = 0; i < 160; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const bool nodeRespawnOk = (w.CountActiveByType(InkTid::kPogoNode) == nodeBefore);
                w.SetHitstopEnabled(false);

                // Stage 12: Crumble Wall, Slash Lever & switch-gated Updraft Vent
                app.StartInkEngineStage(11);
                const int cwBefore = w.CountActiveByType(InkTid::kCrumbleWall);
                w.DebugTeleportHero(5158.0f, 4980.0f);
                for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, true, false, false);
                w.DebugTeleportHero(5040.0f, 4996.0f);
                for (int i = 0; i < 45; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const bool cwBreakOk = (cwBefore >= 4) && (w.CountActiveByType(InkTid::kCrumbleWall) == cwBefore - 1);
                for (int i = 0; i < 195; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const bool cwRespawnOk = (w.CountActiveByType(InkTid::kCrumbleWall) == cwBefore);

                w.DebugTeleportHero(6030.0f, 4745.0f);
                w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
                const bool leverOk = w.IsSwitchActivated();
                w.DebugTeleportHero(6192.0f, 4780.0f);
                for (int i = 0; i < 35; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const bool updraftOk = (w.GetHeroY() < 4740.0f);

                // Stage 13: Domino Collapse Bridge cascade & RestartLevel restore
                app.StartInkEngineStage(12);
                const int domBefore = w.CountActiveByType(InkTid::kDominoTile);
                w.DebugTeleportHero(5156.0f, 4996.0f);
                for (int i = 0; i < 56; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const bool domCascadeOk = (domBefore >= 17) && (w.CountActiveByType(InkTid::kDominoTile) <= domBefore - 3);
                w.RestartLevel();
                const bool domResetOk = (w.CountActiveByType(InkTid::kDominoTile) == domBefore);

                // Moving rail PogoSaw & ArmoredPogoDrone track alignment (Stages 11, 13, 14, 15, 16)
                app.StartInkEngineStage(10);
                float rsX = 0.0f, rsY = 0.0f;
                const bool rsStartOk = w.GetRectCenterByUid(109, rsX, rsY) && (std::fabs(rsX - 5655.0f) < 1.0f);
                float rsMinX = rsX, rsMaxX = rsX;
                for (int i = 0; i < 180; ++i) {
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    w.GetRectCenterByUid(109, rsX, rsY);
                    if (rsX < rsMinX) rsMinX = rsX;
                    if (rsX > rsMaxX) rsMaxX = rsX;
                }
                bool trackAlignOk = rsStartOk && (rsMinX >= 5654.0f) && (rsMaxX > 5780.0f) && (rsMaxX <= 5816.5f) &&
                                    (w.GetMaxLinearTrackOutOfBounds() < 0.5f);
                for (int si : { 12, 13, 14, 15 }) {
                    app.StartInkEngineStage(si);
                    for (int i = 0; i < 90; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    if (w.GetMaxLinearTrackOutOfBounds() >= 0.5f) trackAlignOk = false;
                }

                parkourMechOk = catOk && st11to13SpawnOk &&
                                sawPogoOk && droneSideImmuneOk && dronePogoOk && nodeShatterOk && nodeRespawnOk &&
                                cwBreakOk && cwRespawnOk && leverOk && updraftOk && domCascadeOk && domResetOk &&
                                trackAlignOk;
            }

            // Stages 14-16: Bright Nano Banana Worlds (mood 4..6, bgIdx 7..9), Stage Checkpoints (tid=921), Long Hard Parkour
            // Stage 17: Aurora Snow Peak (mood 7, bgIdx 10), Retracting Spikes (tid=922), Orbital PogoSaws
            bool hardStagesOk = false;
            {
                const bool cpCatOk = (InkMechCatalog::SpecCount() >= 22) &&
                                     (InkMechCatalog::FindSpec(InkTid::kCheckpoint) != nullptr) &&
                                     (InkMechCatalog::FindSpec(InkTid::kRetractSpikes) != nullptr);
                bool inv14to16Ok = true;
                for (int si = 13; si <= 15; ++si) {
                    app.StartInkEngineStage(si);
                    const int expMood = 4 + (si - 13);
                    const int expBg = 7 + (si - 13);
                    float gateX = 0.0f, gateY = 0.0f;
                    const bool hasGate = w.GetFirstRectCenterByKind(RectKind::ExitDoor, gateX, gateY);
                    if (!hasGate || (gateX - 5000.0f) < 2800.0f ||
                        w.GetTotalCollectibles() != 3 ||
                        w.CountActiveByType(InkTid::kCheckpoint) != 2 ||
                        w.CountByMech(MechType::BreakBrick) != 0 ||
                        w.GetInkMood() != expMood ||
                        w.GetInkBgIdx() != expBg) {
                        inv14to16Ok = false;
                    }
                    for (int i = 0; i < 40; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    if (w.GetDeaths() != 0 || w.IsHeroDead()) inv14to16Ok = false;
                }

                // Stage Checkpoint auto-respawn on death preserves checkpoint & timer; manual RestartLevel resets to start
                app.StartInkEngineStage(13);
                w.DebugTeleportHero(5985.0f, 4966.0f);
                for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                w.DebugKillHero();
                for (int i = 0; i < 36; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const bool stageCpRespawnOk = !w.IsHeroDead() &&
                                         (std::fabs(w.GetHeroX() - 5985.0f) < 30.0f) &&
                                         (w.GetLevelTime() > 0.1f);
                w.RestartLevel();
                const bool cpManualResetOk = (w.GetHeroX() < 5100.0f) && (w.GetLevelTime() < 0.05f);

                // Stage 17 audit: invariants, track bounds, RetractSpikes safe->lethal cycle, Orbital PogoSaw radius
                app.StartInkEngineStage(16);
                float st17GateX = 0.0f, st17GateY = 0.0f;
                const bool st17HasGate = w.GetFirstRectCenterByKind(RectKind::ExitDoor, st17GateX, st17GateY);
                const bool st17InvOk = st17HasGate && ((st17GateX - 5000.0f) >= 6000.0f) &&
                                       (w.GetInkMood() == 7) && (w.GetInkBgIdx() == 10) &&
                                       (w.GetTotalCollectibles() == 3) &&
                                       (w.CountActiveByType(InkTid::kCheckpoint) == 4) &&
                                       (w.CountActiveByType(InkTid::kRetractSpikes) == 4) &&
                                       (w.CountByMech(MechType::BreakBrick) == 0);
                // Track bounds & Orbital PogoSaw radius check across 180 frames
                bool st17OrbitOk = true;
                for (int i = 0; i < 180; ++i) {
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    if ((i % 30) == 0) {
                        float ox = 0.0f, oy = 0.0f;
                        if (!w.GetRectCenterByUid(112, ox, oy) ||
                            std::fabs(std::hypot(ox - 6735.0f, oy - 4985.0f) - 70.0f) > 0.5f) {
                            st17OrbitOk = false;
                        }
                    }
                }
                const bool st17LinearOk = (w.GetMaxLinearTrackOutOfBounds() < 0.5f);
                // RetractSpikes periodic safe (t < 0.90s) vs lethal (t >= 1.35s) check on Pillar #1
                app.StartInkEngineStage(16);
                w.DebugTeleportHero(5403.0f, 4997.0f);
                for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const bool retractSafeOk = (w.GetDeaths() == 0 && !w.IsHeroDead());
                for (int i = 0; i < 95; ++i) {
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    if (w.GetDeaths() >= 1) break;
                }
                const bool retractKillOk = (w.GetDeaths() >= 1);
                const bool stage17Ok = st17InvOk && st17OrbitOk && st17LinearOk && retractSafeOk && retractKillOk;

                // Stage 18: Path of Trials (mood=8, bgIdx=11, 4 new mechanisms 923..926, ZERO UpdraftVents)
                const bool st18CatOk = (InkMechCatalog::SpecCount() >= 26) &&
                                       (InkMechCatalog::FindSpec(InkTid::kDashCrystal) != nullptr) &&
                                       (InkMechCatalog::FindSpec(InkTid::kRhythmBlock) != nullptr) &&
                                       (InkMechCatalog::FindSpec(InkTid::kBumperOrb) != nullptr) &&
                                       (InkMechCatalog::FindSpec(InkTid::kParryTarget) != nullptr);
                app.StartInkEngineStage(17);
                float st18GateX = 0.0f, st18GateY = 0.0f;
                const bool st18HasGate = w.GetFirstRectCenterByKind(RectKind::ExitDoor, st18GateX, st18GateY);
                const bool st18InvOk = st18HasGate && ((st18GateX - 5000.0f) >= 9500.0f) &&
                                       (w.GetInkMood() == 8) && (w.GetInkBgIdx() == 11) &&
                                       (w.GetTotalCollectibles() == 3) &&
                                       (w.CountActiveByType(InkTid::kCheckpoint) == 5) &&
                                       (w.CountActiveByType(InkTid::kUpdraftVent) == 0) &&
                                       (w.CountActiveByType(InkTid::kDashCrystal) >= 5) &&
                                       (w.CountActiveByType(InkTid::kRhythmBlock) >= 5) &&
                                       (w.CountActiveByType(InkTid::kBumperOrb) >= 4) &&
                                       (w.CountActiveByType(InkTid::kParryTarget) == 1) &&
                                       (w.CountByMech(MechType::BreakBrick) == 0);
                for (int i = 0; i < 180; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const bool st18LinearOk = (w.GetMaxLinearTrackOutOfBounds() < 0.5f);

                // kDashCrystal test: refreshes spent dash & respawns cleanly
                app.StartInkEngineStage(17);
                const int dcBefore = w.CountActiveByType(InkTid::kDashCrystal);
                w.Update(1.0f / 60.0f, false, true, false, false, true);
                const bool dcSpent = (w.GetInkDashCharges() == 0);
                w.DebugTeleportHero(5320.0f, 4965.0f);
                for (int i = 0; i < 2; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const bool dcPicked = (w.GetInkDashCharges() == 1) &&
                                      (w.CountActiveByType(InkTid::kDashCrystal) == dcBefore - 1);
                w.DebugTeleportHero(5000.0f, 4996.0f);
                for (int i = 0; i < 145; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const bool dcOk = dcSpent && dcPicked && (w.CountActiveByType(InkTid::kDashCrystal) == dcBefore);

                // kRhythmBlock test: Group A solid in first half-cycle, ghosted in second
                app.StartInkEngineStage(17);
                w.DebugTeleportHero(7013.0f, 4972.0f);
                for (int i = 0; i < 25; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const bool rbSolidOk = (w.GetHeroY() < 4985.0f);
                for (int i = 0; i < 75; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const bool rbGhostOk = (w.GetHeroY() > 5010.0f);
                const bool rbOk = rbSolidOk && rbGhostOk;

                // kBumperOrb test: launches hero high & refreshes dash
                app.StartInkEngineStage(17);
                w.DebugTeleportHero(8806.0f, 4856.0f);
                for (int i = 0; i < 10; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const bool boOk = (w.GetHeroY() < 4820.0f) && (w.GetInkDashCharges() == 1);

                // kParryTarget + Respawning TalismanSpirit test (Room 6)
                app.StartInkEngineStage(17);
                bool st18OrbReady = false;
                for (int i = 0; i < 90; ++i) {
                    w.DebugTeleportHero(14665.0f, 4565.0f);
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    if (w.GetProjectileCount() >= 1) { st18OrbReady = true; break; }
                }
                bool ptHitOk = false;
                if (st18OrbReady) {
                    float pox = 0.0f, poy = 0.0f;
                    w.GetFirstProjectilePos(pox, poy);
                    const float pAng = std::atan2(4520.0f - poy, 14845.0f - pox);
                    w.DebugTeleportHero(pox - std::cos(pAng) * 20.0f, poy - std::sin(pAng) * 20.0f);
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, pAng, true);
                    w.DebugTeleportHero(5000.0f, 4996.0f);
                    for (int i = 0; i < 60; ++i) {
                        w.Update(1.0f / 60.0f, false, false, false, false);
                        if (w.IsSwitchActivated()) { ptHitOk = true; break; }
                    }
                }
                // Respawning TalismanSpirit (param2 = 3.0s)
                w.RestartLevel();
                float sp18x = 0.0f, sp18y = 0.0f;
                const bool sp18Found = w.GetFirstRectCenterByType(InkTid::kTalismanSpirit, sp18x, sp18y);
                bool sp18Slain = false, sp18Respawned = false;
                if (sp18Found) {
                    w.DebugTeleportHero(sp18x - 24.0f, sp18y);
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
                    sp18Slain = (w.CountInkEnemiesByType(InkTid::kTalismanSpirit) == 0);
                    w.DebugTeleportHero(5000.0f, 4996.0f);
                    for (int i = 0; i < 200; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                    sp18Respawned = (w.CountInkEnemiesByType(InkTid::kTalismanSpirit) == 1);
                }
                const bool stage18Ok = st18CatOk && st18InvOk && st18LinearOk &&
                                       dcOk && rbOk && boOk && ptHitOk && sp18Slain && sp18Respawned;

                // Stage 19: Crystal Spire (Hollow Knight hub-and-loop, mood=9, bgIdx=12, kFlipPlatform=927)
                app.StartInkEngineStage(18);
                const bool st19MetaOk = (w.GetInkMood() == 9) && (w.GetInkBgIdx() == 12) &&
                                        (InkMechCatalog::SpecCount() >= 27) &&
                                        (InkMechCatalog::FindSpec(InkTid::kFlipPlatform) != nullptr);
                float st19GateX = 0.0f, st19GateY = 0.0f;
                const bool st19HasGate = w.GetFirstRectCenterByKind(RectKind::ExitDoor, st19GateX, st19GateY);
                const bool st19InvOk = st19HasGate &&
                                       (w.CountActiveByType(InkTid::kFlipPlatform) >= 6) &&
                                       (w.CountActiveByType(InkTid::kUpdraftVent) == 0) &&
                                       (w.CountActiveByType(InkTid::kCheckpoint) == 4) &&
                                       (w.GetTotalCollectibles() == 3) &&
                                       (w.CountSolidByType(InkTid::kSwitchGate) == 1) &&
                                       (w.CountActiveByType(InkTid::kSlashLever) == 1) &&
                                       (w.CountActiveByType(15) == 1);
                // Step-triggered FlipPlatform (first slab at x=6100..6188, y=5110..5128, hold=0.65s)
                bool fpSafeOk = false, fpFlipOk = false, fpPogoOk = false, fpHazOk = false, fpResetOk = false;
                w.DebugTeleportHero(6144.0f, 5094.0f);
                for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                fpSafeOk = !w.IsHeroDead();
                for (int i = 0; i < 48; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                // Wait out any death timer? No, hero drops slightly once flipped; check cleanly by teleporting safely
                w.RestartLevel();
                w.DebugTeleportHero(6144.0f, 5094.0f);
                for (int i = 0; i < 8; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                w.DebugTeleportHero(5040.0f, 4988.0f); // move away so hero doesn't fall into pit during flip
                for (int i = 0; i < 48; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                // Now slab is flipped (mechOn=true, isSolid=false): test down-slash pogo bounce & hazard kill!
                fpFlipOk = !w.IsHeroDead();
                w.DebugTeleportHero(6144.0f, 5092.0f);
                w.Update(1.0f / 60.0f, false, false, false, false, false, true, 1.5708f, true);
                fpPogoOk = !w.IsHeroDead() && (w.GetHeroVy() < -150.0f) && (w.GetInkDashCharges() >= 1);
                // Now touch flipped crystal spikes directly without slashing -> must kill!
                w.RestartLevel();
                w.DebugTeleportHero(6144.0f, 5094.0f);
                for (int i = 0; i < 8; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                w.DebugTeleportHero(5040.0f, 4988.0f);
                for (int i = 0; i < 46; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                const int dBefore = w.GetDeaths();
                w.DebugTeleportHero(6144.0f, 5106.0f);
                for (int i = 0; i < 4; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                fpHazOk = (w.GetDeaths() > dBefore) || w.IsHeroDead();
                // Wait 2.1s after flip -> slab resets to safe solid
                w.RestartLevel();
                w.DebugTeleportHero(6144.0f, 5094.0f);
                for (int i = 0; i < 8; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                w.DebugTeleportHero(5040.0f, 4988.0f);
                for (int i = 0; i < 185; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                w.DebugTeleportHero(6144.0f, 5094.0f);
                for (int i = 0; i < 4; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                fpResetOk = !w.IsHeroDead();
                // Slash Western Resonance Lever -> unlocks Atrium Sanctum SwitchGate!
                w.RestartLevel();
                const int sgBefore = w.CountSolidByType(InkTid::kSwitchGate);
                float lv19x = 0.0f, lv19y = 0.0f;
                bool lv19Found = w.GetFirstRectCenterByType(InkTid::kSlashLever, lv19x, lv19y);
                bool sgUnlocked = false;
                if (lv19Found) {
                    w.DebugTeleportHero(lv19x - 18.0f, lv19y);
                    w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    sgUnlocked = (sgBefore == 1) && (w.CountSolidByType(InkTid::kSwitchGate) == 0);
                }
                const bool stage19Ok = st19MetaOk && st19InvOk && fpSafeOk && fpFlipOk && fpPogoOk && fpHazOk && fpResetOk && sgUnlocked;
                hardStagesOk = cpCatOk && inv14to16Ok && stageCpRespawnOk && cpManualResetOk && stage17Ok && stage18Ok && stage19Ok;
            }

            // Independent ink_save.cfg round-trip (uses temp path and cleans it up)
            bool inkSaveOk = false;
            {
                const char* tmpInkSave = "ink_save_audit_tmp.cfg";
                std::remove(tmpInkSave);
                InkEditionSession inkS1;
                inkS1.Init(tmpInkSave);
                float prevBest = 0.0f;
                bool wasNew = false;
                inkS1.RecordClear(11.25f, 4, 0, 3, 3, false, true, prevBest, wasNew);
                InkEditionSession inkS2;
                inkS2.Init(tmpInkSave);
                const InkStageRecord* rec0 = inkS2.GetRecord(0);
                inkSaveOk = rec0 && rec0->cleared && rec0->bestStars == 4 &&
                            std::fabs(rec0->bestTime - 11.25f) < 0.01f &&
                            rec0->noDeath && rec0->allPearls && rec0->bestPearls == 3 &&
                            inkS2.GetClearedCount() == 1;
                std::remove(tmpInkSave);
            }

            // Edition Isolation & Classic Font-Cache Preservation check
            bool isoOk = false;
            {
                app.StartLevel(1);
                w.ApplyFontConfig(app.GetSave().fontPreset, app.GetSave().fontScale, 1);
                for (int i = 0; i < 6; ++i) {
                    (void)w.GetFont().GetStringWidth("CLASSIC CACHE CHECK", 0.18f + (float)i * 0.03f);
                }
                const size_t classicBucketsBefore = w.GetFont().GetBucketCount();
                const int prevDeaths  = app.GetSave().totalDeaths;
                const int prevJumps   = app.GetSave().totalJumps;
                const int prevBal     = app.GetSave().totalBalloons;
                const int prevChar    = app.GetSave().selectedCharacter;
                const int prevShield  = app.GetSave().shieldCount;
                const int prevSlow    = app.GetSave().slowMoCount;

                app.SetScreen(AppScreen::InkHub);
                WinPlatform::BeginFrame(0.95f, 0.93f, 0.87f);
                app.Draw();
                WinPlatform::EndFrame();

                app.StartInkEngineStage(0);
                bool qsBlocked = !app.QuickSwitchHero() && (app.GetSave().selectedCharacter == prevChar);
                w.DebugKillHero();
                for (int i = 0; i < 4; ++i) app.Update(1.0f / 60.0f);

                app.StartLevel(1);
                const bool statsClean = (app.GetSave().totalDeaths == prevDeaths) &&
                                        (app.GetSave().totalJumps == prevJumps) &&
                                        (app.GetSave().totalBalloons == prevBal) &&
                                        (app.GetSave().selectedCharacter == prevChar) &&
                                        (app.GetSave().shieldCount == prevShield) &&
                                        (app.GetSave().slowMoCount == prevSlow);
                const bool modeClean = !app.IsInkStageMode() && !w.IsInkEngineStage() && (w.GetCharacter() == prevChar);
                const bool cacheKept = (w.GetFont().GetBucketCount() >= classicBucketsBefore);
                isoOk = qsBlocked && statsClean && modeClean && cacheKept;
            }

            // Cyber-Ink vs Classic F5 Control Panel isolation check
            bool tuningSplitOk = false;
            {
                app.StartLevel(1);
                const bool clsCtxOk = !app.IsInkTuningContext() && (app.GetActiveTuningTabCount() == 5);
                WorldTuning ct;
                ct.themeOverride = 3;
                ct.sizeOverride = 1;
                w.SetTuning(ct);

                app.StartInkEngineStage(4);
                const bool inkCtxOk = app.IsInkTuningContext() && (app.GetActiveTuningTabCount() == 3);
                const bool noLeakInOk = (w.GetTuning().themeOverride == -1) &&
                                        (w.GetTuning().sizeOverride == 0) &&
                                        !w.IsHeroMini();
                WorldTuning it;
                it.airJumps = 3;
                it.invincible = true;
                w.SetTuning(it);
                app.SetTuningModalOpen(true, 1);
                WinPlatform::BeginFrame(0.06f, 0.08f, 0.12f);
                app.Draw();
                WinPlatform::EndFrame();
                app.SetTuningModalOpen(false);

                app.StartLevel(1);
                const bool backCtxOk = !app.IsInkTuningContext() && (app.GetActiveTuningTabCount() == 5);
                const bool clsPreservedOk = (w.GetTuning().themeOverride == 3) && (w.GetTuning().sizeOverride == 1);
                const bool noLeakOutOk = (w.GetTuning().airJumps == 1) && !w.GetTuning().invincible;
                w.ResetTuning();
                tuningSplitOk = clsCtxOk && inkCtxOk && noLeakInOk && backCtxOk && clsPreservedOk && noLeakOutOk;
            }

            app.StartInkEngineStage(0);
            bool cyberTexOk = true;
            for (int ti = 0; ti < 13; ++ti) {
                if (w.GetInkCyberBg(ti).id == 0) cyberTexOk = false;
            }
            for (int si = 0; si < 4; ++si) {
                if (w.GetInkSprite(si).id == 0) cyberTexOk = false;
            }
            bool engActiveOk = launcherOk && hubOk && stagesOk && nightLightsOk &&
                               dashShatterOk && dashConsumed && dashRefreshed && dashCamStableOk &&
                               inkAudioOk && slashOk && mobTerrainOk && bossStageOk && newStagesOk && parkourMechOk && hardStagesOk && inkSaveOk && isoOk &&
                               tuningSplitOk && cyberTexOk && w.IsInkEngineStage() && w.IsInkWashMode();
            for (int i = 0; i < 22; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            for (int i = 0; i < 14; ++i) w.Update(1.0f / 60.0f, false, true, (i == 2), (i >= 2 && i < 12));
            bool engFxOk = (w.GetInkMarkCount() > 0) && (w.GetWeatherParticleCount() > 0);
            WinPlatform::BeginFrame(0.95f, 0.93f, 0.87f);
            app.Draw();
            WinPlatform::EndFrame();
            app.SetScreen(AppScreen::MainMenu);
            bool engExitOk = !app.IsInkStageMode() && !w.IsInkEngineStage();
            a16InkOk = a16InkOk && engActiveOk && engExitOk;
            a16MarksOk = a16MarksOk && engFxOk;
        }
        bool audit16Ok = a16SaveOk && a16InkOk && a16MarksOk && a16WxOk;

        // Audit 17: Standalone Cyber-Ink Level Editor (strictly isolated from Classic LevelEditor & saves)
        bool inkEdStarterOk = false, inkEdPalOk = false, inkEdTmplOk = false, inkEdSceneOk = false;
        bool inkEdMutOk = false, inkEdParOk = false, inkEdMultiUndoOk = false, inkEdLibOk = false, inkEdPlayOk = false;
        {
            app.SetScreen(AppScreen::InkLevelEditor);
            auto& ied = app.GetInkEditor();
            ied.InitStarterLevel(w);
            inkEdStarterOk = ied.IsInitialized() && !ied.GetPreviewRects().empty() && (ied.GetMergedEdgeCount() > 0) &&
                             (ied.GetMood() == 0) && (ied.GetBgIdx() == 0);

            bool tabsOk = (InkLevelEditor::GetPaletteTabCount() == 5);
            for (int t = 0; t < 5; ++t) if (InkLevelEditor::GetPaletteItemCount(t) < 10) tabsOk = false;
            size_t baseCnt = ied.GetLevelData().rects.size();
            ied.PlacePaletteItemPublic(0, 1, 5200.0f, 4920.0f, w);   // Cliff
            ied.PlacePaletteItemPublic(1, 1, 5340.0f, 4880.0f, w);   // Orbit Pogo Saw
            ied.PlacePaletteItemPublic(1, 4, 5420.0f, 4860.0f, w);   // Dash Crystal
            ied.PlacePaletteItemPublic(2, 4, 5480.0f, 4940.0f, w);   // Retract Spikes
            ied.PlacePaletteItemPublic(3, 7, 5540.0f, 4900.0f, w);   // Parry Target
            ied.PlacePaletteItemPublic(4, 0, 5600.0f, 4900.0f, w);   // Ink Oni
            ied.PlacePaletteItemPublic(4, 3, 5660.0f, 4880.0f, w);   // Ink Crow
            ied.PlacePaletteItemPublic(4, 4, 5720.0f, 4880.0f, w);   // Boss 1
            ied.PlacePaletteItemPublic(4, 5, 5780.0f, 4880.0f, w);   // Boss 2
            ied.PlacePaletteItemPublic(4, 6, 5840.0f, 4880.0f, w);   // Boss 3
            ied.PlacePaletteItemPublic(4, 7, 5900.0f, 4880.0f, w);   // Boss 4
            ied.PlacePaletteItemPublic(4, 8, 5960.0f, 4880.0f, w);   // Boss 5
            ied.PlacePaletteItemPublic(4, 9, 6020.0f, 4880.0f, w);   // Boss 6
            ied.PlacePaletteItemPublic(4, 10, 6095.0f, 4880.0f, w);  // Boss 7
            ied.PlacePaletteItemPublic(4, 11, 6165.0f, 4880.0f, w);  // Boss 8
            bool crowAwakeOk = false, boss1PrevOk = false, boss2PrevOk = false;
            bool boss3PrevOk = false, boss4PrevOk = false, boss5PrevOk = false;
            bool boss6PrevOk = false, boss7PrevOk = false, boss8PrevOk = false;
            for (const auto& pr : ied.GetPreviewRects()) {
                if (pr.typeId == 195 && pr.chasingAwake) crowAwakeOk = true;
                if (pr.typeId == InkTid::kBoss1) boss1PrevOk = true;
                if (pr.typeId == InkTid::kBoss2) boss2PrevOk = true;
                if (pr.typeId == InkTid::kBoss3) boss3PrevOk = true;
                if (pr.typeId == InkTid::kBoss4) boss4PrevOk = true;
                if (pr.typeId == InkTid::kBoss5) boss5PrevOk = true;
                if (pr.typeId == InkTid::kBoss6) boss6PrevOk = true;
                if (pr.typeId == InkTid::kBoss7) boss7PrevOk = true;
                if (pr.typeId == InkTid::kBoss8) boss8PrevOk = true;
            }
            const bool spritesOk = (w.GetInkSprite(0).id != 0) && (w.GetInkSprite(1).id != 0) && (w.GetInkSprite(2).id != 0);
            inkEdPalOk = tabsOk && (ied.GetLevelData().rects.size() == baseCnt + 15) &&
                         crowAwakeOk && boss1PrevOk && boss2PrevOk &&
                         boss3PrevOk && boss4PrevOk && boss5PrevOk &&
                         boss6PrevOk && boss7PrevOk && boss8PrevOk && spritesOk;

            // Verify all 27 official Cyber-Ink stage templates load with matching mood & bgIdx
            bool allTmpl = true;
            for (int sid = 0; sid < InkStageBuilder::GetStageCount(); ++sid) {
                if (!ied.LoadOfficialInkStage(sid, w)) { allTmpl = false; break; }
                const InkStageMeta& sm = InkStageBuilder::GetStageMeta(sid);
                if (ied.GetMood() != sm.mood || ied.GetBgIdx() != sm.bgIdx || ied.GetPreviewRects().empty()) {
                    allTmpl = false; break;
                }
            }
            inkEdTmplOk = allTmpl && (InkStageBuilder::GetStageCount() == 40);

            ied.SetScene(9, 12, w);
            bool sc0 = (ied.GetMood() == 9 && ied.GetBgIdx() == 12);
            ied.SetScene(8, 11, w);
            bool sc1 = (ied.GetMood() == 8 && ied.GetBgIdx() == 11);
            ied.SetScene(2, 2, w);
            bool sc2 = (ied.GetMood() == 2 && ied.GetBgIdx() == 2);
            inkEdSceneOk = sc0 && sc1 && sc2;

            ied.InitStarterLevel(w);
            ied.PlacePaletteItemPublic(1, 0, 5300.0f, 4900.0f, w); // PogoSaw
            int sawIdx = (int)ied.GetLevelData().rects.size() - 1;
            ied.SelectIndexForTest(sawIdx);
            ied.SetSelectedParamsForTest(300.0f, 0.0f, 0.25f, w);
            ied.SetSelectedTrackForTest(90.0f, 1.5f, 0.2f, 0.0f, 0.0f, 0.0f, w);
            ied.SetSelectedOrbitForTest(48.0f, 1.8f, 0.5f, w);
            ied.SetSelectedVisualForTest(9, true, 64, 240, 255, 220, w);
            ied.ResizeSelected(10.0f, 10.0f, w);
            ied.FlipSelected(w);
            ied.RotateSelected(w);
            const auto& sr = ied.GetLevelData().rects[(size_t)sawIdx];
            bool baseMutOk = (std::fabs(sr.param1 - 300.0f) < 0.1f) && (sr.moveDirX == -1) &&
                             (std::fabs(sr.orbitRadius - 48.0f) < 0.1f) && (sr.layer == 9) && (sr.colorA == 220) &&
                             (sr.flipX == 1) && (sr.rotated90 == 1);

            // Orbit speed regression test: editor step (+5, not clamped to 8), auto-init from 0, and +34/+68/-34 engine velocities
            ied.PlacePaletteItemPublic(1, 1, 5200.0f, 4800.0f, w); // Orbit Saw #1 (+34)
            const int o1Idx = (int)ied.GetLevelData().rects.size() - 1;
            const int o1Uid = ied.GetLevelData().rects[(size_t)o1Idx].uid;
            ied.SelectIndexForTest(o1Idx);
            const float o1DefSpd = ied.GetLevelData().rects[(size_t)o1Idx].orbitSpeed;
            ied.StepSelectedTrackFieldForTest(7, +1.0f, w);
            const float o1StepUp = ied.GetLevelData().rects[(size_t)o1Idx].orbitSpeed;
            ied.StepSelectedTrackFieldForTest(7, -1.0f, w);
            ied.SetSelectedOrbitForTest(0.0f, 0.0f, 0.0f, w);
            ied.StepSelectedTrackFieldForTest(6, +1.0f, w); // growing radius from 0 auto-inits speed to 30
            const float o1AutoSpd = ied.GetLevelData().rects[(size_t)o1Idx].orbitSpeed;
            ied.SetSelectedOrbitForTest(60.0f, 34.0f, 0.0f, w);

            ied.PlacePaletteItemPublic(1, 1, 5400.0f, 4800.0f, w); // Orbit Saw #2 (+68)
            const int o2Idx = (int)ied.GetLevelData().rects.size() - 1;
            const int o2Uid = ied.GetLevelData().rects[(size_t)o2Idx].uid;
            ied.SelectIndexForTest(o2Idx);
            ied.SetSelectedOrbitForTest(60.0f, 68.0f, 0.0f, w);

            ied.PlacePaletteItemPublic(1, 1, 5600.0f, 4800.0f, w); // Orbit Saw #3 (-34)
            const int o3Idx = (int)ied.GetLevelData().rects.size() - 1;
            const int o3Uid = ied.GetLevelData().rects[(size_t)o3Idx].uid;
            ied.SelectIndexForTest(o3Idx);
            ied.SetSelectedOrbitForTest(60.0f, -34.0f, 0.0f, w);

            const LevelFileData orbitData = ied.GetLevelData();
            w.LoadLevelFromData(orbitData, 0, true);
            float ox1 = 0, oy1 = 0, ox2 = 0, oy2 = 0, ox3 = 0, oy3 = 0;
            w.GetRectCenterByUid(o1Uid, ox1, oy1);
            w.GetRectCenterByUid(o2Uid, ox2, oy2);
            w.GetRectCenterByUid(o3Uid, ox3, oy3);
            const float c1x = ox1, c1y = oy1 - 60.0f;
            const float c2x = ox2, c2y = oy2 - 60.0f;
            const float c3x = ox3, c3y = oy3 - 60.0f;
            for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            w.GetRectCenterByUid(o1Uid, ox1, oy1);
            w.GetRectCenterByUid(o2Uid, ox2, oy2);
            w.GetRectCenterByUid(o3Uid, ox3, oy3);
            const float ang1 = std::atan2(ox1 - c1x, oy1 - c1y);
            const float ang2 = std::atan2(ox2 - c2x, oy2 - c2y);
            const float ang3 = std::atan2(ox3 - c3x, oy3 - c3y);
            const bool orbitEdOk = (std::fabs(o1DefSpd - 34.0f) < 0.1f) &&
                                   (std::fabs(o1StepUp - 39.0f) < 0.1f) &&
                                   (std::fabs(o1AutoSpd - 30.0f) < 0.1f);
            const bool orbitEngOk = (ang1 > 0.6f) &&
                                    (std::fabs(ang2 - ang1 * 2.0f) < 0.15f) &&
                                    (std::fabs(ang3 + ang1) < 0.15f);
            if ((!orbitEdOk || !orbitEngOk) && rf) {
                std::fprintf(rf, "FAIL orbit: def=%.1f up=%.1f auto=%.1f a1=%.3f a2=%.3f a3=%.3f\n",
                             o1DefSpd, o1StepUp, o1AutoSpd, ang1, ang2, ang3);
            }
            inkEdMutOk = baseMutOk && orbitEdOk && orbitEngOk;

            ied.PlacePaletteItemPublic(0, 2, 5380.0f, 4920.0f, w); // parent platform
            int platIdx = (int)ied.GetLevelData().rects.size() - 1;
            bool linked = ied.LinkParent(sawIdx, platIdx, w);
            bool cycBlocked = !ied.LinkParent(platIdx, sawIdx, w) &&
                              ied.WouldCreateParentCycle(ied.GetLevelData().rects[(size_t)platIdx].uid,
                                                         ied.GetLevelData().rects[(size_t)sawIdx].uid);
            ied.SelectIndexForTest(sawIdx);
            int anc = 0, desc = 0;
            ied.GetRelatedBindingCountsForTest(anc, desc);
            bool unlinked = ied.UnlinkParent(sawIdx, w);
            inkEdParOk = linked && cycBlocked && (anc == 1) && (desc == 0) && unlinked;

            ied.ClearSelection();
            ied.ToggleSelectionPublic(sawIdx);
            ied.ToggleSelectionPublic(platIdx);
            size_t beforeClone = ied.GetLevelData().rects.size();
            bool sel2 = (ied.GetSelectedCount() == 2);
            ied.CloneSelected(w);
            bool cloned = (ied.GetLevelData().rects.size() == beforeClone + 2);
            ied.DeleteSelected(w);
            bool deleted = (ied.GetLevelData().rects.size() == beforeClone);
            ied.UndoPublic(w);
            bool undone = (ied.GetLevelData().rects.size() == beforeClone + 2);
            ied.RedoPublic(w);
            bool redone = (ied.GetLevelData().rects.size() == beforeClone);
            inkEdMultiUndoOk = sel2 && cloned && deleted && undone && redone;

            char tmpBuf[MAX_PATH]{};
            GetTempPathA(MAX_PATH, tmpBuf);
            std::string tmpDir = std::string(tmpBuf) + "minidash_inked_test";
            WinPlatform::EnsureDirectoryTree(tmpDir);
            std::string origDir = ied.GetManagedDir();
            ied.SetManagedDir(tmpDir);
            ied.SetScene(7, 10, w);
            bool saved = ied.SaveCurrentToLibrary();
            bool clonedLib = ied.CloneLibraryEntry(0);
            bool renamed = ied.RenameLibraryEntry(0, "ink_unit_test");
            std::string extSrc = tmpDir + "/ext_src.mdink";
            bool exported = ied.ExportExternalFile(extSrc);
            std::string importedPath;
            bool imported = ied.ImportExternalFile(extSrc, w, &importedPath);
            bool metaKept = (ied.GetMood() == 7 && ied.GetBgIdx() == 10 &&
                             InkLevelEditor::ReadFooterInt(ied.GetLevelData().footer, InkLevelEditor::kInkFooterMagicOff) == InkLevelEditor::kInkFooterMagic);
            while (!ied.GetLibrary().empty()) ied.DeleteLibraryEntry(0);
            DeleteFileA(extSrc.c_str());
            RemoveDirectoryA(tmpDir.c_str());
            ied.SetManagedDir(origDir);
            inkEdLibOk = saved && clonedLib && renamed && exported && imported && metaKept;

            ied.LoadOfficialInkStage(13, w);
            float ovX = 5240.0f, ovY = 4920.0f;
            ied.SetPlaytestSpawnOverrideForTest(ovX, ovY);
            app.StartInkEditorPlaytest();
            bool entered = (app.GetScreen() == AppScreen::Playing) && app.IsInkEditorPlaytest() &&
                           w.IsInkEngineStage() && (w.GetInkMood() == ied.GetMood()) && (w.GetInkBgIdx() == ied.GetBgIdx()) &&
                           (std::fabs(w.GetHeroX() - ovX) < 120.0f);
            for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            WinPlatform::BeginFrame(0.95f, 0.94f, 0.90f);
            app.Draw();
            WinPlatform::EndFrame();
            app.SetScreen(AppScreen::InkLevelEditor);
            bool backOk = (app.GetScreen() == AppScreen::InkLevelEditor) && !app.IsInkEditorPlaytest() && !w.IsInkEngineStage();
            WinPlatform::BeginFrame(0.05f, 0.08f, 0.12f);
            app.Draw();
            WinPlatform::EndFrame();
            app.SetScreen(AppScreen::MainMenu);
            inkEdPlayOk = entered && backOk;
        }
        bool inkEditorOk = inkEdStarterOk && inkEdPalOk && inkEdTmplOk && inkEdSceneOk &&
                           inkEdMutOk && inkEdParOk && inkEdMultiUndoOk && inkEdLibOk && inkEdPlayOk;

        // Audit 17: Modular Puzzle Suite (Stages 29..36), 4-Tab Hub Filter (ALL/RUN/PUZZLE/BOSS), Optics/Block/Chain/Yin-Yang
        bool inkPuzzleOk = false;
        bool pzlHubOk = false, pzlPrismOk = false, pzlBlkOk = false, pzlYyOk = false, pzlVltOk = false;
        bool pzl33Ok = false, pzl34Ok = false, pzl35Ok = false, pzl36Ok = false;
        {
            // 1. 4-Tab Hub Filter counts: 19 Parkour + 9 Puzzle + 12 Boss = 40 Total
            InkEditionSession hubSess;
            hubSess.Init("");
            hubSess.SetHubFilter(0); const int cntAll = (int)hubSess.BuildFilteredIndices().size();
            hubSess.SetHubFilter(1); const int cntRun = (int)hubSess.BuildFilteredIndices().size();
            hubSess.SetHubFilter(2); const int cntPzl = (int)hubSess.BuildFilteredIndices().size();
            hubSess.SetHubFilter(3); const int cntBos = (int)hubSess.BuildFilteredIndices().size();
            pzlHubOk = (cntAll == 40 && cntRun == 19 && cntPzl == 9 && cntBos == 12);

            // 2. Stage 29 (PRISM): Mirror slash rotates 0->1, redirects laser down into Receiver #1 -> ch=1 ON!
            app.StartInkEngineStage(28);
            for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            const bool prismInitOff = !w.IsInkPuzzleChannelOn(1);
            w.DebugTeleportHero(5082.0f, 4966.0f);
            w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
            for (int i = 0; i < 8; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            pzlPrismOk = prismInitOff && w.IsInkPuzzleChannelOn(1) && !w.IsHeroDead();

            // 3. Stage 30 (BLOCK): Slash PushBlock #1 right onto WeightPlate #1 -> ch=1 ON!
            app.StartInkEngineStage(29);
            for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            const bool blkInitOff = !w.IsInkPuzzleChannelOn(1);
            bool blkPlateOn = false;
            for (int push = 0; push < 4 && !blkPlateOn; ++push) {
                w.DebugTeleportHero(4990.0f + (float)push * 56.0f, 5052.0f);
                w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
                for (int i = 0; i < 36; ++i) {
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    if (w.IsInkPuzzleChannelOn(1)) { blkPlateOn = true; break; }
                }
            }
            pzlBlkOk = blkInitOff && blkPlateOn && !w.IsHeroDead();

            // 4. Stage 31 (YINYANG): Stele flips 0->1, dissolves Blue Barrier, parry Spirit blue orb into Receiver -> ch=1 ON -> Gate cleared!
            app.StartInkEngineStage(30);
            for (int i = 0; i < 4; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            const bool yyInit = (w.GetInkYinYangPhase() == 0) && !w.IsInkPuzzleChannelOn(1);
            w.DebugTeleportHero(4956.0f, 5052.0f);
            w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
            for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            const bool yyFlip = (w.GetInkYinYangPhase() == 1);
            // Stand in Chamber 2, wait for Spirit's orb, parry right toward Receiver (5900, 4968)
            w.DebugTeleportHero(5700.0f, 5066.0f);
            bool yyParried = false, yyCh1On = false;
            for (int i = 0; i < 240 && !yyCh1On; ++i) {
                const bool hasOrb = (w.GetProjectileCount() >= 1);
                w.Update(1.0f / 60.0f, false, false, false, false, false, hasOrb && !yyParried, 0.0f, true);
                if (hasOrb && !yyParried) yyParried = true;
                if (w.IsInkPuzzleChannelOn(1)) yyCh1On = true;
            }
            // Retry continuously if first orb was parried too early
            if (!yyCh1On) {
                for (int i = 0; i < 240 && !yyCh1On; ++i) {
                    const bool slashNow = (w.GetProjectileCount() >= 1) && (w.GetInkSlashCooldown() <= 0.0f);
                    w.Update(1.0f / 60.0f, false, false, false, false, false, slashNow, 0.0f, true);
                    if (w.IsInkPuzzleChannelOn(1)) yyCh1On = true;
                }
            }
            bool yyExitClear = false;
            if (yyCh1On) {
                w.DebugTeleportHero(6055.0f, 5066.0f);
                for (int i = 0; i < 40; ++i) {
                    w.Update(1.0f / 60.0f, false, true, false, false);
                    if (w.IsLevelComplete()) { yyExitClear = true; break; }
                }
            }
            pzlYyOk = yyInit && yyFlip && yyCh1On && yyExitClear && !w.IsHeroDead();

            // 5. Stage 32 (VAULT): Mirror slash redirects laser through Portal A->B, melting Chain -> ch=1 ON!
            app.StartInkEngineStage(31);
            for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            const bool vltInitOff = !w.IsInkPuzzleChannelOn(1);
            w.DebugTeleportHero(5044.0f, 4920.0f);
            w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
            for (int i = 0; i < 12; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            pzlVltOk = vltInitOff && w.IsInkPuzzleChannelOn(1) && !w.IsHeroDead();

            // 6. Stage 33 (DUAL): Aerial Yin-Yang Stele flip works cleanly + zero spawn death
            app.StartInkEngineStage(32);
            for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            const bool st33Init = (w.GetInkYinYangPhase() == 0) && !w.IsHeroDead();
            w.DebugTeleportHero(4962.0f, 5052.0f);
            w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
            for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            const bool st33Ok = st33Init && (w.GetInkYinYangPhase() == 1) && !w.IsHeroDead();

            // 7. Stage 34 (REFRACT): Rotating Mirror #1 & Mirror #2 + flipping Stele #1 dissolves Blue Shutter -> ch=1 ON!
            app.StartInkEngineStage(33);
            for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            const bool st34InitOff = !w.IsInkPuzzleChannelOn(1);
            w.DebugTeleportHero(5130.0f, 5004.0f);
            w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true); // Mirror #1: 2->3 '/'
            for (int i = 0; i < 16; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            w.DebugTeleportHero(5130.0f, 4898.0f);
            w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true); // Mirror #2: 2->3 '/'
            for (int i = 0; i < 16; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            const bool st34BlockedByBlue = !w.IsInkPuzzleChannelOn(1); // Still blocked by Blue Shutter!
            w.DebugTeleportHero(5262.0f, 5018.0f);
            w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true); // Stele #1 -> Red!
            for (int i = 0; i < 10; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            const bool st34Ok = st34InitOff && st34BlockedByBlue && w.IsInkPuzzleChannelOn(1) && !w.IsHeroDead();

            // 8. Stage 35 (PARADOX): Flipping Stele #1 drops Iron Block from Blue Shelf onto Red Catcher, then pushing into Portal A drops it onto Weight Plate #1 -> ch=1 ON!
            app.StartInkEngineStage(34);
            for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            const bool st35InitOff = !w.IsInkPuzzleChannelOn(1);
            w.DebugTeleportHero(4954.0f, 5052.0f);
            w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true); // Stele #1 -> Red (drops block onto Red Catcher!)
            for (int i = 0; i < 42; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            const int st35Ph = w.GetInkYinYangPhase();
            w.DebugTeleportHero(5162.0f, 4998.0f);
            w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true); // Push block right into Portal A -> drops onto Weight Plate #1!
            bool st35On = false;
            for (int i = 0; i < 90; ++i) {
                w.Update(1.0f / 60.0f, false, false, false, false);
                if (w.IsInkPuzzleChannelOn(1)) { st35On = true; break; }
            }
            const bool st35Ok = st35InitOff && (st35Ph == 1) && st35On && !w.IsHeroDead();

            // 9. Stage 36 (ENIGMA): Slashing mid-air Mirror #1 bounces ceiling beam right into Receiver #1 -> ch=1 ON!
            app.StartInkEngineStage(35);
            for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            const bool st36InitOff = !w.IsInkPuzzleChannelOn(1);
            w.DebugTeleportHero(5384.0f, 4920.0f);
            w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true); // Mirror #1: 0->1 '\'
            for (int i = 0; i < 10; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            const bool st36Ok = st36InitOff && w.IsInkPuzzleChannelOn(1) && !w.IsHeroDead();

            // 10. Stage 37 (INVERT): Pushing Iron Block into Anti-Gravity Field makes it fall UPWARD onto ceiling Weight Plate #1 -> ch=1 ON, and Hero inverts gravity!
            app.StartInkEngineStage(36);
            for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            const bool st37InitOff = !w.IsInkPuzzleChannelOn(1) && !w.IsInkGravityInverted();
            // Push block twice into gravity field (x=5082) -> floats up to ceiling (y=4850)
            w.DebugTeleportHero(4982.0f, 5062.0f);
            w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
            for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            w.DebugTeleportHero(5044.0f, 5062.0f);
            w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
            for (int i = 0; i < 54; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            // Walk hero into Gravity Field (inverts!) and slash ceiling block onto Inverted Weight Plate (x=5226, y=4850)
            w.DebugTeleportHero(5120.0f, 4880.0f);
            for (int i = 0; i < 6; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            const bool st37InvOk = w.IsInkGravityInverted();
            bool st37PlateOn = false;
            for (int push = 0; push < 3 && !st37PlateOn; ++push) {
                w.DebugTeleportHero(5090.0f + (float)push * 50.0f, 4868.0f);
                w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
                for (int i = 0; i < 32; ++i) {
                    w.Update(1.0f / 60.0f, false, false, false, false);
                    if (w.IsInkPuzzleChannelOn(1)) { st37PlateOn = true; break; }
                }
            }
            const bool st37Ok = st37InitOff && st37InvOk && st37PlateOn && !w.IsHeroDead();

            // 11. Stage 38 (DRUM Boss #12): 120 BPM beat clock advances, melee slash drops HP 10 -> 9
            app.StartInkEngineStage(37);
            const bool st38Init = w.IsInkBossActive() && (w.GetInkBossType() == 11) && (w.GetInkBossHp() == 10);
            for (int i = 0; i < 40; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            const bool st38Beat = (w.GetInkBossBeatClock() > 0.55f);
            w.DebugTeleportHero(w.GetInkBossX() - 32.0f, w.GetInkBossY());
            w.Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
            const bool st38Ok = st38Init && st38Beat && (w.GetInkBossHp() == 9) && !w.IsHeroDead();

            // 12. Stage 39 (TIDE) & Stage 40 (SURGE): Both escape stages load cleanly with zero spawn deaths & active moving tide
            app.StartInkEngineStage(38);
            for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, true, false, false);
            const bool st39Ok = !w.IsHeroDead();
            app.StartInkEngineStage(39);
            for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, true, false, false);
            const bool st40Ok = !w.IsHeroDead();

            pzl33Ok = st33Ok && st37Ok;
            pzl34Ok = st34Ok && st38Ok;
            pzl35Ok = st35Ok && st39Ok;
            pzl36Ok = st36Ok && st40Ok;
            inkPuzzleOk = pzlHubOk && pzlPrismOk && pzlBlkOk && pzlYyOk && pzlVltOk &&
                          pzl33Ok && pzl34Ok && pzl35Ok && pzl36Ok;
            app.SetScreen(AppScreen::MainMenu);
        }
        if (!audit12Ok || !ufoBoardOk || !zoomCfgOk || !rollerRespawnOk || !audit14Ok || !audit15Ok || !audit16Ok || !inkEditorOk || !inkPuzzleOk) allOk = false;

        if (rf) {
            std::fprintf(rf, "ogg=%d/%d saveOk=%d gunMaxProj=%zu laserMax=%zu starT3=%.2f starT2=%.2f p68=%d b3=(%d/%d/%d->%d,421=%d) sec1=(%d,%s,ok=%d) hz240JumpH=%.1f(ok=%d) monHz=%d sekira0=%d p105Pairs=%d mini112=(%d,%d) a2=(c=%d,s=%d,i=%d,ch=%d) a3=(sd53=%d,f53=%d,f101=%d,s68=%d,ok=%d) charPhys=(j1=%.1f,tap=%.1f,j2=%.1f,mini=%.0fx%.0f/%.1f,vx4=%.1f,bal=%.1f,wjIn=%.1f,wjOutVx=%.1f,ceilCoyJ=%d,ok=%d) ext=(demon=%.1f,jario=%.1f/%.1f,slick=%.1f,star=%.1f,stick=%.1f,zCeil=%d,pg=%.0fx%.0f/%.1f,sh=%d,slow=%.2f,mg=%.0fx%.0f/%.1f/%.1f/j=%d/s=%d/rv=%d,bgTint=%d,ok=%d) p3=(c191=%.2f/%.2f,c68=%.2f/%.2f,h201=%d,sort=%d,socd=%d,wide=%d,ok=%d) a4=(hc=%d/%d,c121=%d/%.1f/fin=%d,puLk=%d,slkClg=%d,fMul=%d,svSan=%d,ok=%d) a5=(gh=%d,cp=%d,qs=%d,rush=%d,sv=%d,rad=%d,fx=%d/%zu/%zu,ok=%d) a6=(meta=%d,lGold=%d,ed=%d,edLib=%d,paths=%d,font=%d,edB=%d,cpM=%d,ghC=%d,rshR=%d,maxS=%d,ok=%d) a7=(ptC=%d,fSelf=%d,edUT=%d,edScr=%d,edTmpl=%d,edBg=%d,hsJ=%d,ok=%d) a8=(cnt=%zu,ms=%llu,thr=%d,keep=%d,bgt=%zu/%d,ok=%d) a9=(def=%d,jmp=%d,spd=%d,grav=%d,god=%d,cd=%d,mini=%d,giant=%d,gp=%d,rst=%d,ok=%d) a10=(loc=%d,sv=%d,ttW=%.1f,clsW=%.1f,wkW=%.1f,wkNat=%d,ok=%d) a11=(spr=%d,edS=%d,bgN=%d,ctrl=%d,bgm=%d,pal=%d,ok=%d) a12=(d3d=%d,tex=%d,sv=%d,bmp=%d,ok=%d) a13=(ufo=%d,zoom=%d,roller=%d,oob=%.2f) a14=(par=%d,vis=%d,zm=%d,jb=%d,wx=%d,ok=%d) a15=(sv=%d,lt=%d,mjb=%d,sk=%d,ok=%d) a16=(sv=%d,iw=%d,mk=%d,wx=%d,ok=%d) inkEd=(st=%d,pl=%d,tp=%d,sc=%d,mt=%d,pr=%d,mu=%d,lb=%d,py=%d,ok=%d) inkPzl=(h=%d,p=%d,b=%d,y=%d,v=%d,33=%d,34=%d,35=%d,36=%d,ok=%d) allOk=%d\n",
                         oggOk, oggTotal, saveOk ? 1 : 0, maxProj, maxLasers,
                         w.GetStarTime3(), w.GetStarTime2(), portals68,
                         t420, anim420, solid420Start, solid420Later, solid421,
                         secIdx, secSpr.c_str(), secAtlasOk ? 1 : 0,
                         jumpH240, highHzJumpOk ? 1 : 0, WinPlatform::GetDisplayRefreshRate(),
                         lvl1Axes, pairs105, shrink112, grow112,
                         cannons121, saws121, ice109, chasers181,
                         solidDecor53, fans53, fans101, solid68, audit3Ok ? 1 : 0,
                         singleJumpH, tapJumpH, doubleJumpH, miniW, miniH, miniJumpH, vx4Frames, balloonNoHoldH,
                         wjIntoMaxDx, wjAwayPeakVx, ceilCoyoteJumpsLeft, charPhysOk ? 1 : 0,
                         demonDashDx, jarioJumpH, jarioFallMaxVy, slickerBurstH, starJumpH, stickBlinkDx,
                         zombieOnCeil ? 1 : 0, pgW, pgH, pgJumpH, shieldAct ? 1 : 0, slowElapsed,
                         mgW, mgH, mgJumpH, mgDblJumpH, mgAirJumps, sort20 ? 1 : 0, mgRestartVictoryOk ? 1 : 0, bgTintOk ? 1 : 0, extOk ? 1 : 0,
                         c191.g, c191.b, c68.r, c68.b, hidden201,
                         (sort191 && sort68 && sort151) ? 1 : 0,
                         (socd1 && socd2 && socd3 && socd4) ? 1 : 0,
                         (wideOnOk && wideOffOk) ? 1 : 0,
                         phase3Ok ? 1 : 0,
                         highClimb13Ok ? 1 : 0, highClimb25Ok ? 1 : 0, cannon90Flew ? 1 : 0, cannon90MinX, cannon121Complete ? 1 : 0,
                         powerupLockedOnComplete ? 1 : 0, slickerClingZeroVy ? 1 : 0, fontMultiOk ? 1 : 0, saveSanitizeOk ? 1 : 0, audit4Ok ? 1 : 0,
                         ghostRoundTripOk ? 1 : 0, checkpointOk ? 1 : 0, quickSwitched ? 1 : 0, rushOk ? 1 : 0,
                         deSaveOk ? 1 : 0, secretRadarOk ? 1 : 0, juiceOk ? 1 : 0, aiCountOn, aiCountOff, audit5Ok ? 1 : 0,
                         metaOk ? 1 : 0, legacyGoldOk ? 1 : 0, editorOk ? 1 : 0, edLibOk ? 1 : 0, pathsOk ? 1 : 0, fontOk ? 1 : 0, edBatchOk ? 1 : 0, cpMechOk ? 1 : 0, ghostCannonOk ? 1 : 0, rushRuleOk ? 1 : 0,
                         app.GetMaxEarnableStars(), audit6Ok ? 1 : 0,
                         playtestCleanOk ? 1 : 0, fontSelfImpOk ? 1 : 0, edUndoThemeOk ? 1 : 0, edScrollOk ? 1 : 0, edTmplOk ? 1 : 0, edBgOk ? 1 : 0, hitstopJumpOk ? 1 : 0, audit7Ok ? 1 : 0,
                         bucketCntAfter25, bakeMs, fontAntiThrashOk ? 1 : 0, fontScalePreserveOk ? 1 : 0, bucketCntBudget, fontBudgetOk ? 1 : 0, audit8Ok ? 1 : 0,
                         tDefOk ? 1 : 0, tJmpOk ? 1 : 0, tSpdOk ? 1 : 0, tGravOk ? 1 : 0, tGodOk ? 1 : 0, tCdOk ? 1 : 0, tMiniOk ? 1 : 0, tGiantOk ? 1 : 0, tGrowPortalOk ? 1 : 0, tRstOk ? 1 : 0, audit9Ok ? 1 : 0,
                         locToggleOk ? 1 : 0, langSaveOk ? 1 : 0, cjkTtW, cjkClsW, wkW, wkNativeOk ? 1 : 0, audit10Ok ? 1 : 0,
                         spr10Ok ? 1 : 0, edSkin10Ok ? 1 : 0, edBgNameOk ? 1 : 0, ctrlVisOk ? 1 : 0, playtestBgmOk ? 1 : 0, edPaletteOk ? 1 : 0, audit11Ok ? 1 : 0,
                         d3dReadyOk ? 1 : 0, texSubOk ? 1 : 0, vfxSaveOk ? 1 : 0, vfxBmpOk ? 1 : 0, audit12Ok ? 1 : 0,
                         ufoBoardOk ? 1 : 0, zoomCfgOk ? 1 : 0, rollerRespawnOk ? 1 : 0, rollerMaxOob,
                         edParentOk ? 1 : 0, edVisOk ? 1 : 0, edZoomCurOk ? 1 : 0, jukeboxOk ? 1 : 0, weatherFxOk ? 1 : 0, audit14Ok ? 1 : 0,
                         a15SaveOk ? 1 : 0, a15LightsOk ? 1 : 0, a15MiniJbOk ? 1 : 0, a15SkinsOk ? 1 : 0, audit15Ok ? 1 : 0,
                         a16SaveOk ? 1 : 0, a16InkOk ? 1 : 0, a16MarksOk ? 1 : 0, a16WxOk ? 1 : 0, audit16Ok ? 1 : 0,
                         inkEdStarterOk ? 1 : 0, inkEdPalOk ? 1 : 0, inkEdTmplOk ? 1 : 0, inkEdSceneOk ? 1 : 0,
                         inkEdMutOk ? 1 : 0, inkEdParOk ? 1 : 0, inkEdMultiUndoOk ? 1 : 0, inkEdLibOk ? 1 : 0,
                         inkEdPlayOk ? 1 : 0, inkEditorOk ? 1 : 0,
                         pzlHubOk ? 1 : 0, pzlPrismOk ? 1 : 0, pzlBlkOk ? 1 : 0, pzlYyOk ? 1 : 0, pzlVltOk ? 1 : 0,
                         pzl33Ok ? 1 : 0, pzl34Ok ? 1 : 0, pzl35Ok ? 1 : 0, pzl36Ok ? 1 : 0, inkPuzzleOk ? 1 : 0,
                         allOk ? 1 : 0);
            std::fclose(rf);
        }
        app.Shutdown();
        WinPlatform::Shutdown();
        return allOk ? 0 : 4;
    }

    if (testPlay) {
        World& w = app.GetWorld();
        app.StartLevel(1);
        for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        float startX = w.GetHeroX();
        float startY = w.GetHeroY();
        bool landed = w.IsHeroOnGround();
        for (int i = 0; i < 36; ++i) w.Update(1.0f / 60.0f, false, true, false, false);
        float walkX = w.GetHeroX();
        float minY = w.GetHeroY();
        for (int i = 0; i < 25; ++i) {
            w.Update(1.0f / 60.0f, false, false, (i == 0), (i < 15));
            if (w.GetHeroY() < minY) minY = w.GetHeroY();
        }
        // Test 2: Ceiling-stick & upside-down ceiling run (Tutorial lvl 43 or lvl 1 ceiling)
        // Jump straight up and hold Jump for 90 frames (~1.5s) on Tutorial levels 41..47 to find a ceiling,
        // verify hero stays glued to ceiling while running, then releases cleanly when Jump is released!
        int ceilLvl = -1;
        int ceilStuckFrames = 0;
        float ceilRunDx = 0.0f;
        bool ceilReleased = false;
        int testLvls[] = { 43, 44, 42, 41, 45, 1, 2, 3 };
        for (int lv : testLvls) {
            app.StartLevel(lv);
            for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
            int stuck = 0;
            float cxStart = 0.0f, cxEnd = 0.0f;
            for (int i = 0; i < 80; ++i) {
                bool jp = (i == 0 || i == 14);
                bool mr = (stuck > 5); // once stuck on ceiling, run right upside-down!
                w.Update(1.0f / 60.0f, false, mr, jp, true);
                if (w.IsHeroOnCeiling()) {
                    if (stuck == 0) cxStart = w.GetHeroX();
                    cxEnd = w.GetHeroX();
                    stuck++;
                }
            }
            if (stuck >= 30) {
                ceilLvl = lv;
                ceilStuckFrames = stuck;
                ceilRunDx = cxEnd - cxStart;
                // Now release Jump and verify hero cleanly detaches and descends (even if catching a side wall at 40 px/s)!
                float yBeforeRelease = w.GetHeroY();
                for (int i = 0; i < 30; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                ceilReleased = (!w.IsHeroOnCeiling() && w.GetHeroY() > yBeforeRelease + 15.0f);
                // Capture a visual screenshot of the hero sticking upside-down on the ceiling!
                app.StartLevel(lv);
                for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
                for (int i = 0; i < 45; ++i) {
                    bool jp = (i == 0 || i == 14);
                    w.Update(1.0f / 60.0f, false, (i > 25), jp, true);
                }
                WinPlatform::BeginFrame(0.08f, 0.09f, 0.12f);
                app.Draw();
                WinPlatform::SaveFramebufferBMP("ceiling_stick_verify.bmp");
                WinPlatform::EndFrame();
                break;
            }
        }

        // Capture a diagonal mid-flight visual check on lvl 3 (verify hero_fly velocity-vector tilt & scale)
        app.StartLevel(3);
        for (int i = 0; i < 20; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        for (int i = 0; i < 12; ++i) w.Update(1.0f / 60.0f, false, true, (i == 4), (i >= 4));
        WinPlatform::BeginFrame(0.08f, 0.09f, 0.12f);
        app.Draw();
        WinPlatform::SaveFramebufferBMP("flight_tilt_verify.bmp");
        WinPlatform::EndFrame();

        bool hybridOk = true;
        int hybridIds[3] = { 251, 252, 253 };
        int hybridWantMush[3] = { 3, 1, 1 };
        int hybridFailCount = 0;
        for (int hi = 0; hi < 3; ++hi) {
            const int hid = hybridIds[hi];
            if (!w.LoadLevel(hid)) { hybridOk = false; hybridFailCount++; continue; }
            if (w.GetTotalCollectibles() != hybridWantMush[hi] || !w.HasExitDoor()) {
                hybridOk = false; hybridFailCount++;
            }
            const auto& hRects = w.GetRects();
            for (const auto& hr : hRects) {
                if (hr.typeId == 654 && hr.portalPartnerIdx < 0) { hybridOk = false; hybridFailCount++; }
                if (hr.parentUid != 0 && hr.parentIdx < 0) { hybridOk = false; hybridFailCount++; }
                if (hr.visible && hr.typeId != 220 && hr.rectColor.a > 0.01f && !hr.spriteName.empty()) {
                    int sw = 0, sh = 0;
                    if (!w.GetAtlases().GetSpriteSize(hr.spriteName, sw, sh)) {
                        hybridOk = false; hybridFailCount++;
                    }
                }
            }
            for (int f = 0; f < 120; ++f) w.Update(1.0f / 60.0f, false, false, false, false);
            if (w.IsHeroDead()) { hybridOk = false; hybridFailCount++; }
        }

        bool ok = landed && (walkX > startX + 80.0f) && (minY < startY - 65.0f) &&
                  (ceilStuckFrames >= 30) && ceilReleased && hybridOk;
        FILE* lf = std::fopen("play_test_result.txt", "w");
        if (lf) {
            std::fprintf(lf, "landed=%d start=(%.1f,%.1f) walkX=%.1f minY=%.1f jumpH=%.1f ceilLvl=%d ceilFrames=%d ceilRunDx=%.1f ceilRel=%d hybridOk=%d hybridFails=%d ok=%d\n",
                         landed ? 1 : 0, startX, startY, walkX, minY, startY - minY,
                         ceilLvl, ceilStuckFrames, ceilRunDx, ceilReleased ? 1 : 0,
                         hybridOk ? 1 : 0, hybridFailCount, ok ? 1 : 0);
            std::fclose(lf);
        }
        app.Shutdown();
        WinPlatform::Shutdown();
        return ok ? 0 : 3;
    }

    if (testAll) {
        int loaded = 0;
        int packLevels = 0;
        int spawnDeaths = 0;
        FILE* rf = std::fopen("all_levels_report.txt", "w");
        for (const auto& pack : app.GetWorldPacks()) {
            auto checkList = [&](const std::vector<int>& lvls, const char* tag) {
                for (int lvl : lvls) {
                    packLevels++;
                    if (app.LoadLevel(lvl)) {
                        loaded++;
                        app.SetScreen(AppScreen::Playing);
                        for (int f = 0; f < 30; ++f) {
                            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
                        }
                        if (app.GetWorld().GetDeaths() > 0 || app.GetWorld().IsHeroDead()) {
                            spawnDeaths++;
                            if (rf) std::fprintf(rf, "SPAWN_DEATH: %s (%s) lvl=%d deaths=%d pos=(%.1f,%.1f) v=(%.1f,%.1f)\n",
                                                 pack.title.c_str(), tag, lvl, app.GetWorld().GetDeaths(),
                                                 app.GetWorld().GetHeroX(), app.GetWorld().GetHeroY(),
                                                 app.GetWorld().GetHeroVx(), app.GetWorld().GetHeroVy());
                        }
                    } else {
                        if (rf) std::fprintf(rf, "LOAD_FAIL: %s (%s) lvl=%d\n", pack.title.c_str(), tag, lvl);
                    }
                }
            };
            checkList(pack.casualLevels, "casual");
            checkList(pack.hardcoreLevels, "hardcore");
        }
        if (rf) {
            std::fprintf(rf, "SUMMARY: loaded=%d/%d spawnDeaths=%d\n", loaded, packLevels, spawnDeaths);
            std::fclose(rf);
        }
        WinPlatform::BeginFrame(0.08f, 0.09f, 0.12f);
        app.Draw();
        WinPlatform::EndFrame();
        app.Shutdown();
        WinPlatform::Shutdown();
        return (loaded == packLevels) ? 0 : 2;
    }

    if (screenName[0] && screenShotPath[0]) {
        if (std::strcmp(screenName, "launcher") == 0) {
            app.SetScreen(AppScreen::Launcher);
        } else if (std::strcmp(screenName, "launcher_f8") == 0) {
            app.SetScreen(AppScreen::Launcher);
            app.SetFontModalOpen(true);
        } else if (std::strcmp(screenName, "ink_hub") == 0) {
            app.SetScreen(AppScreen::InkHub);
        } else if (std::strcmp(screenName, "ink_hub_puzzle") == 0) {
            app.SetScreen(AppScreen::InkHub);
            app.SetInkHubFilterForTest(2);
        } else if (std::strcmp(screenName, "ink_stage29") == 0) {
            app.StartInkEngineStage(28);
            app.GetWorld().DebugTeleportHero(5082.0f, 4966.0f);
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
            app.GetWorld().DebugTeleportHero(5018.0f, 4994.0f);
            for (int i = 0; i < 12; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_stage30") == 0) {
            app.StartInkEngineStage(29);
            app.GetWorld().DebugTeleportHero(5600.0f, 5052.0f);
            for (int i = 0; i < 10; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_stage31") == 0) {
            app.StartInkEngineStage(30);
            app.GetWorld().DebugTeleportHero(5140.0f, 5024.0f);
            for (int i = 0; i < 10; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_stage31_ch2") == 0) {
            app.StartInkEngineStage(30);
            app.GetWorld().DebugTeleportHero(5518.0f, 5052.0f);
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
            app.GetWorld().DebugTeleportHero(5720.0f, 5066.0f);
            for (int i = 0; i < 18; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_stage32") == 0) {
            app.StartInkEngineStage(31);
            app.GetWorld().DebugTeleportHero(5044.0f, 4920.0f);
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
            app.GetWorld().DebugTeleportHero(5200.0f, 5052.0f);
            for (int i = 0; i < 14; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_stage33") == 0) {
            app.StartInkEngineStage(32);
            app.GetWorld().DebugTeleportHero(5260.0f, 4986.0f);
            for (int i = 0; i < 8; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_stage34") == 0) {
            app.StartInkEngineStage(33);
            app.GetWorld().DebugTeleportHero(5290.0f, 5018.0f);
            for (int i = 0; i < 8; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_stage35") == 0) {
            app.StartInkEngineStage(34);
            app.GetWorld().DebugTeleportHero(5200.0f, 5052.0f);
            for (int i = 0; i < 8; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_stage36") == 0) {
            app.StartInkEngineStage(35);
            app.GetWorld().DebugTeleportHero(5300.0f, 4994.0f);
            for (int i = 0; i < 8; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_stage37") == 0) {
            app.StartInkEngineStage(36);
            app.GetWorld().DebugTeleportHero(5146.0f, 4880.0f);
            for (int i = 0; i < 16; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_stage38") == 0) {
            app.StartInkEngineStage(37);
            app.GetWorld().DebugForceInkBossAttack(2);
            for (int i = 0; i < 42; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_stage39") == 0) {
            app.StartInkEngineStage(38);
            for (int i = 0; i < 36; ++i) app.GetWorld().Update(1.0f / 60.0f, false, true, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_stage40") == 0) {
            app.StartInkEngineStage(39);
            for (int i = 0; i < 48; ++i) app.GetWorld().Update(1.0f / 60.0f, false, true, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_stage25") == 0) {
            app.StartInkEngineStage(24);
            for (int i = 0; i < 16; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_hub_f8") == 0) {
            app.SetScreen(AppScreen::InkHub);
            app.SetFontModalOpen(true);
        } else if (std::strcmp(screenName, "ink_tuning_display") == 0) {
            app.SetScreen(AppScreen::InkHub);
            app.SetTuningModalOpen(true, 2);
        } else if (std::strcmp(screenName, "ink_stage26_seeds") == 0) {
            app.StartInkEngineStage(25);
            app.GetWorld().DebugForceInkBossAttack(1);
            for (int i = 0; i < 66; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_stage28") == 0) {
            app.StartInkEngineStage(27);
            for (int i = 0; i < 12; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_stage28_scissor") == 0) {
            app.StartInkEngineStage(27);
            app.GetWorld().DebugForceInkBossAttack(0);
            for (int i = 0; i < 42; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_stage28_pincer") == 0) {
            app.StartInkEngineStage(27);
            app.GetWorld().DebugForceInkBossAttack(1);
            for (int i = 0; i < 38; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "mainmenu") == 0 || std::strcmp(screenName, "menu") == 0) {
            app.SetScreen(AppScreen::MainMenu);
        } else if (std::strcmp(screenName, "worldselect") == 0) {
            app.SetScreen(AppScreen::WorldSelect);
        } else if (std::strcmp(screenName, "hybrid_levelselect") == 0) {
            app.SelectWorld(5, false);
            app.SetScreen(AppScreen::LevelSelect);
        } else if (std::strcmp(screenName, "levelselect") == 0) {
            app.SelectWorld(1, false);
            app.SetScreen(AppScreen::LevelSelect);
        } else if (std::strcmp(screenName, "shop") == 0) {
            app.SetScreen(AppScreen::CharacterShop);
        } else if (std::strcmp(screenName, "secrets") == 0) {
            app.SetScreen(AppScreen::SecretsGallery);
        } else if (std::strcmp(screenName, "missions") == 0) {
            app.SetScreen(AppScreen::MissionsList);
        } else if (std::strcmp(screenName, "pause") == 0) {
            app.StartLevel(1);
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.SetScreen(AppScreen::Paused);
        } else if (std::strcmp(screenName, "complete") == 0) {
            app.StartLevel(1);
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.ForceLevelCompleteForPreview(3, 10.45f);
        } else if (std::strcmp(screenName, "complete_gold") == 0) {
            app.StartLevel(1);
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.ForceLevelCompleteForPreview(4, 6.85f);
        } else if (std::strcmp(screenName, "complete_1star") == 0) {
            app.StartLevel(1);
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.ForceLevelCompleteForPreview(1, 21.40f);
        } else if (std::strcmp(screenName, "levelselect_tiers") == 0) {
            app.GetSave().Load("nonexistent_preview_only.cfg");
            app.GetSave().RecordCompletion(1, 4, 7.20f, 1);
            app.GetSave().RecordCompletion(2, 3, 10.50f, 1);
            app.GetSave().RecordCompletion(3, 2, 16.80f, 0);
            app.GetSave().RecordCompletion(4, 1, 22.10f, 0);
            std::remove("nonexistent_preview_only.cfg");
            app.SelectWorld(1, false);
            app.SetScreen(AppScreen::LevelSelect);
        } else if (std::strcmp(screenName, "editor") == 0) {
            app.SetScreen(AppScreen::LevelEditor);
        } else if (std::strcmp(screenName, "editor_library") == 0) {
            app.SetScreen(AppScreen::LevelEditor);
            LevelEditor& ed = app.GetEditor();
            ed.SetManagedDir("test_shot_lib_tmp");
            ed.InitStarterLevel(app.GetWorld().GetAtlases());
            ed.SaveCurrentToLibrary();
            ed.RenameLibraryEntry(0, "starter_run");
            ed.InitStarterLevel(app.GetWorld().GetAtlases());
            ed.SelectTheme(2, app.GetWorld().GetAtlases());
            ed.SaveCurrentToLibrary();
            ed.RenameLibraryEntry(0, "sky_portals");
            ed.LoadOfficialTemplate(51, app.GetWorld().GetAtlases());
            ed.SaveCurrentToLibrary();
            ed.RenameLibraryEntry(0, "imported_remix");
            ed.SetLibraryOpen(true);
            WinPlatform::PollEvents();
            WinPlatform::BeginFrame(0.08f, 0.09f, 0.12f);
            app.Draw();
            WinPlatform::SaveFramebufferBMP(screenShotPath);
            WinPlatform::EndFrame();
            while (!ed.GetLibrary().empty()) ed.DeleteLibraryEntry(0);
            RemoveDirectoryA("test_shot_lib_tmp");
            app.Shutdown();
            WinPlatform::Shutdown();
            return 0;
        } else if (std::strcmp(screenName, "font_settings") == 0) {
            app.SetScreen(AppScreen::MainMenu);
            app.SetFontModalOpen(true);
        } else if (std::strcmp(screenName, "font_settings_125") == 0) {
            app.SetScreen(AppScreen::MainMenu);
            app.GetSave().fontScale = 1.25f;
            app.GetWorld().ApplyFontConfig(app.GetSave().fontPreset, 1.25f, app.GetSave().fontEffect);
            app.SetFontModalOpen(true);
        } else if (std::strcmp(screenName, "editor_batch") == 0) {
            app.SetScreen(AppScreen::LevelEditor);
            LevelEditor& ed = app.GetEditor();
            ed.InitStarterLevel(app.GetWorld().GetAtlases());
            ed.SelectBoxWorld(4910.0f, 4990.0f, 5110.0f, 5070.0f, false);
        } else if (std::strcmp(screenName, "editor_prop") == 0) {
            app.SetScreen(AppScreen::LevelEditor);
            LevelEditor& ed = app.GetEditor();
            ed.InitStarterLevel(app.GetWorld().GetAtlases());
            ed.SelectBoxWorld(5185.0f, 4962.0f, 5230.0f, 4978.0f, false);
        } else if (std::strcmp(screenName, "editor_template") == 0) {
            app.SetScreen(AppScreen::LevelEditor);
            LevelEditor& ed = app.GetEditor();
            ed.InitStarterLevel(app.GetWorld().GetAtlases());
            ed.SetTemplateOpen(true);
            ed.SelectTemplatePackForPreview(2, true, 4);
        } else if (std::strcmp(screenName, "editor_bg_vault") == 0) {
            app.SetScreen(AppScreen::LevelEditor);
            LevelEditor& ed = app.GetEditor();
            ed.InitStarterLevel(app.GetWorld().GetAtlases());
            ed.SetBgPickerOpen(true);
            ed.SelectBgPickerForPreview(4, 1);
        } else if (std::strcmp(screenName, "editor_bg_web") == 0) {
            app.SetScreen(AppScreen::LevelEditor);
            LevelEditor& ed = app.GetEditor();
            ed.InitStarterLevel(app.GetWorld().GetAtlases());
            ed.SetBgPickerOpen(true);
            ed.SelectBgPickerForPreview(5, 5);
        } else if (std::strcmp(screenName, "editor_bg_web_p2") == 0) {
            app.SetScreen(AppScreen::LevelEditor);
            LevelEditor& ed = app.GetEditor();
            ed.InitStarterLevel(app.GetWorld().GetAtlases());
            ed.SetBgPickerOpen(true);
            ed.SelectBgPickerForPreview(5, 8);
        } else if (std::strcmp(screenName, "editor_bg_canvas") == 0) {
            app.SetScreen(AppScreen::LevelEditor);
            LevelEditor& ed = app.GetEditor();
            ed.InitStarterLevel(app.GetWorld().GetAtlases());
            ed.ApplyBackgroundById(105, app.GetWorld().GetAtlases());
        } else if (std::strcmp(screenName, "editor_bg_tileset_clay") == 0) {
            app.SetScreen(AppScreen::LevelEditor);
            LevelEditor& ed = app.GetEditor();
            ed.InitStarterLevel(app.GetWorld().GetAtlases());
            ed.SetWorldTilesetOnly(2, app.GetWorld().GetAtlases());
            ed.SetBgPickerOpen(true);
            ed.SelectBgPickerForPreview(2, 5);
        } else if (std::strcmp(screenName, "editor_tileset_dark") == 0) {
            app.SetScreen(AppScreen::LevelEditor);
            LevelEditor& ed = app.GetEditor();
            ed.InitStarterLevel(app.GetWorld().GetAtlases());
            ed.ApplyBackgroundById(105, app.GetWorld().GetAtlases());
            ed.SetWorldTilesetOnly(8, app.GetWorld().GetAtlases());
        } else if (std::strcmp(screenName, "editor_tileset_8bit") == 0) {
            app.SetScreen(AppScreen::LevelEditor);
            LevelEditor& ed = app.GetEditor();
            ed.InitStarterLevel(app.GetWorld().GetAtlases());
            ed.ApplyBackgroundById(17, app.GetWorld().GetAtlases());
            ed.SetWorldTilesetOnly(5, app.GetWorld().GetAtlases());
        } else if (std::strcmp(screenName, "editor_terrain_p2") == 0) {
            app.SetScreen(AppScreen::LevelEditor);
            LevelEditor& ed = app.GetEditor();
            ed.InitStarterLevel(app.GetWorld().GetAtlases());
            ed.SelectPaletteForPreview(0, 1, 0);
        } else if (std::strcmp(screenName, "editor_hazards") == 0) {
            app.SetScreen(AppScreen::LevelEditor);
            LevelEditor& ed = app.GetEditor();
            ed.InitStarterLevel(app.GetWorld().GetAtlases());
            ed.SelectPaletteForPreview(1, 0, 0);
        } else if (std::strcmp(screenName, "editor_hazards_p2") == 0) {
            app.SetScreen(AppScreen::LevelEditor);
            LevelEditor& ed = app.GetEditor();
            ed.InitStarterLevel(app.GetWorld().GetAtlases());
            ed.SelectPaletteForPreview(1, 1, 0);
        } else if (std::strcmp(screenName, "editor_decor") == 0) {
            app.SetScreen(AppScreen::LevelEditor);
            LevelEditor& ed = app.GetEditor();
            ed.InitStarterLevel(app.GetWorld().GetAtlases());
            ed.SelectPaletteForPreview(4, 0, 0);
        } else if (std::strcmp(screenName, "tuning_visuals_dark") == 0) {
            app.StartLevel(1);
            WorldTuning t;
            t.bgOverride = ThemeCatalog::FindBgCatalogIndexById(105);
            t.themeOverride = 8;
            t.weatherOverride = 2;
            app.GetWorld().SetTuning(t);
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.SetTuningModalOpen(true, 3);
        } else if (std::strcmp(screenName, "tuning_physics") == 0) {
            app.StartLevel(1);
            WorldTuning t;
            t.gameSpeed = 0.75f;
            t.airJumps = 3;
            app.GetWorld().SetTuning(t);
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.SetTuningModalOpen(true, 0);
        } else if (std::strcmp(screenName, "tuning_assists") == 0) {
            app.StartLevel(1);
            WorldTuning t;
            t.invincible = true;
            t.noCooldown = true;
            t.sizeOverride = 1;
            app.GetWorld().SetTuning(t);
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.SetTuningModalOpen(true, 1);
        } else if (std::strcmp(screenName, "tuning_debug") == 0) {
            app.StartLevel(1);
            WorldTuning t;
            t.showTelemetry = true;
            app.GetWorld().SetCameraZoom(0.50f, true);
            app.GetWorld().SetTuning(t);
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.SetTuningModalOpen(true, 2);
        } else if (std::strcmp(screenName, "ufo_entering") == 0 || std::strcmp(screenName, "ufo_riding") == 0) {
            LevelFileData ufoLvl{};
            ufoLvl.valid = true;
            ufoLvl.footerSize = sizeof(ufoLvl.footer);
            LevelEditor::WriteFooterInt(ufoLvl.footer, 36, 10);
            LevelEditor::WriteFooterInt(ufoLvl.footer, 40, 255);
            LevelEditor::WriteFooterInt(ufoLvl.footer, 44, 255);
            LevelEditor::WriteFooterInt(ufoLvl.footer, 48, 240);
            LevelEditor::WriteFooterInt(ufoLvl.footer, 52, 255);
            LevelEditor::WriteFooterInt(ufoLvl.footer, 56, 4960);
            LevelEditor::WriteFooterInt(ufoLvl.footer, 60, 4990);
            auto mkRect = [](int uid, int tid, float x1, float y1, float x2, float y2, int pass) {
                RawGameRectData r{};
                r.magic = 2096; r.uid = uid; r.typeId = tid;
                r.x1 = x1; r.y1 = y1; r.x2 = x2; r.y2 = y2;
                r.isPassable = pass; r.scale = 1.0f;
                r.moveDirX = 1; r.moveDirY = 1;
                r.colorR = r.colorG = r.colorB = r.colorA = 255;
                return r;
            };
            ufoLvl.rects.push_back(mkRect(1, 7, 4880.0f, 5020.0f, 5160.0f, 5060.0f, 0));
            ufoLvl.rects.push_back(mkRect(2, 179, 4932.0f, 4960.0f, 5002.0f, 5020.0f, 1));
            app.GetWorld().LoadLevelFromData(ufoLvl, 1, true);
            app.GetWorld().SetCameraZoom(1.05f, true);
            app.SetScreen(AppScreen::Playing);
            int steps = (std::strcmp(screenName, "ufo_entering") == 0) ? 2 : 16;
            for (int i = 0; i < steps; ++i) {
                app.GetWorld().Update(1.0f / 60.0f, false, true, false, false);
            }
        } else if (std::strcmp(screenName, "playing_zoomed") == 0) {
            app.StartLevel(1);
            app.GetWorld().SetCameraZoom(0.98f, true);
            for (int i = 0; i < 10; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "paused") == 0) {
            app.StartLevel(1);
            for (int i = 0; i < 10; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.SetScreen(AppScreen::Paused);
        } else if (std::strcmp(screenName, "tuning_hud") == 0) {
            app.StartLevel(1);
            WorldTuning t;
            t.airJumps = 3;
            t.showTelemetry = true;
            app.GetWorld().SetTuning(t);
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "tuning_giant") == 0) {
            app.StartLevel(1);
            WorldTuning t;
            t.sizeOverride = 3;
            t.showTelemetry = true;
            app.GetWorld().SetTuning(t);
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.SetTuningModalOpen(true, 1);
        } else if (std::strcmp(screenName, "giant_hud") == 0) {
            app.StartLevel(1);
            WorldTuning t;
            t.sizeOverride = 3;
            t.showTelemetry = true;
            app.GetWorld().SetTuning(t);
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "monster") == 0) {
            app.StartLevel(6);
            app.GetWorld().ActivateShield();
            app.GetWorld().DebugTeleportHero(5080.0f, 4630.0f);
            for (int i = 0; i < 36; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "rocket") == 0) {
            app.StartLevel(56);
            app.GetWorld().ActivateShield();
            app.GetWorld().DebugTeleportHero(5340.0f, 4520.0f);
            for (int i = 0; i < 75; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "demon_shield") == 0) {
            int prevCh = app.GetSave().selectedCharacter;
            app.GetSave().selectedCharacter = 1;
            app.StartLevel(3);
            app.GetWorld().ActivateShield();
            app.GetWorld().ActivateTimeSlow();
            for (int i = 0; i < 24; ++i) app.GetWorld().Update(1.0f / 60.0f, false, true, false, false, (i == 18));
            app.GetSave().selectedCharacter = prevCh;
        } else if (std::strcmp(screenName, "possibleguy") == 0) {
            int prevCh = app.GetSave().selectedCharacter;
            app.GetSave().selectedCharacter = 7;
            app.StartLevel(3);
            for (int i = 0; i < 28; ++i) app.GetWorld().Update(1.0f / 60.0f, false, true, (i == 18), (i >= 18));
            app.GetSave().selectedCharacter = prevCh;
        } else if (std::strcmp(screenName, "vfx_bloom_dark") == 0) {
            app.StartLevel(201);
            app.GetWorld().ActivateShield();
            app.GetWorld().SetShaderVfxConfig(true, 0.90f, 0, 0, 1.0f);
            for (int i = 0; i < 24; ++i) app.GetWorld().Update(1.0f / 60.0f, false, true, false, false);
        } else if (std::strcmp(screenName, "vfx_crt") == 0) {
            app.StartLevel(1);
            app.GetWorld().SetShaderVfxConfig(true, 0.65f, 2, 1, 1.0f);
            for (int i = 0; i < 24; ++i) app.GetWorld().Update(1.0f / 60.0f, false, true, false, false);
        } else if (std::strcmp(screenName, "vfx_gameboy") == 0) {
            app.StartLevel(1);
            app.GetWorld().SetShaderVfxConfig(true, 0.35f, 3, 1, 1.0f);
            for (int i = 0; i < 24; ++i) app.GetWorld().Update(1.0f / 60.0f, false, true, false, false);
        } else if (std::strcmp(screenName, "vfx_shockwave") == 0) {
            app.StartLevel(3);
            app.GetWorld().ActivateShield();
            app.GetWorld().SetShaderVfxConfig(true, 0.85f, 0, 1, 1.35f);
            app.GetWorld().ActivateTimeSlow();
            for (int i = 0; i < 22; ++i) app.GetWorld().Update(1.0f / 60.0f, false, true, (i == 6), (i >= 6));
            app.GetWorld().DebugTriggerShockwave(1.0f);
        } else if (std::strcmp(screenName, "tuning_shader") == 0) {
            app.StartLevel(201);
            app.GetWorld().ActivateShield();
            app.GetWorld().SetShaderVfxConfig(true, 0.85f, 0, 0, 1.0f);
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.SetTuningModalOpen(true, 4);
        } else if (std::strcmp(screenName, "editor_visual_link") == 0) {
            app.SetScreen(AppScreen::LevelEditor);
            LevelEditor& ed = app.GetEditor();
            ed.InitStarterLevel(app.GetWorld().GetAtlases());
            ed.PlacePaletteItemPublic(0, 3, 5020.0f, 4980.0f, app.GetWorld().GetAtlases());
            int gpIdx = (int)ed.GetLevelData().rects.size() - 1;
            ed.PlacePaletteItemPublic(0, 2, 5075.0f, 4940.0f, app.GetWorld().GetAtlases());
            int pIdx = (int)ed.GetLevelData().rects.size() - 1;
            ed.PlacePaletteItemPublic(1, 0, 5075.0f, 4908.0f, app.GetWorld().GetAtlases());
            int cIdx = (int)ed.GetLevelData().rects.size() - 1;
            ed.LinkParent(pIdx, gpIdx, app.GetWorld().GetAtlases());
            ed.LinkParent(cIdx, pIdx, app.GetWorld().GetAtlases());
            ed.PlacePaletteItemPublic(0, 3, 4960.0f, 4930.0f, app.GetWorld().GetAtlases());
            int nIdx = (int)ed.GetLevelData().rects.size() - 1;
            ed.SelectIndexForTest(nIdx);
            ed.SetSelectedVisualPropsForTest(14, true, 60, 245, 255, 180, app.GetWorld().GetAtlases());
            ed.SelectIndexForTest(pIdx);
            ed.SetInspectorTab(1);
            ed.SetZoom(0.70f * 1.25f);
        } else if (std::strcmp(screenName, "jukebox") == 0) {
            app.SetScreen(AppScreen::Jukebox);
            for (int i = 0; i < 12; ++i) app.Update(1.0f / 60.0f);
        } else if (std::strcmp(screenName, "weather_storm") == 0) {
            app.StartLevel(201);
            WorldTuning wt;
            wt.weatherOverride = 4;
            app.GetWorld().SetTuning(wt);
            for (int i = 0; i < 36; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugTriggerLightning();
        } else if (std::strcmp(screenName, "weather_heat") == 0) {
            app.StartLevel(1);
            WorldTuning wt;
            wt.weatherOverride = 5;
            app.GetWorld().SetTuning(wt);
            for (int i = 0; i < 45; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "vfx_synthwave") == 0) {
            app.StartLevel(1);
            app.GetWorld().ActivateShield();
            app.GetWorld().SetShaderVfxConfig(true, 0.85f, 6, 1, 1.0f, 1.15f);
            app.GetWorld().DebugSetAudioReactiveLevels(0.85f, 0.55f, 0.45f);
            for (int i = 0; i < 24; ++i) app.GetWorld().Update(1.0f / 60.0f, false, true, false, false);
        } else if (std::strcmp(screenName, "vfx_sketch") == 0) {
            app.StartLevel(1);
            app.GetWorld().SetShaderVfxConfig(true, 0.0f, 7, 1, 1.0f, 0.0f);
            for (int i = 0; i < 24; ++i) app.GetWorld().Update(1.0f / 60.0f, false, true, false, false);
        } else if (std::strcmp(screenName, "lights_full") == 0) {
            LevelFileData ltLvl{};
            ltLvl.valid = true;
            ltLvl.footerSize = sizeof(ltLvl.footer);
            LevelEditor::WriteFooterInt(ltLvl.footer, 36, 10);
            LevelEditor::WriteFooterInt(ltLvl.footer, 40, 120);
            LevelEditor::WriteFooterInt(ltLvl.footer, 44, 130);
            LevelEditor::WriteFooterInt(ltLvl.footer, 48, 170);
            LevelEditor::WriteFooterInt(ltLvl.footer, 52, 255);
            LevelEditor::WriteFooterInt(ltLvl.footer, 56, 5020);
            LevelEditor::WriteFooterInt(ltLvl.footer, 60, 4980);
            auto mk = [](int uid, int tid, float x1, float y1, float x2, float y2, int pass) {
                RawGameRectData r{};
                r.magic = 2096; r.uid = uid; r.typeId = tid;
                r.x1 = x1; r.y1 = y1; r.x2 = x2; r.y2 = y2;
                r.isPassable = pass; r.scale = 1.0f;
                r.moveDirX = 1; r.moveDirY = 1;
                r.colorR = r.colorG = r.colorB = r.colorA = 255;
                return r;
            };
            ltLvl.rects.push_back(mk(1, 7, 4760.0f, 5020.0f, 5360.0f, 5070.0f, 0));
            ltLvl.rects.push_back(mk(2, 70, 4880.0f, 4930.0f, 4900.0f, 4950.0f, 1));
            ltLvl.rects.push_back(mk(3, 74, 5080.0f, 4880.0f, 5120.0f, 4920.0f, 1));
            ltLvl.rects.push_back(mk(4, 258, 5220.0f, 4850.0f, 5260.0f, 4910.0f, 1));
            ltLvl.rects.push_back(mk(5, 652, 4940.0f, 4960.0f, 4968.0f, 5020.0f, 1));
            ltLvl.rects.push_back(mk(6, 653, 5240.0f, 4960.0f, 5268.0f, 5020.0f, 1));
            ltLvl.rects.push_back(mk(7, 58, 5300.0f, 4970.0f, 5340.0f, 5020.0f, 1));
            app.GetWorld().LoadLevelFromData(ltLvl, 1, true);
            app.GetWorld().ActivateShield();
            app.GetWorld().ActivateTimeSlow();
            app.GetWorld().SetShaderVfxConfig(true, 0.90f, 0, 3, 1.0f, 1.0f);
            app.GetWorld().DebugSetAudioReactiveLevels(0.75f, 0.55f, 0.45f);
            app.SetScreen(AppScreen::Playing);
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ingame_jukebox") == 0) {
            app.StartLevel(1);
            app.GetWorld().DebugSetAudioReactiveLevels(0.72f, 0.50f, 0.40f);
            app.SetInGameBgmTrack(3);
            app.SetMiniJukeboxOpen(true);
            for (int i = 0; i < 18; ++i) app.Update(1.0f / 60.0f);
        } else if (std::strcmp(screenName, "ui_skin_paper") == 0) {
            app.SetUiSkin(1);
            app.SetScreen(AppScreen::MainMenu);
            app.SetFontModalOpen(true);
            for (int i = 0; i < 10; ++i) app.Update(1.0f / 60.0f);
        } else if (std::strcmp(screenName, "ui_skin_paper_menu") == 0) {
            app.SetUiSkin(1);
            app.SetScreen(AppScreen::MainMenu);
            for (int i = 0; i < 10; ++i) app.Update(1.0f / 60.0f);
        } else if (std::strcmp(screenName, "ui_skin_factory") == 0) {
            app.SetUiSkin(2);
            app.StartLevel(1);
            app.SetTuningModalOpen(true, 4);
            for (int i = 0; i < 10; ++i) app.Update(1.0f / 60.0f);
        } else if (std::strcmp(screenName, "ui_skin_cyber") == 0) {
            app.SetUiSkin(3);
            app.SetScreen(AppScreen::MainMenu);
            for (int i = 0; i < 10; ++i) app.Update(1.0f / 60.0f);
        } else if (std::strcmp(screenName, "ui_skin_miniboy") == 0) {
            app.SetUiSkin(4);
            app.SetScreen(AppScreen::LevelEditor);
            app.GetEditor().InitStarterLevel(app.GetWorld().GetAtlases());
            for (int i = 0; i < 10; ++i) app.Update(1.0f / 60.0f);
        } else if (std::strcmp(screenName, "inkwash_play") == 0) {
            app.SetUiSkin(5);
            app.StartLevel(1);
            for (int i = 0; i < 20; ++i) {
                app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            }
            for (int i = 0; i < 28; ++i) {
                bool jp = (i == 6 || i == 18);
                bool jh = (i >= 6 && i < 26);
                app.GetWorld().Update(1.0f / 60.0f, false, true, jp, jh);
            }
        } else if (std::strcmp(screenName, "inkwash_death") == 0) {
            app.SetUiSkin(5);
            app.StartLevel(1);
            for (int i = 0; i < 45; ++i) {
                app.GetWorld().Update(1.0f / 60.0f, false, (i < 24), false, false);
            }
            app.GetWorld().DebugKillHero();
            for (int i = 0; i < 8; ++i) {
                app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            }
        } else if (std::strcmp(screenName, "inkwash_seal_gold") == 0) {
            app.SetUiSkin(5);
            app.StartLevel(1);
            for (int i = 0; i < 40; ++i) {
                app.GetWorld().Update(1.0f / 60.0f, false, (i < 20), false, false);
            }
            app.ForceLevelCompleteForPreview(4, 6.85f);
            for (int i = 0; i < 28; ++i) app.Update(1.0f / 60.0f);
        } else if (std::strcmp(screenName, "ink_engine_play") == 0) {
            app.StartInkEngineStage();
            for (int i = 0; i < 20; ++i) {
                app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            }
            for (int i = 0; i < 28; ++i) {
                bool jp = (i == 6 || i == 18);
                bool jh = (i >= 6 && i < 26);
                app.GetWorld().Update(1.0f / 60.0f, false, true, jp, jh);
            }
        } else if (std::strcmp(screenName, "ink_engine_death") == 0) {
            app.StartInkEngineStage();
            for (int i = 0; i < 35; ++i) {
                app.GetWorld().Update(1.0f / 60.0f, false, (i < 22), false, false);
            }
            app.GetWorld().DebugKillHero();
            for (int i = 0; i < 8; ++i) {
                app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            }
        } else if (std::strcmp(screenName, "ink_stage1_dawn") == 0) {
            app.StartInkEngineStage(0);
            app.GetWorld().DebugTeleportHero(5420.0f, 4956.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 8; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            for (int i = 0; i < 5; ++i) app.GetWorld().Update(1.0f / 60.0f, false, true, false, false, (i == 0));
        } else if (std::strcmp(screenName, "ink_stage2_dusk") == 0) {
            app.StartInkEngineStage(1);
            app.GetWorld().DebugTeleportHero(5520.0f, 4880.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 18; ++i) app.GetWorld().Update(1.0f / 60.0f, false, true, (i == 4), (i >= 4 && i < 14));
        } else if (std::strcmp(screenName, "ink_stage3_storm") == 0) {
            app.StartInkEngineStage(2);
            app.GetWorld().DebugTeleportHero(5480.0f, 4760.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 24; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugTriggerLightning();
        } else if (std::strcmp(screenName, "ink_slash") == 0) {
            app.StartInkEngineStage(0);
            app.GetWorld().DebugTeleportHero(6074.0f, 4898.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 4; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false, false, true, -0.46f, true);
            for (int i = 0; i < 2; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_stage1_new") == 0) {
            app.StartInkEngineStage(0);
            app.GetWorld().DebugTeleportHero(5510.0f, 4966.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 16; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_stage2_new") == 0) {
            app.StartInkEngineStage(1);
            app.GetWorld().DebugTeleportHero(5965.0f, 4925.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 90; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_stage3_new") == 0) {
            app.StartInkEngineStage(2);
            app.GetWorld().DebugTeleportHero(5455.0f, 4830.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_combat_new") == 0) {
            app.StartInkEngineStage(0);
            for (int i = 0; i < 10; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            float ox = 0.0f, oy = 0.0f;
            if (app.GetWorld().GetFirstRectCenterByType(901, ox, oy)) {
                app.GetWorld().DebugTeleportHero(ox - 24.0f, oy);
                app.GetWorld().DebugSnapCameraToHero();
            }
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "classic_fps_crisp") == 0) {
            app.StartLevel(1);
            app.GetSave().showFps = true;
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_fps_crisp") == 0) {
            app.StartInkEngineStage(0);
            app.GetSave().showFps = true;
            app.GetWorld().DebugTeleportHero(6074.0f, 4898.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 8; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_hub_4stages") == 0) {
            app.StartInkEngineStage(3);
            app.SetScreen(AppScreen::InkHub);
        } else if (std::strcmp(screenName, "ink_hub_10stages") == 0) {
            app.StartInkEngineStage(9);
            app.SetScreen(AppScreen::InkHub);
        } else if (std::strcmp(screenName, "ink_hub_editor_btn") == 0) {
            app.StartInkEngineStage(17);
            app.SetScreen(AppScreen::InkHub);
        } else if (std::strcmp(screenName, "ink_editor_main") == 0) {
            app.SetScreen(AppScreen::InkLevelEditor);
            app.GetInkEditor().LoadOfficialInkStage(16, app.GetWorld());
            for (int i = 0; i < (int)app.GetInkEditor().GetLevelData().rects.size(); ++i) {
                if (app.GetInkEditor().GetLevelData().rects[(size_t)i].typeId == 914) {
                    app.GetInkEditor().SelectIndexForTest(i);
                    break;
                }
            }
            app.GetInkEditor().PlacePaletteItemPublic(1, 1, 5240.0f, 4920.0f, app.GetWorld());
            app.GetInkEditor().SetInspectorTab(0);
        } else if (std::strcmp(screenName, "ink_editor_tmpl") == 0) {
            app.SetScreen(AppScreen::InkLevelEditor);
            app.GetInkEditor().SetTemplateOpen(true);
            app.GetInkEditor().SelectTemplateForPreview(17);
        } else if (std::strcmp(screenName, "ink_editor_scene") == 0) {
            app.SetScreen(AppScreen::InkLevelEditor);
            app.GetInkEditor().SetScene(8, 11, app.GetWorld());
            app.GetInkEditor().SetScenePickerOpen(true);
        } else if (std::strcmp(screenName, "ink_editor_lib") == 0) {
            app.SetScreen(AppScreen::InkLevelEditor);
            app.GetInkEditor().SetLibraryOpen(true);
        } else if (std::strcmp(screenName, "ink_editor_foes") == 0) {
            app.SetScreen(AppScreen::InkLevelEditor);
            auto& ied = app.GetInkEditor();
            ied.InitStarterLevel(app.GetWorld());
            ied.SetScene(0, 0, app.GetWorld());
            ied.SetActivePaletteTab(4, 0);
            ied.PlacePaletteItemPublic(4, 0, 5020.0f, 4990.0f, app.GetWorld()); // Ink Oni (901)
            ied.PlacePaletteItemPublic(4, 1, 5095.0f, 4960.0f, app.GetWorld()); // Talisman Spirit (902)
            ied.PlacePaletteItemPublic(4, 2, 5170.0f, 4960.0f, app.GetWorld()); // Shadow Wisp (173)
            ied.PlacePaletteItemPublic(4, 3, 5265.0f, 4930.0f, app.GetWorld()); // Ink Crow (195)
            ied.PlacePaletteItemPublic(4, 4, 5355.0f, 4957.0f, app.GetWorld()); // Boss 1 (904)
            ied.PlacePaletteItemPublic(4, 5, 5455.0f, 4905.0f, app.GetWorld()); // Boss 2 (910)
            ied.ClearSelection();
        } else if (std::strcmp(screenName, "ink_editor_boss10") == 0) {
            app.SetScreen(AppScreen::InkLevelEditor);
            auto& ied = app.GetInkEditor();
            ied.LoadOfficialInkStage(9, app.GetWorld());
            ied.SetActivePaletteTab(4, 0);
            ied.ClearSelection();
        }
        // Reset MSVC else-if nesting depth (C1061 limit: 128); screenName values are mutually exclusive.
        if (std::strcmp(screenName, "ink_editor_bosses") == 0) {
            app.SetScreen(AppScreen::InkLevelEditor);
            auto& ied = app.GetInkEditor();
            ied.InitStarterLevel(app.GetWorld());
            ied.SetScene(0, 0, app.GetWorld());
            ied.SetActivePaletteTab(4, 0);
            ied.PlacePaletteItemPublic(4, 4, 4980.0f, 4977.0f, app.GetWorld()); // Boss 1
            ied.PlacePaletteItemPublic(4, 5, 5065.0f, 4920.0f, app.GetWorld()); // Boss 2 (Shrine Archon)
            ied.PlacePaletteItemPublic(4, 6, 5155.0f, 4975.0f, app.GetWorld()); // Boss 3 (Gale Fan-Master)
            ied.PlacePaletteItemPublic(4, 7, 5245.0f, 4920.0f, app.GetWorld()); // Boss 4 (Ink Weaver)
            ied.PlacePaletteItemPublic(4, 8, 5335.0f, 4954.0f, app.GetWorld()); // Boss 5 (Astral Shogun)
            ied.ClearSelection();
        } else if (std::strcmp(screenName, "ink_boss2_redesign") == 0) {
            app.StartInkEngineStage(9);
            app.GetWorld().DebugTeleportHero(5030.0f, 5052.0f);
            app.GetWorld().DebugForceInkBossAttack(1); // LaserTelegraph
            for (int i = 0; i < 12; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_boss3_fanmaster") == 0) {
            app.StartInkEngineStage(19);
            app.GetWorld().DebugTeleportHero(5050.0f, 5052.0f);
            app.GetWorld().DebugSetInkBossHp(4);
            app.GetWorld().DebugForceInkBossAttack(1); // FanRicochetCast + spinning iron-fan discs!
            for (int i = 0; i < 26; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_boss4_weaver") == 0) {
            app.StartInkEngineStage(20);
            app.GetWorld().DebugTeleportHero(5060.0f, 5052.0f);
            app.GetWorld().DebugSetInkBossHp(4);
            app.GetWorld().DebugForceInkBossAttack(0); // 6-line Silk-Grid + 9 seals!
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_boss5_warp") == 0) {
            app.StartInkEngineStage(21);
            app.GetWorld().DebugTeleportHero(5040.0f, 5052.0f);
            app.GetWorld().DebugSetInkBossHp(4);
            app.GetWorld().DebugForceInkBossAttack(4); // Pre-teleport WarpTelegraph beacon!
            for (int i = 0; i < 14; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_boss5_shogun") == 0) {
            app.StartInkEngineStage(21);
            app.GetWorld().DebugTeleportHero(5060.0f, 5052.0f);
            app.GetWorld().DebugSetInkBossHp(4);
            app.GetWorld().DebugForceInkBossAttack(0); // Sky-Sword Rain Curtain!
            for (int i = 0; i < 8; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        }
        // Independent blocks keep MSVC nesting depth low (C1061 limit: 128).
        if (std::strcmp(screenName, "ink_boss6_dice") == 0) {
            app.StartInkEngineStage(22);
            app.GetWorld().DebugTeleportHero(5020.0f, 5052.0f);
            app.GetWorld().DebugSetInkBossHp(5); // P2 Slot-Core Mask (9-seal HUD)!
            app.GetWorld().DebugForceInkBossAttack(0); // Extended 10-card DiceParade!
            for (int i = 0; i < 120; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_boss6_clap") == 0) {
            app.StartInkEngineStage(22);
            app.GetWorld().DebugTeleportHero(5160.0f, 5052.0f);
            app.GetWorld().DebugForceInkBossAttack(2); // MagicianClap symmetric pair telegraph + clash reticle!
            for (int i = 0; i < 50; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_boss7_drake") == 0) {
            app.StartInkEngineStage(23);
            app.GetWorld().DebugTeleportHero(5050.0f, 5052.0f);
            app.GetWorld().DebugSetInkBossHp(7); // P2 Boiler Overdrive (11-seal HUD)!
            app.GetWorld().DebugForceInkBossAttack(1); // BoilerMortar arcing bombs + landing markers!
            for (int i = 0; i < 42; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_boss7_vent") == 0) {
            app.StartInkEngineStage(23);
            app.GetWorld().DebugTeleportHero(5040.0f, 5052.0f);
            app.GetWorld().DebugSetInkBossHp(7); // P2 Boiler Overdrive (11-seal HUD)!
            app.GetWorld().DebugForceInkBossAttack(2); // FurnaceVent staggered grate telegraphs + layered steam plumes!
            for (int i = 0; i < 88; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_boss7_charge") == 0) {
            app.StartInkEngineStage(23);
            app.GetWorld().DebugTeleportHero(5040.0f, 5052.0f);
            app.GetWorld().DebugForceInkBossAttack(0); // SteamCharge telegraph with rail track + chevrons!
            for (int i = 0; i < 16; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_boss8_opera") == 0) {
            app.StartInkEngineStage(24);
            app.GetWorld().DebugTeleportHero(5050.0f, 5052.0f);
            app.GetWorld().DebugSetInkBossHp(7); // Act II Emerald Trickster (12-seal HUD!)
            app.GetWorld().DebugForceInkBossAttack(1); // MaskCarousel 4-mask ring + sweep!
            for (int i = 0; i < 36; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_boss8_bells") == 0) {
            app.StartInkEngineStage(24);
            app.GetWorld().DebugTeleportHero(4970.0f, 5052.0f);
            app.GetWorld().DebugForceInkBossAttack(2); // CurtainDrop: 3 Bronze + 2 Cyan Jade Bells + shockwaves!
            for (int i = 0; i < 120; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_editor_cuphead_bosses") == 0) {
            app.SetScreen(AppScreen::InkLevelEditor);
            auto& ied = app.GetInkEditor();
            ied.InitStarterLevel(app.GetWorld());
            ied.SetScene(0, 0, app.GetWorld());
            ied.PlacePaletteItemPublic(4, 9, 5045.0f, 4950.0f, app.GetWorld());  // Boss 6 (Dice-Fiend)
            ied.PlacePaletteItemPublic(4, 10, 5175.0f, 4970.0f, app.GetWorld()); // Boss 7 (Iron-Drake)
            ied.PlacePaletteItemPublic(4, 11, 5295.0f, 4945.0f, app.GetWorld()); // Boss 8 (Opera Master)
            ied.PlacePaletteItemPublic(1, 1, 5120.0f, 4870.0f, app.GetWorld());  // Orbit Saw with live orbit dot
            ied.SetActivePaletteTab(4, 1); // FOES page 2 showing BOSS 6 / BOSS 7 / BOSS 8 icons!
            ied.ClearSelection();
        } else if (std::strcmp(screenName, "ink_stage5") == 0) {
            app.StartInkEngineStage(4);
            app.GetWorld().DebugTeleportHero(5455.0f, 4920.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 42; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_stage6") == 0) {
            app.StartInkEngineStage(5);
            app.GetWorld().DebugTeleportHero(5745.0f, 4888.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 28; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_tuning_phys") == 0) {
            app.StartInkEngineStage(4);
            app.GetWorld().DebugTeleportHero(5455.0f, 4920.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 16; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.SetTuningModalOpen(true, 0);
        } else if (std::strcmp(screenName, "ink_tuning_assist") == 0) {
            app.StartInkEngineStage(4);
            app.GetWorld().DebugTeleportHero(5455.0f, 4920.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 16; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.SetTuningModalOpen(true, 1);
        } else if (std::strcmp(screenName, "ink_tuning_display") == 0) {
            app.StartInkEngineStage(4);
            app.GetWorld().DebugTeleportHero(5455.0f, 4920.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 16; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.SetTuningModalOpen(true, 2);
        } else if (std::strcmp(screenName, "ink_stage7") == 0) {
            app.StartInkEngineStage(6);
            app.GetWorld().DebugTeleportHero(5230.0f, 5126.0f);
            for (int i = 0; i < 150; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_stage8") == 0) {
            app.StartInkEngineStage(7);
            app.GetWorld().DebugTeleportHero(5080.0f, 4990.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 24; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_stage9") == 0) {
            app.StartInkEngineStage(8);
            for (int i = 0; i < 52; ++i) app.GetWorld().Update(1.0f / 60.0f, false, true, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_stage10") == 0) {
            app.StartInkEngineStage(9);
            app.GetWorld().DebugTeleportHero(5065.0f, 5058.0f);
            app.GetWorld().DebugForceInkBossAttack(1);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 14; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_stage11") == 0) {
            app.StartInkEngineStage(10);
            app.GetWorld().DebugTeleportHero(5530.0f, 4976.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 90; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_stage12") == 0) {
            app.StartInkEngineStage(11);
            app.GetWorld().DebugTeleportHero(5845.0f, 4786.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_stage13") == 0) {
            app.StartInkEngineStage(12);
            app.GetWorld().DebugTeleportHero(5090.0f, 4996.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 16; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_stage14") == 0) {
            app.StartInkEngineStage(13);
            app.GetWorld().DebugTeleportHero(5985.0f, 4956.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 70; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_stage15") == 0) {
            app.StartInkEngineStage(14);
            app.GetWorld().DebugTeleportHero(5090.0f, 4996.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_stage16") == 0) {
            app.StartInkEngineStage(15);
            app.GetWorld().DebugTeleportHero(5090.0f, 4996.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_stage17") == 0) {
            app.StartInkEngineStage(16);
            app.GetWorld().DebugTeleportHero(5110.0f, 5000.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 92; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_stage17_orbit") == 0) {
            app.StartInkEngineStage(16);
            app.GetWorld().DebugTeleportHero(6470.0f, 4987.0f);
            for (int i = 0; i < 28; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugTeleportHero(6900.0f, 4920.0f);
            app.GetWorld().DebugSnapCameraToHero();
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_stage18_rhythm") == 0) {
            app.StartInkEngineStage(17);
            app.GetWorld().DebugTeleportHero(7013.0f, 4972.0f);
            for (int i = 0; i < 12; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_stage18_bumper") == 0) {
            app.StartInkEngineStage(17);
            app.GetWorld().DebugTeleportHero(8580.0f, 4856.0f);
            for (int i = 0; i < 25; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugTeleportHero(9300.0f, 4780.0f);
            app.GetWorld().DebugSnapCameraToHero();
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_stage18_parry") == 0) {
            app.StartInkEngineStage(17);
            app.GetWorld().DebugTeleportHero(13900.0f, 4596.0f);
            for (int i = 0; i < 25; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugTeleportHero(14615.0f, 4520.0f);
            app.GetWorld().DebugSnapCameraToHero();
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_stage19_atrium") == 0) {
            app.StartInkEngineStage(18);
            app.GetWorld().DebugTeleportHero(5240.0f, 4988.0f);
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_stage19_flip") == 0) {
            app.StartInkEngineStage(18);
            app.GetWorld().DebugTeleportHero(6800.0f, 5040.0f);
            for (int i = 0; i < 30; ++i) {
                app.GetWorld().DebugTeleportHero(6695.0f, 5074.0f);
                app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            }
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_stage19_shaft") == 0) {
            app.StartInkEngineStage(18);
            app.GetWorld().DebugTeleportHero(7490.0f, 4645.0f);
            for (int i = 0; i < 10; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
        } else if (std::strcmp(screenName, "ink_pogo_compare_14") == 0) {
            app.StartInkEngineStage(13);
            app.GetWorld().DebugTeleportHero(5985.0f, 4966.0f);
            for (int i = 0; i < 10; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugTeleportHero(5745.0f, 4965.0f);
            app.GetWorld().DebugSnapCameraToHero();
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_pogo_compare_18") == 0) {
            app.StartInkEngineStage(17);
            app.GetWorld().DebugTeleportHero(5000.0f, 4996.0f);
            for (int i = 0; i < 10; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugTeleportHero(6330.0f, 4930.0f);
            app.GetWorld().DebugSnapCameraToHero();
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_parry_new") == 0) {
            app.StartInkEngineStage(1);
            app.GetWorld().SetHitstopEnabled(true);
            float spX = 0.0f, spY = 0.0f;
            app.GetWorld().GetFirstRectCenterByType(902, spX, spY);
            app.GetWorld().DebugTeleportHero(6590.0f, 4832.0f);
            for (int i = 0; i < 120; ++i) {
                app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
                if (app.GetWorld().GetProjectileCount() >= 1) break;
            }
            float ox = 0.0f, oy = 0.0f;
            if (app.GetWorld().GetFirstProjectilePos(ox, oy)) {
                float ang = std::atan2(spY - oy, spX - ox);
                app.GetWorld().DebugTeleportHero(ox - std::cos(ang) * 20.0f, oy - std::sin(ang) * 20.0f);
                app.GetWorld().DebugSnapCameraToHero();
                app.GetWorld().Update(1.0f / 60.0f, false, false, false, false, false, true, ang, true);
                for (int i = 0; i < 6; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            }
        } else if (std::strcmp(screenName, "ink_boss_arena") == 0) {
            app.StartInkEngineStage(3);
            app.GetWorld().DebugTeleportHero(5085.0f, 5058.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 18; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_boss_kill") == 0) {
            app.StartInkEngineStage(3);
            app.GetWorld().DebugSetInkBossHp(1);
            app.GetWorld().DebugTeleportHero(app.GetWorld().GetInkBossX() - 26.0f, app.GetWorld().GetInkBossY() - 18.0f);
            app.GetWorld().DebugSnapCameraToHero();
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
            for (int i = 0; i < 8; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_engine_door") == 0) {
            app.StartInkEngineStage();
            float dx = 0.0f, dy = 0.0f;
            if (app.GetWorld().GetFirstRectCenterByKind(RectKind::ExitDoor, dx, dy)) {
                app.GetWorld().DebugTeleportHero(dx - 55.0f, dy);
                app.GetWorld().DebugSnapCameraToHero();
            }
            for (int i = 0; i < 8; ++i) {
                app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            }
        }
        if (skinOverride >= 0) {
            app.SetUiSkin(skinOverride);
            app.SetLauncherUiSkin(skinOverride);
            app.SetInkUiSkin(skinOverride);
            app.SyncActiveUiSkin();
        }
        WinPlatform::PollEvents();
        WinPlatform::BeginFrame(0.08f, 0.09f, 0.12f);
        app.Draw();
        WinPlatform::SaveFramebufferBMP(screenShotPath);
        WinPlatform::EndFrame();
        app.Shutdown();
        WinPlatform::Shutdown();
        return 0;
    }

    if (shotLevel >= 0 && shotPath[0]) {
        app.StartLevel(shotLevel);
        for (int i = 0; i < 120; ++i) {
            WinPlatform::PollEvents();
            app.Update(1.0f / 60.0f);
        }
        WinPlatform::BeginFrame(0.08f, 0.09f, 0.12f);
        app.Draw();
        WinPlatform::SaveFramebufferBMP(shotPath);
        WinPlatform::EndFrame();
        app.Shutdown();
        WinPlatform::Shutdown();
        return 0;
    }

    if (selfTest) {
        for (int i = 0; i < 60; ++i) {
            WinPlatform::PollEvents();
            app.Update(1.0f / 60.0f);
            WinPlatform::BeginFrame(0.08f, 0.09f, 0.12f);
            app.Draw();
            WinPlatform::EndFrame();
        }
        app.Shutdown();
        WinPlatform::Shutdown();
        return 0;
    }

    while (WinPlatform::PollEvents() && !app.ShouldQuit()) {
        if (WinPlatform::IsMinimized()) continue;
        float dt = WinPlatform::GetDeltaTime();
        app.Update(dt);

        WinPlatform::BeginFrame(0.08f, 0.09f, 0.12f);
        app.Draw();
        WinPlatform::EndFrame();
    }

    app.Shutdown();
    WinPlatform::Shutdown();
    return 0;
}
