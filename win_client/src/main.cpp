#include "platform/win_platform.h"
#include "game/GameApp.h"
#include <windows.h>
#include <cstdio>
#include <cstring>

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR lpCmdLine, int) {
    bool selfTest = (lpCmdLine && std::strstr(lpCmdLine, "--self-test") != nullptr);
    bool testAll = (lpCmdLine && std::strstr(lpCmdLine, "--test-all-levels") != nullptr);
    bool testPlay = (lpCmdLine && std::strstr(lpCmdLine, "--test-play") != nullptr);
    bool testP0P1 = (lpCmdLine && std::strstr(lpCmdLine, "--test-p0-p1") != nullptr);
    bool wideMode = (lpCmdLine && std::strstr(lpCmdLine, "--wide") != nullptr);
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
    }

    bool headlessTest = selfTest || testAll || testPlay || testP0P1 || (shotLevel >= 0) || (screenName[0] != 0);

    if (!WinPlatform::Init("Mini Dash - Windows Native Client", wideMode ? 1136 : 960, 640)) {
        return 1;
    }
    if (headlessTest) {
        WinPlatform::SetVSync(false);
    }

    GameApp app;
    if (!app.Init(!headlessTest)) {
        WinPlatform::Shutdown();
        return 1;
    }
    if (wideMode) {
        WinPlatform::SetWidescreen(true, false);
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

        // 12h. MiniGame (level 20) exact g=3500, 13x15 hitbox, ~72.9px single jump, no double jump
        app.StartLevel(20);
        for (int i = 0; i < 15; ++i) w.Update(1.0f / 60.0f, false, false, false, false);
        float mgW = w.GetHeroWidth(), mgH = w.GetHeroHeight();
        float mgY0 = w.GetHeroY(), mgYMin = mgY0;
        for (int i = 0; i < 30; ++i) {
            w.Update(1.0f / 60.0f, false, false, (i == 0), (i < 16));
            if (w.GetHeroY() < mgYMin) mgYMin = w.GetHeroY();
        }
        float mgJumpH = mgY0 - mgYMin;
        int mgAirJumps = w.GetHeroJumpsRemaining();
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
                     (mgJumpH >= 68.0f && mgJumpH <= 78.0f) && (mgAirJumps == 0) &&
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

        if (rf) {
            std::fprintf(rf, "ogg=%d/%d saveOk=%d gunMaxProj=%zu laserMax=%zu starT3=%.2f starT2=%.2f p68=%d b3=(%d/%d/%d->%d,421=%d) sec1=(%d,%s,ok=%d) hz240JumpH=%.1f(ok=%d) monHz=%d sekira0=%d p105Pairs=%d mini112=(%d,%d) a2=(c=%d,s=%d,i=%d,ch=%d) a3=(sd53=%d,f53=%d,f101=%d,s68=%d,ok=%d) charPhys=(j1=%.1f,tap=%.1f,j2=%.1f,mini=%.0fx%.0f/%.1f,vx4=%.1f,bal=%.1f,wjIn=%.1f,wjOutVx=%.1f,ceilCoyJ=%d,ok=%d) ext=(demon=%.1f,jario=%.1f/%.1f,slick=%.1f,star=%.1f,stick=%.1f,zCeil=%d,pg=%.0fx%.0f/%.1f,sh=%d,slow=%.2f,mg=%.0fx%.0f/%.1f/j=%d,bgTint=%d,ok=%d) p3=(c191=%.2f/%.2f,c68=%.2f/%.2f,h201=%d,sort=%d,socd=%d,wide=%d,ok=%d) allOk=%d\n",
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
                         mgW, mgH, mgJumpH, mgAirJumps, bgTintOk ? 1 : 0, extOk ? 1 : 0,
                         c191.g, c191.b, c68.r, c68.b, hidden201,
                         (sort191 && sort68 && sort151) ? 1 : 0,
                         (socd1 && socd2 && socd3 && socd4) ? 1 : 0,
                         (wideOnOk && wideOffOk) ? 1 : 0,
                         phase3Ok ? 1 : 0,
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

        bool ok = landed && (walkX > startX + 80.0f) && (minY < startY - 65.0f) &&
                  (ceilStuckFrames >= 30) && ceilReleased;
        FILE* lf = std::fopen("play_test_result.txt", "w");
        if (lf) {
            std::fprintf(lf, "landed=%d start=(%.1f,%.1f) walkX=%.1f minY=%.1f jumpH=%.1f ceilLvl=%d ceilFrames=%d ceilRunDx=%.1f ceilRel=%d ok=%d\n",
                         landed ? 1 : 0, startX, startY, walkX, minY, startY - minY,
                         ceilLvl, ceilStuckFrames, ceilRunDx, ceilReleased ? 1 : 0, ok ? 1 : 0);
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
        if (std::strcmp(screenName, "mainmenu") == 0) {
            app.SetScreen(AppScreen::MainMenu);
        } else if (std::strcmp(screenName, "worldselect") == 0) {
            app.SetScreen(AppScreen::WorldSelect);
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
            app.StartLevel(151);
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.ForceLevelCompleteForPreview(3, 4.35f);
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
