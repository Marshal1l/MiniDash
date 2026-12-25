#include "platform/win_platform.h"
#include "engine/Loc.h"
#include "engine/UiTheme.h"
#include "engine/TypeMap.h"
#include "engine/ThemeCatalog.h"
#include "game/GameApp.h"
#include "game/InkMechanismCatalog.h"
#include "tests/RegressionTests.h"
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
        int rc = RegressionTests::RunBenchPerf(app);
        app.Shutdown();
        WinPlatform::Shutdown();
        return rc;
    }
    if (testP0P1) {
        int rc = RegressionTests::RunTestP0P1(app);
        app.Shutdown();
        WinPlatform::Shutdown();
        return rc;
    }
    if (testPlay) {
        int rc = RegressionTests::RunTestPlay(app);
        app.Shutdown();
        WinPlatform::Shutdown();
        return rc;
    }
    if (testAll) {
        int rc = RegressionTests::RunTestAllLevels(app);
        app.Shutdown();
        WinPlatform::Shutdown();
        return rc;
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
        } else if (std::strcmp(screenName, "ink_boss_rush") == 0) {
            app.StartInkBossRush();
            for (int i = 0; i < 36; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugSnapCameraToHero();
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_f5_renderlab") == 0) {
            app.StartInkEngineStage(44);
            for (int i = 0; i < 42; ++i) {
                app.GetWorld().Update(1.0f / 60.0f, false, (i >= 10 && i < 24), false, false, (i == 22));
                WinPlatform::BeginFrame(0.06f, 0.08f, 0.12f);
                app.Draw();
                WinPlatform::EndFrame();
                const float simMs = 5.4f + 2.1f * std::sin((float)i * 0.34f) + ((i % 13 == 0) ? 4.8f : 0.0f);
                app.GetInkRenderLab().RecordFrameSample(simMs, WinPlatform::GetLastFrameStats());
            }
            app.GetWorld().DebugSnapCameraToHero();
            app.SetTuningModalOpen(true, 2);
        } else if (std::strcmp(screenName, "hybrid_select") == 0) {
            app.SelectWorld(5, false);
            app.SetScreen(AppScreen::LevelSelect);
        } else if (std::strncmp(screenName, "ink_stage", 9) == 0) {
            int stageNum = 0;
            if (std::sscanf(screenName + 9, "%d", &stageNum) == 1 && stageNum >= 1) {
                app.StartInkEngineStage(stageNum - 1);
                for (int i = 0; i < 36; ++i) {
                    app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
                }
                if (app.GetWorld().IsInkBossActive()) {
                    const float bx = app.GetWorld().GetInkBossX();
                    const float hx = app.GetWorld().GetHeroX();
                    const float hy = app.GetWorld().GetHeroY();
                    const float midX = (std::max)(hx, bx - 165.0f);
                    app.GetWorld().DebugTeleportHero(midX, hy);
                }
                app.GetWorld().DebugSnapCameraToHero();
                app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            }
        }
        // Wave 3 visual & combat verification presets (independent block avoids MSVC C1061 nesting limit).
        if (std::strcmp(screenName, "ink_arch_bamboo") == 0) {
            app.StartInkEngineStage(44);
            app.GetWorld().DebugTeleportHero(4985.0f, 5048.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 24; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_arch_forge") == 0) {
            app.StartInkEngineStage(45);
            app.GetWorld().DebugTeleportHero(5015.0f, 5048.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 24; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_arch_sunken") == 0) {
            app.StartInkEngineStage(46);
            app.GetWorld().DebugTeleportHero(5020.0f, 5048.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 24; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_arch_astral") == 0) {
            app.StartInkEngineStage(47);
            app.GetWorld().DebugTeleportHero(5060.0f, 5048.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 24; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_style_ukiyoe") == 0) {
            app.StartInkEngineStage(44);
            app.GetWorld().SetInkArtStyle(1);
            app.GetWorld().DebugTeleportHero(4990.0f, 5048.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 24; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_style_cel") == 0) {
            app.StartInkEngineStage(45);
            app.GetWorld().SetInkArtStyle(2);
            app.GetWorld().DebugTeleportHero(4990.0f, 5048.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 16; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false, false, true, -0.18f, true);
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_style_anamorphic") == 0) {
            app.StartInkEngineStage(37);
            app.GetWorld().SetInkArtStyle(3);
            for (int i = 0; i < 18; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugTeleportHero(app.GetWorld().GetInkBossX() - 95.0f, app.GetWorld().GetHeroY());
            app.GetWorld().DebugSnapCameraToHero();
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false, false, true, -0.10f, true);
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_style_noir") == 0) {
            app.StartInkEngineStage(27);
            app.GetWorld().SetInkArtStyle(4);
            for (int i = 0; i < 18; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugTeleportHero(app.GetWorld().GetInkBossX() - 88.0f, app.GetWorld().GetHeroY());
            app.GetWorld().DebugSnapCameraToHero();
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false, false, true, -0.15f, true);
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "ink_f5_artstyle") == 0) {
            app.StartInkEngineStage(45);
            app.GetInkRenderLab().SetArtStyleMode(2);
            app.GetWorld().SetInkRenderLab(app.GetInkRenderLab().GetSettings());
            for (int i = 0; i < 36; ++i) {
                app.GetWorld().Update(1.0f / 60.0f, false, (i >= 8 && i < 20), false, false, false);
                WinPlatform::BeginFrame(0.06f, 0.08f, 0.12f);
                app.Draw();
                WinPlatform::EndFrame();
                const float simMs = 5.2f + 1.8f * std::sin((float)i * 0.32f) + ((i % 12 == 0) ? 3.9f : 0.0f);
                app.GetInkRenderLab().RecordFrameSample(simMs, WinPlatform::GetLastFrameStats());
            }
            app.GetWorld().DebugSnapCameraToHero();
            app.SetTuningModalOpen(true, 0);
        } else if (std::strcmp(screenName, "ink_combat_hit") == 0) {
            app.StartInkEngineStage(9);
            app.GetWorld().SetHitstopEnabled(true);
            app.GetWorld().DebugSetInkBossHp(4);
            for (int i = 0; i < 8; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugTeleportHero(app.GetWorld().GetInkBossX() - 38.0f, app.GetWorld().GetInkBossY() + 4.0f);
            app.GetWorld().DebugSnapCameraToHero();
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false, false, true, -0.15f, true);
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        }
        // Wave 4 visual, Nano Banana sprite, ControlsModal, DSP & anti-glare presets (independent block avoids C1061).
        if (std::strcmp(screenName, "w4_nb_boss_drum") == 0) {
            app.StartInkEngineStage(37);
            app.GetWorld().SetHitstopEnabled(true);
            for (int i = 0; i < 18; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            const float hy0 = app.GetWorld().GetHeroY();
            app.GetWorld().DebugTeleportHero(app.GetWorld().GetInkBossX() - 34.0f, app.GetWorld().GetInkBossY());
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false, false, true, 0.0f, true);
            app.GetWorld().DebugTeleportHero(app.GetWorld().GetInkBossX() - 96.0f, hy0);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 4; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "w4_nb_boss_opera") == 0) {
            app.StartInkEngineStage(24);
            for (int i = 0; i < 24; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugTeleportHero(app.GetWorld().GetInkBossX() - 108.0f, app.GetWorld().GetHeroY());
            app.GetWorld().DebugSnapCameraToHero();
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "w4_nb_boss_lotus") == 0) {
            app.StartInkEngineStage(25);
            for (int i = 0; i < 24; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugTeleportHero(app.GetWorld().GetInkBossX() - 112.0f, app.GetWorld().GetHeroY());
            app.GetWorld().DebugSnapCameraToHero();
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "w4_nb_props_foliage") == 0) {
            app.StartInkEngineStage(44);
            app.GetWorld().DebugTeleportHero(5472.0f, 4968.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 12; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().Update(1.0f / 60.0f, false, true, false, false, false, true, 0.12f, true);
            for (int i = 0; i < 4; ++i) app.GetWorld().Update(1.0f / 60.0f, false, true, false, false);
        } else if (std::strcmp(screenName, "w4_nb_props_stele") == 0) {
            app.StartInkEngineStage(30);
            app.GetWorld().DebugTeleportHero(5038.0f, 5048.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "w4_ink_wipe") == 0) {
            app.StartInkEngineStage(44);
            app.GetWorld().DebugTeleportHero(4985.0f, 5048.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 16; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugKillHero();
            for (int i = 0; i < 2; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "w4_controls_modal") == 0) {
            Loc::SetLangCode("zh");
            app.SetScreen(AppScreen::InkHub);
            for (int i = 0; i < 6; ++i) app.Update(1.0f / 60.0f);
            app.SetControlsModalOpen(true);
        } else if (std::strcmp(screenName, "w4_controls_modal_en") == 0) {
            Loc::SetLangCode("en");
            app.SetUiSkin(1);
            app.SetScreen(AppScreen::MainMenu);
            for (int i = 0; i < 6; ++i) app.Update(1.0f / 60.0f);
            app.SetControlsModalOpen(true);
        } else if (std::strcmp(screenName, "w4_f5_dsp_sunken") == 0) {
            app.StartInkEngineStage(46);
            app.GetWorld().DebugTeleportHero(5020.0f, 5048.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 36; ++i) {
                app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
                WinPlatform::BeginFrame(0.05f, 0.08f, 0.12f);
                app.Draw();
                WinPlatform::EndFrame();
                const float simMs = 5.4f + 1.6f * std::sin((float)i * 0.30f);
                app.GetInkRenderLab().RecordFrameSample(simMs, WinPlatform::GetLastFrameStats());
            }
            app.SetTuningModalOpen(true, 0);
        } else if (std::strcmp(screenName, "w4_antiglare_bright") == 0) {
            app.StartInkEngineStage(18);
            app.GetWorld().DebugTeleportHero(5240.0f, 4988.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 16; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false, false, true, -0.22f, true);
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        }
        // Wave 5 material textures, 3 new backdrops, 6 final sprites, subtle death, compact Boss banner & 20-BG editor presets.
        if (std::strcmp(screenName, "w5_wood_mat_bamboo") == 0) {
            app.StartInkEngineStage(44);
            app.GetWorld().DebugTeleportHero(4985.0f, 5048.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "w5_metal_mat_forge") == 0) {
            app.StartInkEngineStage(45);
            app.GetWorld().DebugTeleportHero(5015.0f, 5048.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "w5_bg_ukiyoe_coast") == 0) {
            app.StartInkEngineStage(44);
            app.GetWorld().SetInkStageBgIdx(17);
            app.GetWorld().DebugTeleportHero(4985.0f, 5048.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "w5_bg_sumie_pagoda") == 0) {
            app.StartInkEngineStage(44);
            app.GetWorld().SetInkStageBgIdx(18);
            app.GetWorld().DebugTeleportHero(4985.0f, 5048.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "w5_bg_cel_sanctuary") == 0) {
            app.StartInkEngineStage(44);
            app.GetWorld().SetInkStageBgIdx(19);
            app.GetWorld().DebugTeleportHero(4985.0f, 5048.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "w5_boss_drake_banner") == 0) {
            app.StartInkEngineStage(23);
            for (int i = 0; i < 24; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugTeleportHero(app.GetWorld().GetInkBossX() - 125.0f, app.GetWorld().GetHeroY());
            app.GetWorld().DebugSnapCameraToHero();
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "w5_boss_galleon_banner") == 0) {
            app.StartInkEngineStage(26);
            for (int i = 0; i < 24; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugTeleportHero(app.GetWorld().GetInkBossX() - 130.0f, app.GetWorld().GetHeroY());
            app.GetWorld().DebugSnapCameraToHero();
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "w5_boss_archon") == 0) {
            app.StartInkEngineStage(9);
            for (int i = 0; i < 22; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugTeleportHero(app.GetWorld().GetInkBossX() - 110.0f, app.GetWorld().GetHeroY());
            app.GetWorld().DebugSnapCameraToHero();
            app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "w5_hero_poses") == 0) {
            app.StartInkEngineStage(44);
            app.GetWorld().DebugTeleportHero(4945.0f, 5048.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 12; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().Update(1.0f / 60.0f, false, true, false, false, true, false);
            for (int i = 0; i < 2; ++i) app.GetWorld().Update(1.0f / 60.0f, false, true, false, false);
        } else if (std::strcmp(screenName, "w5_subtle_death") == 0) {
            app.StartInkEngineStage(44);
            app.GetWorld().DebugTeleportHero(4985.0f, 5048.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 16; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            app.GetWorld().DebugKillHero();
            for (int i = 0; i < 6; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "w5_editor_20bgs") == 0) {
            app.SetScreen(AppScreen::InkLevelEditor);
            app.GetInkEditor().SetScene(10, 17, app.GetWorld());
            app.GetInkEditor().SetScenePickerOpen(true);
        } else if (std::strcmp(screenName, "w6_hero_air") == 0) {
            app.StartInkEngineStage(44);
            app.GetWorld().DebugTeleportHero(4985.0f, 5048.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 12; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
            for (int i = 0; i < 10; ++i) app.GetWorld().Update(1.0f / 60.0f, false, true, true, false);
        } else if (std::strcmp(screenName, "w6_cel_bright") == 0) {
            app.StartInkEngineStage(18);
            app.GetWorld().SetInkArtStyle(2);
            app.GetWorld().DebugTeleportHero(5240.0f, 4988.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
        } else if (std::strcmp(screenName, "w6_cel_bamboo") == 0) {
            app.StartInkEngineStage(44);
            app.GetWorld().SetInkArtStyle(2);
            app.GetWorld().DebugTeleportHero(4985.0f, 5048.0f);
            app.GetWorld().DebugSnapCameraToHero();
            for (int i = 0; i < 20; ++i) app.GetWorld().Update(1.0f / 60.0f, false, false, false, false);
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
