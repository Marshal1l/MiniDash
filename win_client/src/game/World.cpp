#include "game/WorldInternal.h"
using namespace WorldDetail;

bool World::Init(const std::string& assetsRoot) {
    m_assetsRoot = assetsRoot;
    m_atlases.SetAssetsRoot(assetsRoot);

    m_atlases.LoadAtlas("world");
    m_atlases.LoadAtlas("allcommon");
    m_atlases.LoadAtlas("common_blocks");
    m_atlases.LoadAtlas("industrial_world");
    m_atlases.LoadAtlas("doodle_world");
    m_atlases.LoadAtlas("clay_world");
    m_atlases.LoadAtlas("tutorial_world");
    m_atlases.LoadAtlas("bonus_worlds");
    m_atlases.LoadAtlas("level0sprites");
    m_atlases.LoadAtlas("character_lowres");
    m_atlases.LoadAtlas("character_demon");
    m_atlases.LoadAtlas("character_jario");
    m_atlases.LoadAtlas("slicker");
    m_atlases.LoadAtlas("character_star");
    m_atlases.LoadAtlas("character_stickman");
    m_atlases.LoadAtlas("character_zombie");
    m_atlases.LoadAtlas("secret_items");
    m_atlases.LoadAtlas("shop");
    m_atlases.LoadAtlas("missions");
    m_atlases.LoadAtlas("options");

    RefreshFontPresets();
    ApplyFontConfig("nunito", 1.0f, 1);
    m_audio.Init(assetsRoot);
    m_atlases.LoadStandalone("images/2x_hidgame_hero_b_boo.png");
    m_atlases.LoadStandalone("images/2x_hidgame_hero_b_boo_eye.png");
    m_atlases.LoadStandalone("images/2x_water_bubble.png");
    m_atlases.LoadStandalone("images/2x_bonus7_brick_part_1.png");
    m_atlases.LoadStandalone("images/2x_bonus7_brick_part_2.png");
    m_atlases.LoadStandalone("images/2x_bonus7_brick_part_3.png");
    m_atlases.LoadStandalone("images/2x_bonus7_rocket_fx_1.png");
    m_atlases.LoadStandalone("images/2x_bonus7_rocket_fx_2.png");
    if (const Texture* t = m_atlases.LoadStandalone("images/background_w2_960x640_03.jpg")) m_bgTex = *t;
    EnsureInkCyberTexturesLoaded();
    return true;
}

void World::EnsureInkCyberTexturesLoaded() {
    if (m_inkCyberBgsLoaded) return;
    static const char* kPaths[20] = {
        "backgrounds/ink_cyber_dawn.jpg",
        "backgrounds/ink_cyber_dusk.jpg",
        "backgrounds/ink_cyber_storm.jpg",
        "backgrounds/ink_cyber_bloodmoon.jpg",
        "backgrounds/ink_cyber_hub.jpg",
        "backgrounds/ink_cyber_facility.jpg",
        "backgrounds/ink_cyber_rooftop.jpg",
        "backgrounds/ink_bg_sky_palace.jpg",
        "backgrounds/ink_bg_sakura_day.jpg",
        "backgrounds/ink_bg_jade_crystal.jpg",
        "backgrounds/ink_bg_aurora_peak.jpg",
        "backgrounds/ink_bg_golden_citadel.jpg",
        "backgrounds/ink_bg_crystal_cavern.jpg",
        "backgrounds/ink_bg_bamboo_mist.jpg",
        "backgrounds/ink_bg_sunken_shrine.jpg",
        "backgrounds/ink_bg_volcanic_forge.jpg",
        "backgrounds/ink_bg_astral_observatory.jpg",
        "backgrounds/ink_bg_ink_ukiyoe_coast.jpg",
        "backgrounds/ink_bg_ink_sumie_pagoda.jpg",
        "backgrounds/ink_bg_ink_cel_sanctuary.jpg"
    };
    static const char* kSpritePaths[4] = {
        "backgrounds/ink_sprite_boss2.png",
        "backgrounds/ink_sprite_turret.png",
        "backgrounds/ink_vfx_portal.png",
        "backgrounds/ink_vfx_burst.png"
    };
    static const char* kEnhancedSpritePaths[6] = {
        "backgrounds/ink_vfx_slash_arc.png",
        "backgrounds/ink_vfx_light_halo.png",
        "backgrounds/ink_vfx_shockring.png",
        "backgrounds/ink_prop_lantern.png",
        "backgrounds/ink_prop_bell.png",
        "backgrounds/ink_prop_torii_exit.png"
    };
    static const char* kMaterialTexPaths[3] = {
        "backgrounds/ink_tex_stone_albedo.png",
        "backgrounds/ink_tex_caustics.png",
        "backgrounds/ink_tex_cloud_noise.png"
    };
    static const char* kExtraMaterialTexPaths[2] = {
        "backgrounds/ink_tex_wood_albedo.png",
        "backgrounds/ink_tex_metal_albedo.png"
    };
    static const char* kBossMechSpritePaths[9] = {
        "backgrounds/ink_boss_mask_sword.png",
        "backgrounds/ink_boss_mask_fan.png",
        "backgrounds/ink_boss_mask_dice.png",
        "backgrounds/ink_boss_mask_twins.png",
        "backgrounds/ink_boss_mask_mirror.png",
        "backgrounds/ink_prop_pogosaw.png",
        "backgrounds/ink_prop_splitprism.png",
        "backgrounds/ink_prop_boostring.png",
        "backgrounds/ink_hero_ronin.png"
    };
    static const char* kWave4SpritePaths[11] = {
        "backgrounds/ink_boss_mask_spider.png",
        "backgrounds/ink_boss_mask_shogun.png",
        "backgrounds/ink_boss_mask_opera.png",
        "backgrounds/ink_boss_mask_lotus.png",
        "backgrounds/ink_boss_mask_drum.png",
        "backgrounds/ink_prop_pearl.png",
        "backgrounds/ink_prop_stele.png",
        "backgrounds/ink_prop_checkpoint.png",
        "backgrounds/ink_prop_drone.png",
        "backgrounds/ink_prop_dashcrystal.png",
        "backgrounds/ink_vfx_leaf_cut.png"
    };
    static const char* kWave5SpritePaths[6] = {
        "backgrounds/ink_boss_mask_archon.png",
        "backgrounds/ink_boss_mask_drake.png",
        "backgrounds/ink_boss_mask_galleon.png",
        "backgrounds/ink_hero_dash.png",
        "backgrounds/ink_hero_air.png",
        "backgrounds/ink_hero_wall.png"
    };
    bool allOk = true;
    for (int i = 0; i < 20; ++i) {
        if (const Texture* t = m_atlases.LoadStandalone(kPaths[i])) {
            m_inkCyberBgs[i] = *t;
        } else if (i < 17) {
            allOk = false;
        }
    }
    for (int i = 0; i < 4; ++i) {
        if (const Texture* t = m_atlases.LoadStandalone(kSpritePaths[i])) {
            m_inkSprites[i] = *t;
        } else {
            allOk = false;
        }
    }
    for (int i = 0; i < 6; ++i) {
        if (const Texture* t = m_atlases.LoadStandalone(kEnhancedSpritePaths[i])) {
            m_inkEnhancedSprites[i] = *t;
        } else {
            allOk = false;
        }
    }
    for (int i = 0; i < 3; ++i) {
        if (const Texture* t = m_atlases.LoadStandalone(kMaterialTexPaths[i])) {
            m_inkMaterialTexs[i] = *t;
        } else {
            allOk = false;
        }
    }
    for (int i = 0; i < 2; ++i) {
        if (const Texture* t = m_atlases.LoadStandalone(kExtraMaterialTexPaths[i])) {
            m_inkExtraMaterialTexs[i] = *t;
        }
        // Graceful optional load: keep id=0 if absent without failing allOk
    }
    for (int i = 0; i < 9; ++i) {
        if (const Texture* t = m_atlases.LoadStandalone(kBossMechSpritePaths[i])) {
            m_inkBossMechSprites[i] = *t;
        } else {
            allOk = false;
        }
    }
    for (int i = 0; i < 11; ++i) {
        if (const Texture* t = m_atlases.LoadStandalone(kWave4SpritePaths[i])) {
            m_inkWave4Sprites[i] = *t;
        }
        // Graceful optional load: keep id=0 if absent without failing allOk
    }
    for (int i = 0; i < 6; ++i) {
        if (const Texture* t = m_atlases.LoadStandalone(kWave5SpritePaths[i])) {
            m_inkWave5Sprites[i] = *t;
        }
        // Graceful optional load: keep id=0 if absent without failing allOk
    }
    m_inkRenderer.SetCustomSprites(m_inkSprites[0].id, m_inkSprites[1].id,
                                   m_inkSprites[2].id, m_inkSprites[3].id);
    m_inkRenderer.SetEnhancedSprites(m_inkEnhancedSprites[0].id, m_inkEnhancedSprites[1].id,
                                     m_inkEnhancedSprites[2].id, m_inkEnhancedSprites[3].id,
                                     m_inkEnhancedSprites[4].id, m_inkEnhancedSprites[5].id);
    m_inkRenderer.SetBossAndMechSprites(m_inkBossMechSprites[0].id, m_inkBossMechSprites[1].id,
                                        m_inkBossMechSprites[2].id, m_inkBossMechSprites[3].id,
                                        m_inkBossMechSprites[4].id, m_inkBossMechSprites[5].id,
                                        m_inkBossMechSprites[6].id, m_inkBossMechSprites[7].id,
                                        m_inkBossMechSprites[8].id);
    m_inkRenderer.SetWave4Sprites(m_inkWave4Sprites[0].id, m_inkWave4Sprites[1].id,
                                  m_inkWave4Sprites[2].id, m_inkWave4Sprites[3].id,
                                  m_inkWave4Sprites[4].id, m_inkWave4Sprites[5].id,
                                  m_inkWave4Sprites[6].id, m_inkWave4Sprites[7].id,
                                  m_inkWave4Sprites[8].id, m_inkWave4Sprites[9].id,
                                  m_inkWave4Sprites[10].id);
    m_inkRenderer.SetWave5Sprites(m_inkWave5Sprites[0].id, m_inkWave5Sprites[1].id,
                                  m_inkWave5Sprites[2].id, m_inkWave5Sprites[3].id,
                                  m_inkWave5Sprites[4].id, m_inkWave5Sprites[5].id);
    WinPlatform::SetMaterialTextures(m_inkMaterialTexs[0].id, m_inkMaterialTexs[1].id,
                                     m_inkMaterialTexs[2].id);
    WinPlatform::SetExtraMaterialTextures(m_inkExtraMaterialTexs[0].id, m_inkExtraMaterialTexs[1].id);
    m_inkCyberBgsLoaded = allOk;
}

const Texture& World::GetInkCyberBg(int idx) const {
    static const Texture kEmpty{};
    if (idx < 0 || idx >= 20) return kEmpty;
    return m_inkCyberBgs[idx];
}

const Texture& World::GetInkSprite(int idx) const {
    static const Texture kEmpty{};
    if (idx < 0 || idx >= 4) return kEmpty;
    return m_inkSprites[idx];
}

const Texture& World::GetInkEnhancedSprite(int idx) const {
    static const Texture kEmpty{};
    if (idx < 0 || idx >= 6) return kEmpty;
    return m_inkEnhancedSprites[idx];
}

const Texture& World::GetInkMaterialTex(int idx) const {
    static const Texture kEmpty{};
    if (idx < 0 || idx >= 3) return kEmpty;
    return m_inkMaterialTexs[idx];
}

const Texture& World::GetInkExtraMaterialTex(int idx) const {
    static const Texture kEmpty{};
    if (idx < 0 || idx >= 2) return kEmpty;
    return m_inkExtraMaterialTexs[idx];
}

const Texture& World::GetInkBossMechSprite(int idx) const {
    static const Texture kEmpty{};
    if (idx < 0 || idx >= 9) return kEmpty;
    return m_inkBossMechSprites[idx];
}

const Texture& World::GetInkWave4Sprite(int idx) const {
    static const Texture kEmpty{};
    if (idx < 0 || idx >= 11) return kEmpty;
    return m_inkWave4Sprites[idx];
}

const Texture& World::GetInkWave5Sprite(int idx) const {
    static const Texture kEmpty{};
    if (idx < 0 || idx >= 6) return kEmpty;
    return m_inkWave5Sprites[idx];
}

void World::SpawnInkBurstFx(float x, float y, float size, const Color4& tint) {
    if (!m_ink.active) return;
    if (m_ink.bursts.size() >= 24) m_ink.bursts.erase(m_ink.bursts.begin());
    InkBurstFx fx;
    fx.x = x;
    fx.y = y;
    fx.size = size;
    fx.angleDeg = RandRange(0.0f, 360.0f);
    fx.maxLife = 0.24f;
    fx.life = fx.maxLife;
    fx.tint = tint;
    m_ink.bursts.push_back(fx);
}

void World::RefreshFontPresets() {
    auto resolveBundledFont = [&](const char* fileName) -> std::string {
        std::string cands[4] = {
            m_assetsRoot + "/fonts/" + fileName,
            WinPlatform::GetExeDir() + "/../assets/fonts/" + fileName,
            std::string("assets/fonts/") + fileName,
            std::string("win_client/assets/fonts/") + fileName
        };
        for (const auto& c : cands) {
            DWORD attr = GetFileAttributesA(c.c_str());
            if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
                return c;
            }
        }
        return "";
    };

    m_fontPresets.clear();
    m_fontPresets.push_back({ "nunito",      "NUNITO",         resolveBundledFont("Nunito-Bold.ttf"),        "",            false, false });
    m_fontPresets.push_back({ "outfit",      "OUTFIT",         resolveBundledFont("Outfit-Bold.ttf"),        "",            false, false });
    m_fontPresets.push_back({ "bahnschrift", "BAHNSCHRIFT",    "",                                           "Bahnschrift",        false, false });
    m_fontPresets.push_back({ "yahei",       "YAHEI / 微软雅黑", "",                                          "Microsoft YaHei UI", false, false });
    m_fontPresets.push_back({ "wenkai",      "WENKAI / 霞鹜文楷", resolveBundledFont("LXGWWenKaiLite-Medium.ttf"), "LXGW WenKai", false, false });
    m_fontPresets.push_back({ "fredoka",     "FREDOKA",        resolveBundledFont("Fredoka-SemiBold.ttf"),   "",            false, false });
    m_fontPresets.push_back({ "mono",        "JETBRAINS MONO", resolveBundledFont("JetBrainsMono-Bold.ttf"), "",            false, false });
    m_fontPresets.push_back({ "pixel",       "PIXEL ARCADE",   resolveBundledFont("Silkscreen-Regular.ttf"), "",            true,  false });
    m_fontPresets.push_back({ "classic",     "CLASSIC ORIG",   "",                                           "",            false, true  });

    // Discover user-dropped custom .ttf / .otf fonts in userdata/fonts/
    std::string customDir = WinPlatform::GetCustomFontsDir();
    std::string pattern = customDir + "\\*";
    WIN32_FIND_DATAA fd{};
    HANDLE h = FindFirstFileA(pattern.c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            std::string fname = fd.cFileName;
            std::string low = fname;
            for (char& ch : low) if (ch >= 'A' && ch <= 'Z') ch = (char)(ch + 32);
            bool isFont = (low.size() >= 4 && (low.compare(low.size() - 4, 4, ".ttf") == 0 ||
                                               low.compare(low.size() - 4, 4, ".otf") == 0));
            if (!isFont) continue;
            std::string stem = fname.substr(0, fname.size() - 4);
            std::string label = stem;
            for (char& ch : label) {
                if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
                else if (ch == '_' || ch == '-') ch = ' ';
            }
            if (label.size() > 16) label = label.substr(0, 16);
            m_fontPresets.push_back({ "custom:" + fname, label, customDir + "/" + fname, "", false, false });
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
}

void World::ApplyFontConfig(const std::string& presetId, float userScale, int effectMode) {
    if (m_fontPresets.empty()) RefreshFontPresets();
    m_font.SetUserScale(userScale);
    m_font.SetEffectMode(effectMode);

    const FontPresetOption* chosen = nullptr;
    for (const auto& p : m_fontPresets) {
        if (p.id == presetId) { chosen = &p; break; }
    }
    if (!chosen) chosen = &m_fontPresets[0];

    bool ok = false;
    if (chosen->isClassic) {
        ok = m_font.IsClassicLoaded() || m_font.Load(m_assetsRoot, "2x_font_map_help");
    } else if (!chosen->ttfPath.empty() || !chosen->systemFamily.empty()) {
        ok = m_font.MatchesTrueType(chosen->ttfPath, chosen->systemFamily, chosen->pixelCrisp) ||
             m_font.LoadTrueType(chosen->ttfPath, chosen->systemFamily, chosen->pixelCrisp);
    }
    if (!ok) {
        // Fallback chain: Nunito -> Classic bitmap
        if (presetId != "nunito" && !m_fontPresets[0].ttfPath.empty()) {
            ok = m_font.LoadTrueType(m_fontPresets[0].ttfPath, "", false);
        }
        if (!ok) m_font.Load(m_assetsRoot, "2x_font_map_help");
    }
}

bool World::ImportCustomFontFile(const std::string& srcPath, std::string& outPresetId) {
    std::vector<uint8_t> rgba;
    int w = 0, h = 0;
    std::vector<FontBakedGlyph> baked;
    if (!WinPlatform::RasterizeTrueTypeAtlas(srcPath, "", 20, 1, false, rgba, w, h, baked)) {
        return false;
    }
    std::string dir = WinPlatform::GetCustomFontsDir();
    WinPlatform::EnsureDirectoryTree(dir);
    size_t pos = srcPath.find_last_of("\\/");
    std::string fname = (pos == std::string::npos) ? srcPath : srcPath.substr(pos + 1);
    std::string dst = dir + "/" + fname;
    char srcFull[MAX_PATH * 2]{}, dstFull[MAX_PATH * 2]{};
    DWORD srcLen = GetFullPathNameA(srcPath.c_str(), MAX_PATH * 2, srcFull, nullptr);
    DWORD dstLen = GetFullPathNameA(dst.c_str(), MAX_PATH * 2, dstFull, nullptr);
    bool sameFile = (srcLen > 0 && srcLen < MAX_PATH * 2 &&
                     dstLen > 0 && dstLen < MAX_PATH * 2 &&
                     _stricmp(srcFull, dstFull) == 0);
    if (!sameFile && !CopyFileA(srcPath.c_str(), dst.c_str(), FALSE)) {
        return false;
    }
    RefreshFontPresets();
    outPresetId = "custom:" + fname;
    return true;
}

const char* World::GetCharacterName(int charId) {
    if (Loc::IsZh()) {
        static constexpr const char* kNamesZh[8] = {
            "迷你冲刺", "恶魔小子", "马里奥先生", "粘液小子",
            "超级巨星", "火柴人", "僵尸男孩", "可能小子"
        };
        if (charId >= 0 && charId < 8) return kNamesZh[charId];
        return kNamesZh[0];
    }
    return GetCharSpec(charId).name;
}

const char* World::GetCharacterAbilityDesc(int charId) {
    if (Loc::IsZh()) {
        static constexpr const char* kDescZh[8] = {
            "均衡全能型角色",
            "火焰冲刺 [X/SHIFT] + 1.1x 移速",
            "按住跳跃滑翔浮空 + 高跳",
            "冲天火箭突进 [X/SHIFT] + 零速贴墙",
            "半倍重力 + 空中极速下砸 [X]",
            "穿墙瞬移闪现 [X] + 1.4x 移速",
            "重型重力 + 跳跃翻转重力",
            "隐藏小游戏角色 (高重力跳跃)"
        };
        if (charId >= 0 && charId < 8) return kDescZh[charId];
        return kDescZh[0];
    }
    return GetCharSpec(charId).abilityDesc;
}

void World::SetCharacter(int charId) {
    if (charId < 0 || charId >= 8) charId = 0;
    m_selectedCharacter = charId;
    m_hero.characterId = charId;
    ApplyCharacterStats();
}

void World::SetTuning(const WorldTuning& t) {
    int prevSizeOverride = m_tuning.sizeOverride;
    int prevBgOv = m_tuning.bgOverride;
    int prevThemeOv = m_tuning.themeOverride;
    int prevWeatherOv = m_tuning.weatherOverride;
    m_tuning = t;
    m_tuning.gameSpeed = std::max(0.25f, std::min(2.00f, m_tuning.gameSpeed));
    m_tuning.runSpeedMul = std::max(0.50f, std::min(2.00f, m_tuning.runSpeedMul));
    m_tuning.jumpPowerMul = std::max(0.60f, std::min(1.80f, m_tuning.jumpPowerMul));
    m_tuning.gravityMul = std::max(0.25f, std::min(2.00f, m_tuning.gravityMul));
    m_tuning.airJumps = std::max(0, std::min(99, m_tuning.airJumps));
    m_tuning.sizeOverride = std::max(0, std::min(3, m_tuning.sizeOverride));
    m_tuning.bgOverride = std::max(-1, std::min(ThemeCatalog::kBgCount - 1, m_tuning.bgOverride));
    m_tuning.themeOverride = std::max(-1, std::min(ThemeCatalog::kThemeCount - 1, m_tuning.themeOverride));
    m_tuning.bgmOverride = std::max(-1, std::min(ThemeCatalog::kBgmCount - 1, m_tuning.bgmOverride));
    m_tuning.weatherOverride = std::max(-1, std::min(6, m_tuning.weatherOverride));

    if (m_tuning.HasGameplayModifiers()) {
        m_usedTuningModifiers = true;
    }
    if (m_tuning.noCooldown) {
        m_hero.specialCooldown = 0.0f;
    }
    if (!m_isMiniGame && !m_hero.dead) {
        if (m_tuning.sizeOverride == 1) {
            SetHeroSize(-1, true);
        } else if (m_tuning.sizeOverride == 2) {
            SetHeroSize(0, true);
        } else if (m_tuning.sizeOverride == 3) {
            SetHeroSize(1, true);
        } else if (prevSizeOverride == 1 || prevSizeOverride == 3) {
            SetHeroSize(0, true);
        }
    }
    if (m_hero.onGround || m_hero.onCeiling || m_tuning.airJumps >= 99) {
        m_hero.jumpsRemaining = GetMaxAirJumps();
    } else {
        m_hero.jumpsRemaining = std::min(m_hero.jumpsRemaining, GetMaxAirJumps());
    }
    if (m_timeSlowTimer <= 0.0f && std::fabs(m_tuning.gameSpeed - 1.0f) < 0.001f) {
        m_audio.SetMusicPitchScale(1.0f);
    }
    if (prevBgOv != m_tuning.bgOverride || prevThemeOv != m_tuning.themeOverride || prevWeatherOv != m_tuning.weatherOverride) {
        ApplyVisualOverrides();
    }
}

void World::ApplyVisualOverrides() {
    if (!m_isMiniGame) {
        const int effBgId = (m_tuning.bgOverride >= 0)
            ? ThemeCatalog::GetBgCatalogEntry(m_tuning.bgOverride).bgId
            : m_levelBgId;
        if (effBgId != m_bgId || !m_bgTex.id) {
            m_bgId = effBgId;
            if (const Texture* t = m_atlases.LoadStandalone(GetBackgroundFilename(effBgId))) {
                m_bgTex = *t;
            } else {
                m_bgTex = Texture{};
            }
        }
        if (m_tuning.bgOverride >= 0) {
            m_bgTint = (effBgId == 10) ? Color4{ 1.0f, 1.0f, 240.0f / 255.0f, 1.0f } : Color4{ 1.0f, 1.0f, 1.0f, 1.0f };
        } else {
            m_bgTint = m_levelBgTint;
        }
    }

    const int skinTheme = GetActiveSkinThemeIdx();
    for (auto& r : m_rects) {
        if (skinTheme >= 0) {
            r.ApplyThemeSkin(skinTheme, m_atlases);
        } else {
            r.ClearThemeSkin();
            if (m_isCustomLevel) {
                r.ApplyCustomBoxFitIfNeeded(m_atlases);
            }
        }
    }

    const int effTheme = GetEffectiveThemeIdx();
    const int effWeather = (m_tuning.weatherOverride >= 0)
        ? m_tuning.weatherOverride
        : ThemeCatalog::GetThemeSpec(effTheme).weatherMode;
    if (effWeather != m_lastEffectiveWeather) {
        m_lastEffectiveWeather = effWeather;
        m_weather.clear();
        m_weatherSpawnTimer = 0.02f;
        m_lightningCooldown = 2.2f;
        m_lightningFlash = 0.0f;
        m_lightningFlashTimer = 0.0f;
        m_thunderDelayTimer = 0.0f;
        m_lightningBolt.clear();
    }
}

int World::GetEffectiveWeatherMode() const {
    if (m_tuning.weatherOverride >= 0) return m_tuning.weatherOverride;
    if (m_ink.active) return (m_ink.mood == 2) ? 4 : 6;
    if (IsInkWashMode()) return 6;
    const int effTheme = GetEffectiveThemeIdx();
    return ThemeCatalog::GetThemeSpec(effTheme).weatherMode;
}

void World::TriggerLightning() {
    const float camZoom = GetEffectiveZoom();
    const float viewW = WinPlatform::GetBaseVirtualWidth() / camZoom;
    const float viewH = WinPlatform::GetBaseVirtualHeight() / camZoom;
    m_lightningCooldown = RandRange(4.8f, 9.2f);
    m_lightningFlashTimer = 0.26f;
    m_lightningFlash = 1.0f;
    m_thunderDelayTimer = 0.10f;
    m_lightningBolt.clear();
    float bx = m_camX + RandRange(viewW * 0.16f, viewW * 0.84f);
    float by = m_camY - 12.0f;
    const int segs = 7;
    const float segH = (viewH * 0.66f) / (float)segs;
    for (int s = 0; s < segs; ++s) {
        float nx = bx + RandRange(-22.0f, 22.0f);
        float ny = by + segH * RandRange(0.85f, 1.15f);
        m_lightningBolt.push_back({ bx, by, nx, ny });
        bx = nx;
        by = ny;
    }
}

void World::DebugTriggerLightning() {
    TriggerLightning();
}

int World::CountSkinnedRects() const {
    int n = 0;
    for (const auto& r : m_rects) {
        if (r.skinFitToBox && !r.skinSpriteOverride.empty()) n++;
    }
    return n;
}

std::string World::GetFirstSolidSkinSprite() const {
    for (const auto& r : m_rects) {
        if (r.kind == RectKind::Solid && r.mech == MechType::None && !r.isFreeSize &&
            r.skinFitToBox && !r.skinSpriteOverride.empty()) {
            return r.skinSpriteOverride;
        }
    }
    return "";
}

void World::ResetTuning() {
    WorldTuning def;
    SetTuning(def);
}

void World::DepenetrateHeroFromSolids(bool avoidHazards) {
    float heroW = m_hero.Width();
    float heroH = m_hero.Height();
    if (heroW <= 1.0f || heroH <= 1.0f || m_solidIndices.empty()) return;

    auto hitsAnyHazard = [&](float hx1, float hy1, float hx2, float hy2) {
        if (!avoidHazards) return false;
        for (size_t idx : m_triggerIndices) {
            const auto& hz = m_rects[idx];
            if (!hz.active || hz.kind != RectKind::Hazard) continue;
            if (hz.isCircularHazard) {
                if (CircleHitsBox(hz.centerX, hz.centerY, hz.hazardRadius, hx1 + 2.0f, hy1 + 2.0f, hx2 - 2.0f, hy2 - 2.0f)) {
                    return true;
                }
            } else if (hz.mech == MechType::Chainsaw) {
                if (CapsuleHitsBox(hz.rawX1, hz.rawY1, hz.rawX2, hz.rawY2, 20.0f, hx1 + 2.0f, hy1 + 2.0f, hx2 - 2.0f, hy2 - 2.0f)) {
                    return true;
                }
            } else if (HazardAabbHitsHero(hz, hx1, hy1, hx2, hy2)) {
                return true;
            }
        }
        return false;
    };

    for (int iter = 0; iter < 4; ++iter) {
        bool moved = false;
        for (size_t idx : m_solidIndices) {
            const auto& r = m_rects[idx];
            if (!r.active || !r.isSolid) continue;
            if (r.kind == RectKind::Hazard || r.kind == RectKind::Collectible ||
                r.kind == RectKind::SecretItem || r.kind == RectKind::ExitDoor || r.kind == RectKind::Portal) continue;
            if (Overlaps(m_hero.x1 + 0.5f, m_hero.y1 + 0.5f, m_hero.x2 - 0.5f, m_hero.y2 - 0.5f,
                         r.x1, r.y1, r.x2, r.y2)) {
                struct Cand { float nx1, ny1, dist; bool safe; };
                Cand cands[4] = {
                    { m_hero.x1, r.y2,        r.y2 - m_hero.y1, false },
                    { m_hero.x1, r.y1 - heroH, m_hero.y2 - r.y1, false },
                    { r.x2,      m_hero.y1,   r.x2 - m_hero.x1, false },
                    { r.x1 - heroW, m_hero.y1, m_hero.x2 - r.x1, false }
                };
                int bestIdx = -1;
                for (int k = 0; k < 4; ++k) {
                    cands[k].safe = !hitsAnyHazard(cands[k].nx1, cands[k].ny1, cands[k].nx1 + heroW, cands[k].ny1 + heroH);
                    if (bestIdx < 0) { bestIdx = k; continue; }
                    if (cands[k].safe != cands[bestIdx].safe) {
                        if (cands[k].safe) bestIdx = k;
                    } else if (cands[k].dist < cands[bestIdx].dist) {
                        bestIdx = k;
                    }
                }
                m_hero.x1 = cands[bestIdx].nx1;
                m_hero.y1 = cands[bestIdx].ny1;
                m_hero.x2 = m_hero.x1 + heroW;
                m_hero.y2 = m_hero.y1 + heroH;
                moved = true;
            }
        }
        if (!moved) break;
    }
}

void World::ApplyCharacterStats() {
    m_hero.characterId = m_selectedCharacter;
    const CharacterSpec& spec = GetCharSpec(m_selectedCharacter);
    float newW = 0.0f, newH = 0.0f;
    GetHeroDimsForSize(m_hero.sizeState, newW, newH);
    float cx = m_hero.CenterX();
    float bottomY = m_hero.y2;
    if (m_hero.Width() > 1.0f && m_hero.Height() > 1.0f) {
        m_hero.x1 = cx - newW * 0.5f;
        m_hero.x2 = m_hero.x1 + newW;
        m_hero.y2 = bottomY;
        m_hero.y1 = m_hero.y2 - newH;
        DepenetrateHeroFromSolids(false);
    }
    m_hero.specialMaxCooldown = spec.specialCooldown;
    m_hero.specialCooldown = 0.0f;
    m_hero.dashVx = 0.0f;
    m_hero.dashVy = 0.0f;
    m_hero.jarioFloatTimer = 0.0f;
    m_hero.teleporting = false;
    m_hero.gravityDir = 1.0f;
    m_hero.onCeiling = false;
    m_hero.onCeilingSubsteps = 0;
    m_hero.surfaceYDir = 1;
    m_standingRectIdx = -1;
    m_ceilingRectIdx = -1;
    m_wallRectIdx = -1;
    m_hero.heroAnimId = 0;
    m_hero.heroAnimFrame = 0.0f;
    m_heroPrevX1 = m_hero.x1;
    m_heroPrevY1 = m_hero.y1;
}

bool World::ActivateShield() {
    if (m_hero.hasShield || m_hero.dead || m_isMiniGame || m_levelComplete) return false;
    m_hero.hasShield = true;
    m_shieldPixX = m_hero.CenterX() - 14.0f;
    m_shieldPixY = m_hero.CenterY() - 16.0f;
    m_shieldPixFacingRight = m_hero.facingRight;
    SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 6, false);
    m_audio.PlaySoundEffect("character_appearance");
    return true;
}

bool World::ActivateTimeSlow() {
    if (m_timeSlowTimer > 0.5f || m_hero.dead || m_isMiniGame || m_levelComplete) return false;
    m_timeSlowTimer = 8.0f;
    m_timePixX = m_hero.CenterX() + 18.0f;
    m_timePixY = m_hero.CenterY() - 16.0f;
    m_timePixFacingRight = !m_hero.facingRight;
    TriggerShockwave(m_hero.CenterX(), m_hero.CenterY(), 0.65f, 0.44f, {0.25f, 0.78f, 1.0f, 1.0f});
    m_audio.PlaySoundEffect("teleport_in");
    return true;
}

void World::SetShaderVfxConfig(bool enabled, float bloom, int retroFilter, int darkLight, float distortion, float audioReactive) {
    m_vfxEnabled = enabled;
    m_vfxBloom = std::max(0.0f, std::min(1.5f, bloom));
    m_vfxRetro = std::max(0, std::min(8, retroFilter));
    m_vfxDarkLight = std::max(0, std::min(3, darkLight));
    m_vfxDistortion = std::max(0.0f, std::min(1.5f, distortion));
    m_vfxAudioReactive = std::max(0.0f, std::min(1.5f, audioReactive));
    if (!IsInkWashMode()) {
        m_inkMarks.clear();
        m_scarfInit = false;
    }
}

void World::SpawnInkJumpSplash(float x, float y, float dirX) {
    if (!IsInkWashMode()) return;
    constexpr size_t kMaxInkMarks = 160;
    auto pushMark = [&](const InkMark& im) {
        if (m_inkMarks.size() >= kMaxInkMarks) {
            m_inkMarks.erase(m_inkMarks.begin());
        }
        m_inkMarks.push_back(im);
    };
    // Expanding horizontal calligraphy flick at takeoff
    InkMark flick;
    flick.kind = 2;
    flick.x = x; flick.y = y - 1.0f;
    flick.w = 22.0f; flick.h = 3.2f;
    flick.angleDeg = dirX * -8.0f;
    flick.life = flick.maxLife = 0.42f;
    flick.growT = 0.10f;
    flick.color = { 0.09f, 0.09f, 0.08f, 0.82f };
    pushMark(flick);
    for (int i = 0; i < 7; ++i) {
        InkMark d;
        d.kind = 0;
        d.x = x + RandRange(-8.0f, 8.0f);
        d.y = y - RandRange(0.0f, 3.0f);
        d.vx = RandRange(-95.0f, 95.0f) + dirX * 35.0f;
        d.vy = RandRange(-135.0f, -40.0f);
        d.w = d.h = RandRange(2.4f, 5.2f);
        d.angleDeg = RandRange(0.0f, 180.0f);
        d.life = d.maxLife = RandRange(0.32f, 0.58f);
        d.growT = 0.06f;
        d.color = { 0.08f, 0.08f, 0.07f, 0.86f };
        pushMark(d);
    }
}

void World::SpawnInkLandBlot(float x, float y, bool isGiant) {
    if (!IsInkWashMode()) return;
    constexpr size_t kMaxInkMarks = 160;
    auto pushMark = [&](const InkMark& im) {
        if (m_inkMarks.size() >= kMaxInkMarks) {
            m_inkMarks.erase(m_inkMarks.begin());
        }
        m_inkMarks.push_back(im);
    };
    const float sc = isGiant ? 1.45f : 1.0f;
    // Central spreading sumi-ink blot (浓墨点)
    InkMark blot;
    blot.kind = 0;
    blot.x = x; blot.y = y - 0.5f;
    blot.w = 18.0f * sc; blot.h = 5.4f * sc;
    blot.life = blot.maxLife = 3.2f;
    blot.growT = 0.15f;
    blot.color = { 0.08f, 0.08f, 0.07f, 0.84f };
    pushMark(blot);
    for (int i = 0; i < 7; ++i) {
        float side = (i & 1) ? 1.0f : -1.0f;
        InkMark fleck;
        fleck.kind = 0;
        fleck.x = x + side * RandRange(3.0f, 12.0f * sc);
        fleck.y = y - RandRange(1.0f, 4.0f);
        fleck.vx = side * RandRange(45.0f, 145.0f * sc);
        fleck.vy = RandRange(-115.0f, -35.0f);
        fleck.w = fleck.h = RandRange(2.2f, 4.6f) * sc;
        fleck.angleDeg = RandRange(0.0f, 180.0f);
        fleck.life = fleck.maxLife = RandRange(0.45f, 1.05f);
        fleck.growT = 0.06f;
        fleck.color = { 0.09f, 0.09f, 0.08f, 0.88f };
        pushMark(fleck);
    }
}

void World::SpawnInkWallStreak(float x, float y, int wallNormal) {
    if (!IsInkWashMode()) return;
    constexpr size_t kMaxInkMarks = 160;
    auto pushMark = [&](const InkMark& im) {
        if (m_inkMarks.size() >= kMaxInkMarks) {
            m_inkMarks.erase(m_inkMarks.begin());
        }
        m_inkMarks.push_back(im);
    };
    // Ragged vertical dry-brush scrape (干墨擦痕) along wall face
    float faceX = x + (wallNormal > 0 ? 1.0f : -1.0f);
    InkMark s1;
    s1.kind = 1;
    s1.x = faceX; s1.y = y + RandRange(-2.0f, 2.0f);
    s1.w = 2.6f; s1.h = RandRange(12.0f, 20.0f);
    s1.angleDeg = RandRange(-3.0f, 3.0f);
    s1.life = s1.maxLife = 2.6f;
    s1.growT = 0.05f;
    s1.color = { 0.10f, 0.10f, 0.09f, 0.72f };
    pushMark(s1);
    InkMark s2 = s1;
    s2.x = faceX + (wallNormal > 0 ? -1.8f : 1.8f);
    s2.y = y + RandRange(2.0f, 7.0f);
    s2.w = 1.4f; s2.h = RandRange(6.0f, 11.0f);
    s2.color.a = 0.48f;
    pushMark(s2);
}

void World::SpawnInkDashBrush(float x, float y, float vx, float vy) {
    if (!IsInkWashMode()) return;
    constexpr size_t kMaxInkMarks = 160;
    auto pushMark = [&](const InkMark& im) {
        if (m_inkMarks.size() >= kMaxInkMarks) {
            m_inkMarks.erase(m_inkMarks.begin());
        }
        m_inkMarks.push_back(im);
    };
    float angDeg = std::atan2(vy, vx) * kRadToDeg;
    float nx = -std::sin(angDeg / kRadToDeg);
    float ny =  std::cos(angDeg / kRadToDeg);
    InkMark mainStroke;
    mainStroke.kind = 2;
    mainStroke.x = x; mainStroke.y = y;
    mainStroke.w = RandRange(24.0f, 34.0f);
    mainStroke.h = RandRange(4.8f, 6.8f);
    mainStroke.angleDeg = angDeg;
    mainStroke.life = mainStroke.maxLife = 0.60f;
    mainStroke.growT = 0.06f;
    mainStroke.color = { 0.07f, 0.07f, 0.07f, 0.82f };
    pushMark(mainStroke);
    for (int k = 0; k < 2; ++k) {
        float off = (k == 0 ? 1.0f : -1.0f) * RandRange(4.0f, 7.5f);
        InkMark bristle;
        bristle.kind = 2;
        bristle.x = x + nx * off; bristle.y = y + ny * off;
        bristle.w = RandRange(16.0f, 26.0f);
        bristle.h = RandRange(1.4f, 2.3f);
        bristle.angleDeg = angDeg + RandRange(-2.5f, 2.5f);
        bristle.life = bristle.maxLife = 0.48f;
        bristle.growT = 0.04f;
        bristle.color = { 0.12f, 0.12f, 0.11f, 0.56f };
        pushMark(bristle);
    }
}

void World::SpawnInkDeathBloom(float x, float y) {
    if (!IsInkWashMode()) return;
    constexpr size_t kMaxInkMarks = 160;
    auto pushMark = [&](const InkMark& im) {
        if (m_inkMarks.size() >= kMaxInkMarks) {
            m_inkMarks.erase(m_inkMarks.begin());
        }
        m_inkMarks.push_back(im);
    };
    // 8 overlapping blooming sumi-ink petals diffusing into Xuan paper (水墨晕开消散)
    for (int i = 0; i < 8; ++i) {
        float a = (float)i * (kPi * 2.0f / 8.0f) + RandRange(-0.25f, 0.25f);
        float dist = RandRange(2.0f, 14.0f);
        InkMark b;
        b.kind = 3;
        b.x = x + std::cos(a) * dist;
        b.y = y + std::sin(a) * dist;
        b.vx = std::cos(a) * RandRange(12.0f, 34.0f);
        b.vy = std::sin(a) * RandRange(12.0f, 34.0f);
        b.w = RandRange(14.0f, 24.0f);
        b.h = RandRange(12.0f, 22.0f);
        b.angleDeg = RandRange(0.0f, 180.0f);
        b.life = b.maxLife = 1.10f;
        b.growT = 1.10f;
        b.color = (i < 3) ? Color4{ 0.06f, 0.06f, 0.06f, 0.85f }
                          : Color4{ 0.16f, 0.18f, 0.17f, 0.62f };
        pushMark(b);
    }
    // 9 vivid Cinnabar vermilion droplets (朱砂血滴)
    for (int i = 0; i < 9; ++i) {
        float a = RandRange(0.0f, kPi * 2.0f);
        float spd = RandRange(85.0f, 220.0f);
        InkMark cd;
        cd.kind = 4;
        cd.x = x + RandRange(-5.0f, 5.0f);
        cd.y = y + RandRange(-5.0f, 5.0f);
        cd.vx = std::cos(a) * spd;
        cd.vy = std::sin(a) * spd - 65.0f;
        cd.w = cd.h = RandRange(3.2f, 6.2f);
        cd.angleDeg = RandRange(0.0f, 180.0f);
        cd.life = cd.maxLife = RandRange(0.45f, 0.88f);
        cd.growT = 0.08f;
        cd.color = { 0.88f, 0.16f, 0.11f, 0.94f };
        pushMark(cd);
    }
}

void World::UpdateHeroScarf(float dt) {
    if (!IsInkWashMode() || m_hero.dead || m_hero.inCannonRectIdx >= 0 || IsHeroHiddenInUfo()) {
        m_scarfInit = false;
        return;
    }
    float anchorX = m_hero.CenterX() + (m_hero.facingRight ? -4.0f : 4.0f);
    float anchorY = m_hero.CenterY() - 2.0f;
    if (!m_scarfInit || std::hypot(anchorX - m_scarfX[0], anchorY - m_scarfY[0]) > 120.0f) {
        for (int i = 0; i < 7; ++i) {
            m_scarfX[i] = anchorX + (float)i * (m_hero.facingRight ? -4.2f : 4.2f);
            m_scarfY[i] = anchorY + (float)i * 0.4f;
        }
        m_scarfInit = true;
        return;
    }
    m_scarfX[0] = anchorX;
    m_scarfY[0] = anchorY;
    float windX = (m_hero.facingRight ? -52.0f : 52.0f) - m_hero.vx * 0.16f;
    const float segLen = 4.5f;
    for (int i = 1; i < 7; ++i) {
        float waveY = std::sin(m_globalTime * 7.8f + (float)i * 0.95f) * 38.0f + 16.0f;
        m_scarfX[i] += windX * dt;
        m_scarfY[i] += waveY * dt;
        float dx = m_scarfX[i] - m_scarfX[i - 1];
        float dy = m_scarfY[i] - m_scarfY[i - 1];
        float d = std::hypot(dx, dy);
        if (d > 0.001f) {
            m_scarfX[i] = m_scarfX[i - 1] + (dx / d) * segLen;
            m_scarfY[i] = m_scarfY[i - 1] + (dy / d) * segLen;
        }
    }
}

void World::DrawHeroScarf(float drawCamX, float drawCamY) {
    if (!IsInkWashMode() || !m_scarfInit || m_hero.dead || m_hero.inCannonRectIdx >= 0 || IsHeroHiddenInUfo()) return;
    for (int i = 0; i < 6; ++i) {
        float x0 = m_scarfX[i] - drawCamX;
        float y0 = m_scarfY[i] - drawCamY;
        float x1 = m_scarfX[i + 1] - drawCamX;
        float y1 = m_scarfY[i + 1] - drawCamY;
        float dx = x1 - x0;
        float dy = y1 - y0;
        float len = std::hypot(dx, dy) + 1.2f;
        float ang = std::atan2(dy, dx) * kRadToDeg;
        float t = (float)i / 5.0f;
        float th = 5.0f * (1.0f - t) + 1.4f * t;
        Color4 c{ 0.96f - 0.08f * t, 0.14f + 0.03f * t, 0.10f, 0.98f - 0.10f * t };
        WinPlatform::DrawRotatedQuad((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, len, th, ang, c);
    }
}

void World::DebugSetAudioReactiveLevels(float bass, float mid, float high) {
    m_audioDebugOverride = true;
    m_audioDbgBass = std::max(0.0f, std::min(1.0f, bass));
    m_audioDbgMid = std::max(0.0f, std::min(1.0f, mid));
    m_audioDbgHigh = std::max(0.0f, std::min(1.0f, high));
    m_audioBassSmooth = m_audioDbgBass;
    m_audioMidSmooth = m_audioDbgMid;
    m_audioHighSmooth = m_audioDbgHigh;
}

void World::DebugClearAudioReactiveLevels() {
    m_audioDebugOverride = false;
}

void World::TriggerShockwave(float wx, float wy, float strength, float duration, const Color4& tint) {
    m_shockWorldX = wx;
    m_shockWorldY = wy;
    m_shockStrength = std::max(0.0f, std::min(1.0f, strength));
    m_shockMax = std::max(0.05f, duration);
    m_shockTimer = m_shockMax;
    m_shockTint = tint;
    if (m_waterSim.HasPools()) {
        m_waterSim.ApplyShockwave(wx, wy, 140.0f + 120.0f * m_shockStrength, 0.75f + 0.85f * m_shockStrength);
    }
}

void World::DebugTriggerShockwave(float strength) {
    TriggerShockwave(m_hero.CenterX(), m_hero.CenterY(), strength, 0.48f, {0.28f, 0.92f, 1.0f, 1.0f});
    m_shockTimer = m_shockMax * 0.68f; // Mid-expansion ring for crisp preview
}

void World::TriggerShake(float mag, float duration) {
    if (mag >= m_shakeMag || duration > m_shakeTimer) {
        m_shakeMag = std::max(m_shakeMag, mag);
        m_shakeTimer = std::max(m_shakeTimer, duration);
    }
}

void World::TriggerHitFlash(const Color4& col, float duration) {
    m_hitFlashColor = col;
    m_hitFlashMax = std::max(0.01f, duration);
    m_hitFlashTimer = duration;
}

void World::TriggerSquash(float sx, float sy) {
    if (!m_juiceEnabled) return;
    m_squashX = sx;
    m_squashY = sy;
}

std::string World::ResolveHeroSpriteName(int charId, int animId, int animFrame, bool onSurface, bool onWall,
                                         bool inBubble, bool mushJoy, float jarioFloat, float vy, int flyVar) const {
    if (m_isMiniGame || charId == 7) {
        return "2x_hidgame_hero_b_boo";
    }
    const CharacterSpec& cspec = GetCharSpec(charId);
    int fi = std::max(0, animFrame);
    if (inBubble) {
        return FormatSpriteFrame(cspec.bubblePrefix, cspec.bubbleFrames, fi, false);
    }
    if (onWall) {
        if (mushJoy && cspec.mushWallPrefix) {
            return FormatSpriteFrame(cspec.mushWallPrefix, cspec.mushWallFrames, fi, false);
        }
        if (animId == 8) {
            return FormatSpriteFrame(cspec.wallShlepokPrefix, cspec.wallShlepokFrames, fi, true);
        }
        return FormatSpriteFrame(cspec.wallPrefix, cspec.wallFrames, fi, false);
    }
    if (!onSurface) {
        if (charId == 2 && jarioFloat > 0.0f && vy >= 50.0f) {
            return FormatSpriteFrame("b_jario_fly_control_", 6, fi, false);
        }
        if (mushJoy && cspec.mushFlyPrefix) {
            return FormatSpriteFrame(cspec.mushFlyPrefix, cspec.mushFlyFrames, fi, false);
        }
        if (animId == 28 && cspec.goflyPrefix && cspec.goflyFrames > 0) {
            return FormatSpriteFrame(cspec.goflyPrefix, cspec.goflyFrames, fi, true);
        }
        if (charId == 0) {
            int f = (fi % 4) + 1;
            static const char* kFlyPrefixes[5] = {
                "hero_fly_", "hero_fly2_", "hero_fly3_", "hero_fly4_", "hero_fly5_"
            };
            int vi = std::max(0, std::min(4, flyVar));
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%s%02d", kFlyPrefixes[vi], f);
            return m_atlases.FindSprite(buf) ? std::string(buf) : FormatSpriteFrame("hero_fly_", 4, f - 1, false);
        }
        return FormatSpriteFrame(cspec.flyPrefix, cspec.flyFrames, fi, false);
    }
    if (charId == 0) {
        if (mushJoy && (animId >= 1 && animId <= 3)) return FormatSpriteFrame("hero_mushroom_", 4, fi, false);
        if (mushJoy && animId == 5) return FormatSpriteFrame("hero_shlepok_mushroom_", 8, fi, true);
        char buf[40];
        switch (animId) {
            case 1:  std::snprintf(buf, sizeof(buf), "hero_go_veryslow_%02d", (fi % 12) + 1); break;
            case 2:  std::snprintf(buf, sizeof(buf), "hero_go_normal_%02d", (fi % 7) + 1); break;
            case 3:  std::snprintf(buf, sizeof(buf), "hero_go_fast_%02d", (fi % 4) + 1); break;
            case 4:  std::snprintf(buf, sizeof(buf), "hero_wall_rest_%02d", (fi % 5) + 1); break;
            case 5:  std::snprintf(buf, sizeof(buf), "hero_shlepok_%02d", std::min(10, fi + 1)); break;
            case 10: std::snprintf(buf, sizeof(buf), "hero_salto_%02d", std::min(12, fi + 1)); break;
            case 11: std::snprintf(buf, sizeof(buf), "hero_stay_bigeyes_%02d", std::min(13, fi + 1)); break;
            case 12: std::snprintf(buf, sizeof(buf), "hero_stay_std_%02d", std::min(14, fi + 1)); break;
            default: std::snprintf(buf, sizeof(buf), "hero_breath_%02d", (fi % 8) + 1); break;
        }
        return buf;
    }
    if (mushJoy && (animId >= 1 && animId <= 3) && cspec.mushGoPrefix) {
        return FormatSpriteFrame(cspec.mushGoPrefix, cspec.mushGoFrames, fi, false);
    }
    if (animId >= 1 && animId <= 3) return FormatSpriteFrame(cspec.goPrefix, cspec.goFrames, fi, false);
    if (animId == 4) return FormatSpriteFrame(cspec.wallRestPrefix, cspec.wallRestFrames, fi, false);
    if (animId == 5) return FormatSpriteFrame(cspec.shlepokPrefix, cspec.shlepokFrames, fi, true);
    if (animId >= 10 && animId <= 12) return FormatSpriteFrame(cspec.funPrefix, cspec.funFrames, fi, true);
    return FormatSpriteFrame(cspec.breathPrefix, cspec.breathFrames, fi, false);
}

void World::SetCameraZoom(float zoom, bool instant) {
    m_cameraZoom = std::max(0.40f, std::min(1.26f, zoom));
    if (instant) {
        const float prevZ = m_prevEffectiveZoom;
        m_displayZoom = m_cameraZoom;
        const float newZ = GetEffectiveZoom();
        const float baseW = WinPlatform::GetBaseVirtualWidth();
        const float baseH = WinPlatform::GetBaseVirtualHeight();
        if (prevZ > 0.01f && std::fabs(newZ - prevZ) > 1e-4f) {
            m_camX += (baseW / prevZ - baseW / newZ) * 0.5f;
            m_camY += (baseH / prevZ - baseH / newZ) * 0.5f;
        }
        m_prevEffectiveZoom = newZ;
    }
}

bool World::IsHeroHiddenInUfo() const {
    if (m_hero.inUfoRectIdx < 0 || m_hero.inUfoRectIdx >= (int)m_rects.size()) return false;
    const GameRect& u = m_rects[(size_t)m_hero.inUfoRectIdx];
    return (u.ufoState == 1 && u.ufoAnimFrame >= 3.0f);
}

float World::GetActiveUfoDrift() const {
    if (m_hero.inUfoRectIdx < 0 || m_hero.inUfoRectIdx >= (int)m_rects.size()) return -1.0f;
    const GameRect& u = m_rects[(size_t)m_hero.inUfoRectIdx];
    return std::hypot(u.centerX - m_hero.CenterX(), u.centerY - m_hero.CenterY());
}

void World::SpawnHeroAfterimage(const Color4& tint, bool additive) {
    if (!m_juiceEnabled || m_hero.dead || m_hero.inCannonRectIdx >= 0 || m_hero.inUfoRectIdx >= 0) return;
    if (m_afterimages.size() >= 32) {
        m_afterimages.erase(m_afterimages.begin());
    }
    const CharacterSpec& cspec = GetCharSpec(m_selectedCharacter);
    const float sizeMul = GetHeroScaleMul(m_hero.sizeState);
    const bool onSurface = (m_hero.onGround || m_hero.onCeiling ||
                            m_hero.onGroundSubsteps > 0 || m_hero.onCeilingSubsteps > 0);
    const bool onWall = (!onSurface && m_hero.onWallSlideSubsteps > 0);
    const bool onCeil = (m_hero.onCeiling || (m_hero.onCeilingSubsteps > 0 && m_hero.surfaceYDir < 0) ||
                         (m_selectedCharacter == 6 && m_hero.gravityDir < 0.0f));
    Afterimage ai;
    ai.x = m_hero.CenterX();
    ai.y = m_hero.CenterY() - 2.0f;
    ai.maxLife = 0.22f;
    ai.life = 0.22f;
    ai.tint = tint;
    ai.additive = additive;
    if (m_isMiniGame || m_selectedCharacter == 7) {
        float sc = m_isMiniGame ? 0.34f : (0.40f * sizeMul);
        ai.sprite = "2x_hidgame_hero_b_boo";
        ai.sx = sc;
        ai.sy = (!m_isMiniGame && onCeil) ? -sc : sc;
        ai.angleDeg = m_miniGameAngle;
    } else {
        float sc = cspec.baseScale * sizeMul;
        ai.sprite = ResolveHeroSpriteName(m_selectedCharacter, m_hero.heroAnimId, (int)m_hero.heroAnimFrame,
                                          onSurface, onWall, m_hero.inBubbleRectIdx >= 0,
                                          m_hero.mushroomHappyTimer > 0.0f, m_hero.jarioFloatTimer,
                                          m_hero.vy, m_hero.heroFlyVariant);
        ai.sx = m_hero.facingRight ? sc : -sc;
        ai.sy = onCeil ? -sc : sc;
        if (!onSurface && !onWall && m_selectedCharacter != 6) {
            float spd = std::hypot(m_hero.vx + m_hero.dashVx, m_hero.vy + m_hero.dashVy);
            float airAng = (spd > 15.0f)
                ? ((std::atan2(m_hero.vy + m_hero.dashVy, m_hero.vx + m_hero.dashVx) + kPi * 0.5f) * kRadToDeg)
                : m_hero.lastAirAngleDeg;
            ai.angleDeg = airAng - m_hero.saltoSpinDir * m_hero.saltoRemaining * kRadToDeg;
        }
    }
    m_afterimages.push_back(std::move(ai));
}

namespace {
    struct GhostFileHeader {
        uint32_t magic;
        uint32_t version;
        int32_t levelId;
        float clearTime;
        uint32_t frameCount;
    };
    constexpr uint32_t kGhostMagic = 0x4847444Du; // "MDGH"

    std::string DefaultGhostPath(int levelIndex) {
        return WinPlatform::GetGhostsDir() + "/lvl_" + std::to_string(levelIndex) + ".gho";
    }
}

bool World::HasSavedGhostFile(int levelIndex) {
    std::string p = DefaultGhostPath(levelIndex);
    DWORD attr = GetFileAttributesA(p.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
}

bool World::SaveCurrentRunAsGhost(float clearTime, const std::string& customPath) const {
    if (m_currentRunGhost.size() < 2 || m_usedPracticeCheckpoint || clearTime <= 0.01f) return false;
    std::string path = customPath.empty() ? DefaultGhostPath(m_levelIndex) : customPath;
    size_t sep = path.find_last_of("\\/");
    if (sep != std::string::npos && sep > 0) {
        WinPlatform::EnsureDirectoryTree(path.substr(0, sep));
    }
    std::string tmpPath = path + ".tmp";
    FILE* f = std::fopen(tmpPath.c_str(), "wb");
    if (!f) return false;
    GhostFileHeader hdr{};
    hdr.magic = kGhostMagic;
    hdr.version = 1;
    hdr.levelId = m_levelIndex;
    hdr.clearTime = clearTime;
    hdr.frameCount = (uint32_t)m_currentRunGhost.size();
    bool ok = (std::fwrite(&hdr, sizeof(hdr), 1, f) == 1) &&
              (std::fwrite(m_currentRunGhost.data(), sizeof(GhostFrame), m_currentRunGhost.size(), f) == m_currentRunGhost.size());
    std::fflush(f);
    std::fclose(f);
    if (!ok || !MoveFileExA(tmpPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::remove(tmpPath.c_str());
        return false;
    }
    return true;
}

bool World::LoadPbGhost(int levelIndex, const std::string& customPath) {
    m_pbGhost.clear();
    m_pbGhostTime = 0.0f;
    std::string path = customPath.empty() ? DefaultGhostPath(levelIndex) : customPath;
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    GhostFileHeader hdr{};
    if (std::fread(&hdr, sizeof(hdr), 1, f) != 1 ||
        hdr.magic != kGhostMagic || hdr.version != 1 ||
        hdr.levelId != levelIndex ||
        hdr.frameCount < 2 || hdr.frameCount > 8000 ||
        !(hdr.clearTime > 0.01f && hdr.clearTime <= 9999.0f)) {
        std::fclose(f);
        return false;
    }
    m_pbGhost.resize(hdr.frameCount);
    if (std::fread(m_pbGhost.data(), sizeof(GhostFrame), hdr.frameCount, f) != hdr.frameCount) {
        m_pbGhost.clear();
        std::fclose(f);
        return false;
    }
    std::fclose(f);
    m_pbGhostTime = hdr.clearTime;
    return true;
}

void World::RecordGhostSample() {
    if (m_usedPracticeCheckpoint || m_usedTuningModifiers || m_hero.dead || m_currentRunGhost.size() >= 6000) return;
    const bool onSurface = (m_hero.onGround || m_hero.onCeiling ||
                            m_hero.onGroundSubsteps > 0 || m_hero.onCeilingSubsteps > 0);
    const bool onWall = (!onSurface && m_hero.onWallSlideSubsteps > 0);
    const bool onCeil = (m_hero.onCeiling || (m_hero.onCeilingSubsteps > 0 && m_hero.surfaceYDir < 0) ||
                         (m_selectedCharacter == 6 && m_hero.gravityDir < 0.0f));
    GhostFrame gf;
    gf.t = m_levelTime;
    gf.x = m_hero.CenterX();
    gf.y = m_hero.CenterY();
    if (m_isMiniGame || m_selectedCharacter == 7) {
        gf.angleDeg = m_miniGameAngle;
    } else if (!onSurface && !onWall && m_selectedCharacter != 6) {
        float spd = std::hypot(m_hero.vx + m_hero.dashVx, m_hero.vy + m_hero.dashVy);
        float airAng = (spd > 15.0f)
            ? ((std::atan2(m_hero.vy + m_hero.dashVy, m_hero.vx + m_hero.dashVx) + kPi * 0.5f) * kRadToDeg)
            : m_hero.lastAirAngleDeg;
        gf.angleDeg = airAng - m_hero.saltoSpinDir * m_hero.saltoRemaining * kRadToDeg;
    } else {
        gf.angleDeg = 0.0f;
    }
    gf.charId = (uint8_t)std::max(0, std::min(7, m_selectedCharacter));
    gf.animId = (uint8_t)std::max(0, std::min(255, m_hero.heroAnimId));
    gf.animFrame = (uint8_t)std::max(0, std::min(255, (int)m_hero.heroAnimFrame));
    gf.flags = (m_hero.facingRight ? 1u : 0u) |
               (m_hero.sizeState < 0 ? 2u : 0u) |
               (onCeil ? 4u : 0u) |
               (onWall ? 8u : 0u) |
               ((!onSurface && !onWall) ? 16u : 0u) |
               ((m_hero.inCannonRectIdx >= 0 || m_hero.inUfoRectIdx >= 0) ? 32u : 0u) |
               (m_hero.sizeState > 0 ? 64u : 0u);
    m_currentRunGhost.push_back(gf);
}

void World::DrawGhost(float drawCamX, float drawCamY) {
    if (!m_ghostEnabled || m_pbGhost.size() < 2) return;
    float t = m_levelTime;
    if (t > m_pbGhost.back().t + 0.6f) return;

    // Binary search for current playback segment
    size_t lo = 0, hi = m_pbGhost.size() - 1;
    while (lo + 1 < hi) {
        size_t mid = (lo + hi) / 2;
        if (m_pbGhost[mid].t <= t) lo = mid;
        else hi = mid;
    }
    const GhostFrame& a = m_pbGhost[lo];
    const GhostFrame& b = m_pbGhost[hi];
    if ((a.flags & 32u) != 0) return; // Hidden while loaded inside a friendly HeroCannon
    float segDt = b.t - a.t;
    float f = (segDt > 1e-4f) ? std::max(0.0f, std::min(1.0f, (t - a.t) / segDt)) : 0.0f;
    float gx = a.x + (b.x - a.x) * f - drawCamX;
    float gy = a.y + (b.y - a.y) * f - drawCamY;
    float dAng = b.angleDeg - a.angleDeg;
    while (dAng > 180.0f) dAng -= 360.0f;
    while (dAng < -180.0f) dAng += 360.0f;
    float gAng = a.angleDeg + dAng * f;

    bool facingR = (a.flags & 1u) != 0;
    bool isMini  = (a.flags & 2u) != 0;
    bool onCeil  = (a.flags & 4u) != 0;
    bool onWall  = (a.flags & 8u) != 0;
    bool inAir   = (a.flags & 16u) != 0;
    bool isGiant = (a.flags & 64u) != 0;
    int cid = std::min(7, (int)a.charId);
    const CharacterSpec& cspec = GetCharSpec(cid);
    float sizeMul = isMini ? kHeroMiniScaleMul : (isGiant ? kHeroGiantScaleMul : 1.0f);
    float sc = (m_isMiniGame ? 0.34f : ((cid == 7) ? 0.40f * sizeMul : cspec.baseScale * sizeMul));
    std::string spr = ResolveHeroSpriteName(cid, a.animId, a.animFrame, !inAir && !onWall, onWall, false, false, 0.0f, 0.0f, 0);

    float fade = (t > m_pbGhost.back().t) ? std::max(0.0f, 1.0f - (t - m_pbGhost.back().t) / 0.6f) : 1.0f;
    WinPlatform::SetAdditiveBlending(true);
    m_atlases.DrawSpriteCentered("2x_mushroom_fx", gx, gy, 0.36f * sizeMul, 0.36f * sizeMul,
                                 m_globalTime * 55.0f, {0.32f, 0.92f, 1.0f, 0.24f * fade});
    WinPlatform::SetAdditiveBlending(false);

    Color4 ghostCol{ 0.45f, 0.94f, 1.0f, 0.46f * fade };
    float sx = (m_isMiniGame || cid == 7) ? sc : (facingR ? sc : -sc);
    float sy = onCeil ? -sc : sc;
    m_atlases.DrawSpriteCentered(spr, gx, gy - 2.0f, sx, sy, gAng, ghostCol);
    if (m_isMiniGame || cid == 7) {
        float eyeDx = m_isMiniGame ? 0.0f : (facingR ? 1.5f : -1.5f) * sizeMul;
        m_atlases.DrawSpriteCentered("2x_hidgame_hero_b_boo_eye", gx + eyeDx, gy - 2.0f, sx, sy, gAng, ghostCol);
    }
    m_font.Render(gx - 8.0f, gy - 22.0f, "PB", 0.22f, {0.42f, 0.96f, 1.0f, 0.72f * fade});
}

bool World::PlaceCheckpoint() {
    if (m_isMiniGame || m_hero.dead || m_levelComplete ||
        m_hero.inCannonRectIdx >= 0 || m_hero.cannonFlightRectIdx >= 0 ||
        m_hero.inUfoRectIdx >= 0 || m_hero.inBubbleRectIdx >= 0 || m_hero.teleporting) {
        return false;
    }
    m_cpActive = true;
    m_usedPracticeCheckpoint = true;
    m_cpX = m_hero.x1;
    m_cpY = m_hero.y1;
    m_cpSizeState = m_hero.sizeState;
    m_cpGravDir = m_hero.gravityDir;
    m_cpFacingRight = m_hero.facingRight;
    m_cpSwitchActivated = m_switchActivated;
    m_cpYinYangPhase = m_ink.yinYangPhase;
    m_cpPhysTime = m_physTime;
    m_cpRectStates.resize(m_rects.size());
    for (size_t i = 0; i < m_rects.size(); ++i) {
        const GameRect& r = m_rects[i];
        RectCpState& st = m_cpRectStates[i];
        st.active = r.active;
        st.visible = r.visible;
        st.isSolid = r.isSolid;
        st.buttonPressed = r.buttonPressed;
        st.mechOn = r.mechOn;
        st.triggered = r.triggered;
        st.mechTimer = r.mechTimer;
        st.moveTimerX = r.moveTimerX;
        st.pauseTimerX = r.pauseTimerX;
        st.moveTimerY = r.moveTimerY;
        st.pauseTimerY = r.pauseTimerY;
        st.orbitTime = r.orbitTime;
        st.curMoveDirX = r.curMoveDirX;
        st.curMoveDirY = r.curMoveDirY;
        st.baseX1 = r.baseX1;
        st.baseY1 = r.baseY1;
        st.rawX1 = r.rawX1;
        st.rawY1 = r.rawY1;
        st.rawX2 = r.rawX2;
        st.rawY2 = r.rawY2;
        st.param1 = r.param1;
        st.crumbleTimer = r.crumbleTimer;
        st.respawnTimer = r.respawnTimer;
        st.vx = r.vx;
        st.vy = r.vy;
    }
    SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 8, false);
    m_audio.PlaySoundEffect("take_secret", 0.75f);
    return true;
}

void World::ClearCheckpoint() {
    m_cpActive = false;
    m_cpRectStates.clear();
    m_audio.PlaySoundEffect("mouseup", 0.65f);
}

void World::RebuildBuckets() {
    m_solidIndices.clear();
    m_dynamicSolidIndices.clear();
    m_staticSolidGrid.Clear();
    m_mechIndices.clear();
    m_triggerIndices.clear();
    m_waterSandIndices.clear();
    m_parentedIndices.clear();
    m_lightPropIndices.clear();

    std::vector<size_t> staticSolids;
    staticSolids.reserve(m_rects.size() / 2);
    float sMinX = 1e9f, sMinY = 1e9f, sMaxX = -1e9f, sMaxY = -1e9f;

    for (size_t i = 0; i < m_rects.size(); ++i) {
        const GameRect& r = m_rects[i];
        bool hasTrack = (r.moveDurationX > 0.01f || r.moveDurationY > 0.01f ||
                         (std::fabs(r.orbitSpeed) > 0.001f && std::fabs(r.orbitRadius) > 0.5f));
        if (r.typeId == 70 || r.typeId == 74 || r.typeId == 258 || r.typeId == 185) {
            m_lightPropIndices.push_back(i);
        }
        if (r.isSolid || r.origSolid || r.mech == MechType::ToggleBlock || InkMechCatalog::IsDynamicSolidTid(r.typeId)) {
            m_solidIndices.push_back(i);
            const bool isMovingOrDynamic = hasTrack || r.parentIdx >= 0 ||
                                           r.kind == RectKind::MovingPlatform ||
                                           r.kind == RectKind::CrumbleBlock ||
                                           r.typeId == InkTid::kPushBlock;
            if (isMovingOrDynamic) {
                m_dynamicSolidIndices.push_back(i);
            } else {
                staticSolids.push_back(i);
                sMinX = std::min(sMinX, r.x1); sMinY = std::min(sMinY, r.y1);
                sMaxX = std::max(sMaxX, r.x2); sMaxY = std::max(sMaxY, r.y2);
            }
        }
        if (r.parentIdx >= 0) {
            m_parentedIndices.push_back(i);
        }
        if (hasTrack || r.mech != MechType::None || r.kind == RectKind::CrumbleBlock ||
            r.kind == RectKind::Portal || r.typeId == 488 ||
            InkMechCatalog::IsInkEngineMechTid(r.typeId)) {
            m_mechIndices.push_back(i);
        }
        if (r.mech == MechType::Water || r.mech == MechType::Sand) {
            m_waterSandIndices.push_back(i);
        }
        if (r.isCircularHazard || r.mech == MechType::Chainsaw ||
            r.mech == MechType::ShrinkPortal || r.mech == MechType::GrowPortal ||
            r.mech == MechType::Balloon || r.mech == MechType::Bubble ||
            r.mech == MechType::ChasingEnemy || r.mech == MechType::Monster ||
            r.kind == RectKind::Hazard || r.kind == RectKind::BouncePad ||
            r.kind == RectKind::Portal || r.kind == RectKind::Collectible ||
            r.kind == RectKind::SecretItem || r.kind == RectKind::ExitDoor ||
            r.typeId == InkTid::kFlipPlatform) {
            m_triggerIndices.push_back(i);
        }
    }

    if (!staticSolids.empty() && sMaxX >= sMinX && sMaxY >= sMinY) {
        constexpr float kCell = SolidSpatialGrid::kCellSize;
        const int minCx = (int)std::floor(sMinX / kCell);
        const int minCy = (int)std::floor(sMinY / kCell);
        const int maxCx = (int)std::floor(sMaxX / kCell);
        const int maxCy = (int)std::floor(sMaxY / kCell);
        const int cols = maxCx - minCx + 1;
        const int rows = maxCy - minCy + 1;
        if (cols > 0 && rows > 0 && (size_t)cols * (size_t)rows <= 65536) {
            m_staticSolidGrid.minCx = minCx;
            m_staticSolidGrid.minCy = minCy;
            m_staticSolidGrid.cols = cols;
            m_staticSolidGrid.rows = rows;
            m_staticSolidGrid.cells.resize((size_t)cols * (size_t)rows);
            for (size_t idx : staticSolids) {
                const GameRect& r = m_rects[idx];
                int cx0 = std::max(0, (int)std::floor(r.x1 / kCell) - minCx);
                int cx1 = std::min(cols - 1, (int)std::floor(r.x2 / kCell) - minCx);
                int cy0 = std::max(0, (int)std::floor(r.y1 / kCell) - minCy);
                int cy1 = std::min(rows - 1, (int)std::floor(r.y2 / kCell) - minCy);
                for (int cy = cy0; cy <= cy1; ++cy) {
                    for (int cx = cx0; cx <= cx1; ++cx) {
                        m_staticSolidGrid.cells[(size_t)cy * (size_t)cols + (size_t)cx].push_back(idx);
                    }
                }
            }
        } else {
            // Extreme coordinates fallback: keep all solids in dynamic list
            m_dynamicSolidIndices.insert(m_dynamicSolidIndices.end(), staticSolids.begin(), staticSolids.end());
        }
    }
    m_solidQueryStamp.assign(m_rects.size(), 0);
    m_solidQueryTick = 0;
}

void World::QuerySolidsInBox(float x1, float y1, float x2, float y2, std::vector<size_t>& out) const {
    out.clear();
    if (m_staticSolidGrid.cells.empty()) {
        out = m_solidIndices;
        return;
    }
    if (++m_solidQueryTick == 0) {
        std::fill(m_solidQueryStamp.begin(), m_solidQueryStamp.end(), 0);
        m_solidQueryTick = 1;
    }
    const uint32_t tick = m_solidQueryTick;
    constexpr float kCell = SolidSpatialGrid::kCellSize;
    int cx0 = (int)std::floor(x1 / kCell) - m_staticSolidGrid.minCx;
    int cx1 = (int)std::floor(x2 / kCell) - m_staticSolidGrid.minCx;
    int cy0 = (int)std::floor(y1 / kCell) - m_staticSolidGrid.minCy;
    int cy1 = (int)std::floor(y2 / kCell) - m_staticSolidGrid.minCy;
    if (cx1 >= 0 && cx0 < m_staticSolidGrid.cols && cy1 >= 0 && cy0 < m_staticSolidGrid.rows) {
        cx0 = std::max(0, cx0); cx1 = std::min(m_staticSolidGrid.cols - 1, cx1);
        cy0 = std::max(0, cy0); cy1 = std::min(m_staticSolidGrid.rows - 1, cy1);
        for (int cy = cy0; cy <= cy1; ++cy) {
            const size_t rowBase = (size_t)cy * (size_t)m_staticSolidGrid.cols;
            for (int cx = cx0; cx <= cx1; ++cx) {
                for (size_t idx : m_staticSolidGrid.cells[rowBase + (size_t)cx]) {
                    if (m_solidQueryStamp[idx] != tick) {
                        m_solidQueryStamp[idx] = tick;
                        out.push_back(idx);
                    }
                }
            }
        }
    }
    for (size_t idx : m_dynamicSolidIndices) {
        if (m_solidQueryStamp[idx] != tick) {
            m_solidQueryStamp[idx] = tick;
            out.push_back(idx);
        }
    }
}

void World::Shutdown() {
    m_audio.Shutdown();
    m_font.Unload();
    m_atlases.Clear();
}

int World::ComputeEarnedStars() const {
    // Exact NDK AddLevelEndAnimation (0x0003cf8c..0x0003cfc4):
    // 4 = GOLD (Golden Gamepad, time <= t0), 3 = 3 stars (<= t1), 2 = 2 stars (<= t2), 1 = 1 star
    if (m_isMiniGame) return 4;
    if (m_levelTime <= m_starTimeGold) return 4;
    if (m_levelTime <= m_starTime3) return 3;
    if (m_levelTime <= m_starTime2) return 2;
    return 1;
}

int World::PopNewlyFoundSecret() {
    int idx = m_pendingSecretIdx;
    m_pendingSecretIdx = -1;
    return idx;
}

bool World::GetFirstSecretInfo(int& outIdx, std::string& outSprite, float& outX, float& outY) const {
    for (const auto& r : m_rects) {
        if (r.kind == RectKind::SecretItem) {
            outIdx = r.secretIndex;
            outSprite = r.spriteName;
            outX = r.CenterX();
            outY = r.CenterY();
            return true;
        }
    }
    return false;
}

int World::CountPortalsByType(int typeId) const {
    int cnt = 0;
    for (const auto& r : m_rects) {
        if (r.kind == RectKind::Portal && r.typeId == typeId) cnt++;
    }
    return cnt;
}

int World::CountByMech(MechType m) const {
    int cnt = 0;
    for (const auto& r : m_rects) {
        if (r.mech == m) cnt++;
    }
    return cnt;
}

int World::CountValidPortalPairs() const {
    int paired = 0;
    for (size_t i = 0; i < m_rects.size(); ++i) {
        const auto& r = m_rects[i];
        if (r.kind == RectKind::Portal && r.typeId == 654 &&
            r.portalPartnerIdx >= 0 && r.portalPartnerIdx < (int)m_rects.size() &&
            m_rects[(size_t)r.portalPartnerIdx].portalPartnerIdx == (int)i) {
            paired++;
        }
    }
    return paired / 2;
}

int World::CountSolidByType(int typeId) const {
    int cnt = 0;
    for (const auto& r : m_rects) {
        if (r.typeId == typeId && r.active && r.isSolid) cnt++;
    }
    return cnt;
}

bool World::HasExitDoor() const {
    if (m_isMiniGame) return true;
    for (const auto& r : m_rects) {
        if (r.kind == RectKind::ExitDoor && r.active) return true;
    }
    return false;
}

void World::GetBonus3ToggleStats(int& outTotal420, int& outAnim420, int& outSolid420, int& outSolid421) const {
    outTotal420 = 0;
    outAnim420 = 0;
    outSolid420 = 0;
    outSolid421 = 0;
    for (const auto& r : m_rects) {
        if (r.typeId == 420) {
            outTotal420++;
            if (r.rawAnimSpeed > 0.001f) outAnim420++;
            if (r.isSolid) outSolid420++;
        } else if (r.typeId == 421 && r.isSolid && r.spriteName == "2x_bonus4_block_30x30a") {
            outSolid421++;
        }
    }
}

bool World::GetFirstRectColorByType(int typeId, Color4& outCol) const {
    for (const auto& r : m_rects) {
        if (r.typeId == typeId) {
            outCol = r.rectColor;
            return true;
        }
    }
    return false;
}

bool World::AreRectsSortedByLayer() const {
    for (size_t i = 1; i < m_rects.size(); ++i) {
        if (m_rects[i].layer < m_rects[i - 1].layer) return false;
    }
    return true;
}

int World::CountActiveBreakBricks() const {
    int cnt = 0;
    for (const auto& r : m_rects) {
        if (r.mech == MechType::BreakBrick && r.active) cnt++;
    }
    return cnt;
}

int World::CountActiveInkEnemies() const {
    int cnt = 0;
    for (const auto& r : m_rects) {
        if (r.active && (r.typeId == 173 || r.mech == MechType::Monster || r.mech == MechType::ChasingEnemy)) {
            cnt++;
        }
    }
    return cnt;
}

int World::CountInkEnemiesByType(int tid) const {
    int cnt = 0;
    for (const auto& r : m_rects) {
        if (r.active && r.typeId == tid) cnt++;
    }
    return cnt;
}

int World::CountActiveByType(int typeId) const {
    return CountInkEnemiesByType(typeId);
}

size_t World::CountReflectedProjectiles() const {
    size_t cnt = 0;
    for (const auto& p : m_projectiles) {
        if (p.reflected) cnt++;
    }
    return cnt;
}


int World::CountByKind(RectKind k) const {
    int cnt = 0;
    for (const auto& r : m_rects) {
        if (r.active && r.kind == k) cnt++;
    }
    return cnt;
}

bool World::GetFirstRectCenterByType(int typeId, float& outX, float& outY) const {
    for (const auto& r : m_rects) {
        if (r.active && r.typeId == typeId) {
            outX = r.CenterX();
            outY = r.CenterY();
            return true;
        }
    }
    return false;
}

int World::CountHiddenAlphaZero() const {
    int cnt = 0;
    for (const auto& r : m_rects) {
        if (r.rectColor.a <= 0.002f) cnt++;
    }
    return cnt;
}

bool World::GetFirstMovingRollerState(float& outX, float& outY, int& outDirX, int& outDirY, float& outBaseX, float& outBaseY) const {
    for (const auto& r : m_rects) {
        if (r.parentIdx < 0 && r.mech == MechType::CrusherRoller &&
            (r.moveDurationX > 0.01f || r.moveDurationY > 0.01f)) {
            outX = r.rawX1;
            outY = r.rawY1;
            outDirX = r.curMoveDirX;
            outDirY = r.curMoveDirY;
            outBaseX = r.baseX1;
            outBaseY = r.baseY1;
            return true;
        }
    }
    return false;
}

bool World::GetRectCenterByUid(int uid, float& outX, float& outY) const {
    for (const auto& r : m_rects) {
        if (r.uid == uid) {
            outX = (r.x1 + r.x2) * 0.5f;
            outY = (r.y1 + r.y2) * 0.5f;
            return true;
        }
    }
    return false;
}

float World::GetMaxLinearTrackOutOfBounds() const {
    float maxOob = 0.0f;
    for (const auto& r : m_rects) {
        if (r.parentIdx >= 0) continue;
        if (r.moveDurationX > 0.01f && std::fabs(r.moveVelX) > 0.1f) {
            int dir = (r.moveDirX == 0) ? 1 : r.moveDirX;
            float endX = r.spawnRawX1 + (float)(r.resetOnLoopX ? dir : -dir) * r.moveVelX * r.moveDurationX;
            float lo = std::min(r.spawnRawX1, endX);
            float hi = std::max(r.spawnRawX1, endX);
            if (r.baseX1 < lo) maxOob = std::max(maxOob, lo - r.baseX1);
            if (r.baseX1 > hi) maxOob = std::max(maxOob, r.baseX1 - hi);
        }
        if (r.moveDurationY > 0.01f && std::fabs(r.moveVelY) > 0.1f) {
            int dir = (r.moveDirY == 0) ? 1 : r.moveDirY;
            float endY = r.spawnRawY1 + (float)(r.resetOnLoopY ? dir : -dir) * r.moveVelY * r.moveDurationY;
            float lo = std::min(r.spawnRawY1, endY);
            float hi = std::max(r.spawnRawY1, endY);
            if (r.baseY1 < lo) maxOob = std::max(maxOob, lo - r.baseY1);
            if (r.baseY1 > hi) maxOob = std::max(maxOob, r.baseY1 - hi);
        }
    }
    return maxOob;
}

void World::ApplyInitialTrackPositions() {
    auto snapRenderPrev = [](GameRect& r) {
        r.prevX1 = r.x1;
        r.prevY1 = r.y1;
        r.renderPrevX1 = r.x1;
        r.renderPrevY1 = r.y1;
        r.renderPrevRawX1 = r.rawX1;
        r.renderPrevRawY1 = r.rawY1;
        r.renderPrevRawX2 = r.rawX2;
        r.renderPrevRawY2 = r.rawY2;
        r.renderPrevAimAngle = r.curAimAngle;
        r.renderPrevMechTimer = r.mechTimer;
    };
    // 1. Place orbiting rects at exact t=0 orbit angle (0x00054518..0x000547b0)
    for (auto& r : m_rects) {
        if (r.parentIdx >= 0) continue;
        if (std::fabs(r.orbitSpeed) > 0.001f && std::fabs(r.orbitRadius) > 0.5f) {
            float ang = r.orbitPhase;
            r.SetRawPos1(r.baseX1 + std::sin(ang) * r.orbitRadius,
                         r.baseY1 + std::cos(ang) * r.orbitRadius);
        }
        snapRenderPrev(r);
    }
    // 2. Sync parent-attached children (4 passes for chains up to 3+ deep, e.g. World 3 lvl 107)
    for (int pass = 0; pass < 4; ++pass) {
        for (auto& r : m_rects) {
            if (r.parentIdx >= 0 && r.parentIdx < (int)m_rects.size()) {
                const GameRect& p = m_rects[(size_t)r.parentIdx];
                r.SetRawPos1(p.rawX1 + r.parentOffsetX, p.rawY1 + r.parentOffsetY);
                snapRenderPrev(r);
            }
        }
    }
}

bool World::LoadLevel(int levelIndex) {
    LevelFileData data;
    if (!LevelLoader::LoadLevel(m_assetsRoot, levelIndex, data) || data.rects.empty()) {
        return false;
    }
    return LoadLevelFromData(data, levelIndex, false);
}

bool World::LoadLevelFromData(const LevelFileData& data, int worldThemeLevelIndex, bool isCustomLevel) {
    if (!data.valid || data.rects.empty()) return false;

    m_levelIndex = worldThemeLevelIndex;
    m_isCustomLevel = isCustomLevel;
    m_isMiniGame = (!isCustomLevel && worldThemeLevelIndex == 20);
    m_miniGameMaxX = 0.0f;
    m_miniGameBannerY = -50.0f;
    m_miniGameVictoryBlend = 0.0f;
    m_miniGameVictory = false;
    m_miniGameAngle = 0.0f;
    WorldId worldId = GetWorldIdForLevel(worldThemeLevelIndex);

    int32_t bgId = 10;
    int32_t bgR = 0, bgG = 0, bgB = 0;
    int32_t spawnX = 5000;
    int32_t spawnY = 5000;
    std::memcpy(&bgId, data.footer + 36, sizeof(int32_t));
    m_bgId = (int)bgId;
    std::memcpy(&bgR, data.footer + 40, sizeof(int32_t));
    std::memcpy(&bgG, data.footer + 44, sizeof(int32_t));
    std::memcpy(&bgB, data.footer + 48, sizeof(int32_t));
    std::memcpy(&spawnX, data.footer + 56, sizeof(int32_t));
    std::memcpy(&spawnY, data.footer + 60, sizeof(int32_t));
    if (spawnX == 0) spawnX = 5000;
    if (spawnY == 0) spawnY = 5000;

    // Exact DrawBackgrounds (0x860e2..0x86166): if footer[10] (bgR) != 0, tint background by (bgR, bgG, bgB)!
    if (!m_isMiniGame && bgR != 0) {
        auto clampC = [](int32_t v) { return (float)std::max(0, std::min(255, (int)v)) / 255.0f; };
        m_bgTint = { clampC(bgR), clampC(bgG), clampC(bgB), 1.0f };
    } else {
        m_bgTint = { 1.0f, 1.0f, 1.0f, 1.0f };
    }
    m_levelBgId = (int)bgId;
    m_levelBgTint = m_bgTint;

    int32_t mdthMagic = 0, mdthThemeIdx = 0, mdthSkinMode = 0;
    std::memcpy(&mdthMagic, data.footer + 528, sizeof(int32_t));
    if (mdthMagic == 0x4D445448) {
        std::memcpy(&mdthThemeIdx, data.footer + 536, sizeof(int32_t));
        std::memcpy(&mdthSkinMode, data.footer + 524, sizeof(int32_t));
        m_levelBaseThemeIdx = ThemeCatalog::ClampThemeIndex((int)mdthThemeIdx);
        m_levelSkinEnabled = (isCustomLevel && mdthSkinMode != 0);
    } else {
        m_levelBaseThemeIdx = ThemeCatalog::GetThemeIndexForLevelId(worldThemeLevelIndex);
        m_levelSkinEnabled = false;
    }
    m_lastEffectiveWeather = -1;

    // Parse official 4-tier star time thresholds from footer[160..172]:
    // t0 = GOLD / Golden Gamepad (4), t1 = 3-STAR (3), t2 = 2-STAR (2), t3 = 1-STAR ref (1)
    float t0 = 0, t1 = 0, t2 = 0, t3 = 0;
    std::memcpy(&t0, data.footer + 160, sizeof(float));
    std::memcpy(&t1, data.footer + 164, sizeof(float));
    std::memcpy(&t2, data.footer + 168, sizeof(float));
    std::memcpy(&t3, data.footer + 172, sizeof(float));
    m_starTime3    = (t1 > 1.0f && t1 < 600.0f) ? t1 : ((t0 > 1.0f && t0 < 600.0f) ? t0 * 1.3f : 15.0f);
    m_starTimeGold = (t0 > 0.5f && t0 < m_starTime3) ? t0 : (m_starTime3 * 0.72f);
    m_starTime2    = (t2 > m_starTime3 && t2 < 600.0f) ? t2 : (m_starTime3 * 1.5f);
    m_starTime1    = (t3 > m_starTime2 && t3 < 600.0f) ? t3 : (m_starTime2 * 1.5f);

    if (m_isMiniGame) {
        if (const Texture* t = m_atlases.LoadStandalone("images/2x_hidgame_background_gradient.png")) {
            m_bgTex = *t;
        } else {
            m_bgTex = Texture{};
        }
        m_atlases.LoadStandalone("images/2x_hidgame_line.png");
        m_atlases.LoadStandalone("images/2x_hidgame_hero_b_boo.png");
        m_atlases.LoadStandalone("images/2x_hidgame_hero_b_boo_eye.png");
    } else if (const Texture* t = m_atlases.LoadStandalone(GetBackgroundFilename(bgId))) {
        m_bgTex = *t;
    } else {
        m_bgTex = Texture{};
    }

    m_rects.clear();
    m_rects.reserve(data.rects.size());
    m_particles.clear();
    m_projectiles.clear();
    m_lasers.clear();
    m_worldTop = (float)spawnY;
    m_worldBottom = (float)spawnY;
    m_rawSpawnX = (float)spawnX;
    m_rawSpawnY = (float)spawnY;
    m_totalCollectibles = 0;

    for (size_t i = 0; i < data.rects.size(); ++i) {
        GameRect r;
        r.InitFromRaw(data.rects[i], (int)worldId, m_atlases);
        if (r.y1 < m_worldTop) m_worldTop = r.y1;
        if (r.y2 > m_worldBottom) m_worldBottom = r.y2;
        if (r.kind == RectKind::Collectible) m_totalCollectibles++;
        m_rects.push_back(r);
    }
    ApplyVisualOverrides();

    // Exact portal pairing from ProcessCustom (0x582a0..0x582e6 & 0x5ae4e):
    // param1 >= 0 -> rawRects[i + 1], param1 < 0 -> rawRects[i - 1] BEFORE layer sorting!
    // Handles both 2-way pairs (19 levels) AND 1-way warp markers (lvl 127)!
    for (size_t i = 0; i < m_rects.size(); ++i) {
        if (m_rects[i].uid == 0) m_rects[i].uid = -100000 - (int)i;
    }
    for (size_t i = 0; i < m_rects.size(); ++i) {
        if (m_rects[i].kind == RectKind::Portal && m_rects[i].typeId == 654) {
            int partnerRaw = (m_rects[i].param1 >= 0.0f) ? ((int)i + 1) : ((int)i - 1);
            if (partnerRaw >= 0 && partnerRaw < (int)m_rects.size()) {
                m_rects[i].portalPartnerUid = m_rects[(size_t)partnerRaw].uid;
            }
        }
    }

    std::stable_sort(m_rects.begin(), m_rects.end(), [](const GameRect& a, const GameRect& b) {
        return a.layer < b.layer;
    });

    // Resolve parentUid -> parentIdx + offsets & portalPartnerUid -> portalPartnerIdx
    for (size_t i = 0; i < m_rects.size(); ++i) {
        if (m_rects[i].parentUid != 0) {
            for (size_t j = 0; j < m_rects.size(); ++j) {
                if (j != i && m_rects[j].uid == m_rects[i].parentUid) {
                    m_rects[i].parentIdx = (int)j;
                    m_rects[i].parentOffsetX = m_rects[i].spawnRawX1 - m_rects[j].spawnRawX1;
                    m_rects[i].parentOffsetY = m_rects[i].spawnRawY1 - m_rects[j].spawnRawY1;
                    break;
                }
            }
        }
        if (m_rects[i].portalPartnerUid != 0) {
            for (size_t j = 0; j < m_rects.size(); ++j) {
                if (j != i && m_rects[j].uid == m_rects[i].portalPartnerUid) {
                    m_rects[i].portalPartnerIdx = (int)j;
                    break;
                }
            }
        }
    }

    // Apply exact t=0 orbit & parent positions BEFORE spawn depenetration!
    ApplyInitialTrackPositions();
    if (m_isMiniGame) {
        ApplyMiniGameOverrides();
        m_miniGameBannerY = -50.0f;
        m_miniGameVictoryBlend = 0.0f;
        m_miniGameVictory = false;
        m_miniGameAngle = 0.0f;

        GameRect floorRect;
        floorRect.rawX1 = 4800.0f;
        floorRect.rawY1 = 5040.0f;
        floorRect.rawX2 = std::max(17000.0f, m_miniGameMaxX + 600.0f);
        floorRect.rawY2 = 5080.0f;
        floorRect.spawnRawX1 = floorRect.rawX1;
        floorRect.spawnRawY1 = floorRect.rawY1;
        floorRect.spawnRawX2 = floorRect.rawX2;
        floorRect.spawnRawY2 = floorRect.rawY2;
        floorRect.x1 = floorRect.rawX1;
        floorRect.y1 = floorRect.rawY1;
        floorRect.x2 = floorRect.rawX2;
        floorRect.y2 = floorRect.rawY2;
        floorRect.spawnX1 = floorRect.x1;
        floorRect.spawnY1 = floorRect.y1;
        floorRect.spawnX2 = floorRect.x2;
        floorRect.spawnY2 = floorRect.y2;
        floorRect.prevX1 = floorRect.x1;
        floorRect.prevY1 = floorRect.y1;
        floorRect.renderPrevX1 = floorRect.x1;
        floorRect.renderPrevY1 = floorRect.y1;
        floorRect.centerX = (floorRect.x1 + floorRect.x2) * 0.5f;
        floorRect.centerY = (floorRect.y1 + floorRect.y2) * 0.5f;
        floorRect.kind = RectKind::Solid;
        floorRect.isSolid = true;
        floorRect.origSolid = true;
        floorRect.active = true;
        floorRect.visible = false;
        floorRect.layer = m_rects.empty() ? 0 : m_rects.back().layer;
        m_rects.push_back(floorRect);
    }

    // Build fast category buckets so 360Hz physics skips static Decor rects
    RebuildBuckets();
    m_waterSim.RebuildFromRects(m_rects);

    // Exact RespawnCharacter (0x00057c08) + SetupSprites tid=199 (0x00050c1e):
    // top-left at (spawnX, spawnY); Char 0 = 13x23, MiniGame Possible Guy = 13x15
    const CharacterSpec& cspec = GetCharSpec(m_selectedCharacter);
    const float heroW = m_isMiniGame ? 13.0f : cspec.width;
    const float heroH = m_isMiniGame ? 15.0f : cspec.height;

    m_hero = GameRect{};
    m_hero.characterId = m_selectedCharacter;
    m_hero.specialMaxCooldown = cspec.specialCooldown;
    m_hero.x1 = m_rawSpawnX;
    m_hero.y1 = m_rawSpawnY;
    m_hero.x2 = m_hero.x1 + heroW;
    m_hero.y2 = m_hero.y1 + heroH;
    m_hero.isMini = false;
    m_hero.sizeState = 0;
    m_overlapSizePortalIdx = -1;
    m_sizePortalCooldown = 0.0f;
    m_hero.inBubbleRectIdx = -1;
    m_hero.inCannonRectIdx = -1;
    m_hero.cannonFlightRectIdx = -1;
    m_hero.inUfoRectIdx = -1;
    m_hero.iceSubsteps = 0;
    m_hero.heroAnimId = 0;
    m_hero.heroAnimFrame = 0.0f;
    m_hero.saltoRemaining = 0.0f;
    m_hero.gravityDir = 1.0f;

    // Safely depenetrate along minimum safe overlap axis if spawn slightly overlaps a static block
    DepenetrateHeroFromSolids(true);

    m_hero.spawnX1 = m_hero.x1;
    m_hero.spawnY1 = m_hero.y1;
    m_hero.spawnX2 = m_hero.x2;
    m_hero.spawnY2 = m_hero.y2;
    m_heroPrevX1 = m_hero.x1;
    m_heroPrevY1 = m_hero.y1;
    m_hero.kind = RectKind::PlayerSpawn;
    m_usedTuningModifiers = m_tuning.HasGameplayModifiers();
    if (!m_isMiniGame && m_tuning.sizeOverride == 1) {
        SetHeroSize(-1, true);
    } else if (!m_isMiniGame && m_tuning.sizeOverride == 2) {
        SetHeroSize(0, true);
    } else if (!m_isMiniGame && m_tuning.sizeOverride == 3) {
        SetHeroSize(1, true);
    }
    m_hero.jumpsRemaining = GetMaxAirJumps();

    m_displayZoom = m_cameraZoom;
    m_ink.zoomTarget = 0.0f;
    m_ink.zoomPulse = 0.0f;
    const float camZoom = GetEffectiveZoom();
    m_prevEffectiveZoom = camZoom;
    float viewW = WinPlatform::GetBaseVirtualWidth() / camZoom;
    float viewH = WinPlatform::GetBaseVirtualHeight() / camZoom;
    m_camX = m_hero.CenterX() - viewW * 0.5f;
    m_camY = m_hero.CenterY() - viewH * 0.5f;
    m_levelTime = 0.0f;
    m_physTime = 0.0f;
    m_deaths = 0;
    m_collected = 0;
    m_levelComplete = false;
    m_completeTimer = 0.0f;
    m_portalCooldown = 0.0f;
    m_runDustTimer = 0.0f;
    m_waterBubbleTimer = 0.4f;
    m_ufoSmokeTimer = 0.0f;
    m_physAccum = 0.0f;
    m_renderAlpha = 1.0f;
    m_queuedJumpPress = false;
    m_queuedSpecialPress = false;
    m_shakeTimer = 0.0f;
    m_shakeMag = 0.0f;
    m_camPunchX = 0.0f;
    m_camPunchY = 0.0f;
    m_camPunchVx = 0.0f;
    m_camPunchVy = 0.0f;
    m_camLookAheadX = 0.0f;
    m_camBossFocusX = 0.0f;
    m_camBossFocusY = 0.0f;
    m_camPeekX = 0.0f;
    m_camPeekY = 0.0f;
    m_inkWipeTimer = 0.0f;
    m_inkWipeRespawned = false;
    m_inkDeathFocusX = 0.0f;
    m_inkDeathFocusY = 0.0f;
    m_hitFlashTimer = 0.0f;
    m_ink.ClearStageCheckpoint();
    m_ink.ResetCombatState();
    m_audio.SetEnvironmentFilter(0.0f, 0.0f);
    m_prevEffectiveZoom = GetEffectiveZoom();
    m_shockTimer = 0.0f;
    m_slowMoBlend = 0.0f;
    m_timeSlowTimer = 0.0f;
    m_shieldConsumedFlag = false;
    m_shieldPixX = m_hero.CenterX() - 14.0f;
    m_shieldPixY = m_hero.CenterY() - 16.0f;
    m_timePixX = m_hero.CenterX() + 18.0f;
    m_timePixY = m_hero.CenterY() - 16.0f;
    m_runDustTimer = 0.0f;
    m_waterBubbleTimer = 0.4f;
    m_ufoSmokeTimer = 0.0f;
    m_deltaJumps = 0;
    m_deltaBalloons = 0;
    m_deltaPortals = 0;
    m_deltaFireDeaths = 0;
    m_deltaElectricDeaths = 0;
    m_weather.clear();
    m_weatherSpawnTimer = 0.0f;
    m_inkMarks.clear();
    m_inkWallTimer = 0.0f;
    m_inkRunTimer = 0.0f;
    m_scarfInit = false;
    m_birdSpawnTimer = 3.5f;
    m_lightningBolt.clear();
    m_lightningCooldown = 2.6f;
    m_lightningFlash = 0.0f;
    m_lightningFlashTimer = 0.0f;
    m_thunderDelayTimer = 0.0f;
    m_standingRectIdx = -1;
    m_ceilingRectIdx = -1;
    m_wallRectIdx = -1;
    m_switchActivated = false;
    m_prevInUfoBeam = false;
    m_pendingSecretIdx = -1;
    m_secretToastTimer = 0.0f;
    m_secretToastSprite.clear();
    m_cpActive = false;
    m_usedPracticeCheckpoint = false;
    m_cpFacingRight = true;
    m_cpSwitchActivated = false;
    m_cpYinYangPhase = 0;
    m_cpPhysTime = 0.0f;
    m_cpRectStates.clear();
    m_afterimages.clear();
    m_deathMarkers.clear();
    m_hitstopTimer = 0.0f;
    m_squashX = 1.0f;
    m_squashY = 1.0f;
    m_afterimageTimer = 0.0f;
    m_currentRunGhost.clear();
    m_pbGhost.clear();
    m_pbGhostTime = 0.0f;
    m_ghostSampleAccum = 0.0f;
    m_audio.SetMusicPitchScale(1.0f);
    if (!isCustomLevel) {
        LoadPbGhost(worldThemeLevelIndex);
    }
    if (m_ink.active) {
        m_inkRenderer.RebuildGeometry(m_rects);
        m_inkRenderer.ResetCutFoliage();
    }
    InitInkBossFromRects();
    RecordGhostSample();
    if (!m_isMiniGame && !m_ink.active) {
        SpawnAnimatedFx(m_hero.CenterX(), m_hero.CenterY(), "hero_APPEAR_dust_", 8, 28.0f, 0.50f, 0.30f);
        m_audio.PlaySoundEffect("character_appearance", 0.65f);
    }
    return true;
}

void World::SetInkStageMood(int mood) {
    m_ink.mood = std::max(0, std::min(13, mood));
    m_inkRenderer.SetMood(m_ink.mood);
}

void World::SetInkStageBgIdx(int idx) {
    m_ink.bgIdx = std::max(0, std::min(19, idx));
}

void World::SetInkEngineStage(bool enabled) {
    m_camPunchX = 0.0f;
    m_camPunchY = 0.0f;
    m_camPunchVx = 0.0f;
    m_camPunchVy = 0.0f;
    m_camLookAheadX = 0.0f;
    m_camBossFocusX = 0.0f;
    m_camBossFocusY = 0.0f;
    m_camPeekX = 0.0f;
    m_camPeekY = 0.0f;
    m_inkWipeTimer = 0.0f;
    m_inkWipeRespawned = false;
    m_inkDeathFocusX = 0.0f;
    m_inkDeathFocusY = 0.0f;
    m_audio.SetEnvironmentFilter(0.0f, 0.0f);
    if (enabled) {
        EnsureInkCyberTexturesLoaded();
        m_ink.active = true;
        m_ink.ResetCombatState();
        m_inkRenderer.SetMood(m_ink.mood);
        m_inkRenderer.RebuildGeometry(m_rects);
        m_weather.clear();
        m_weatherSpawnTimer = 0.0f;
        m_inkRunTimer = 0.0f;
        m_prevEffectiveZoom = GetEffectiveZoom();
    } else {
        m_ink.ResetAll();
        m_inkRenderer.Clear();
        m_prevEffectiveZoom = GetEffectiveZoom();
        ApplyVisualOverrides();
    }
}

bool World::GetFirstRectCenterByKind(RectKind k, float& outX, float& outY) const {
    for (const auto& r : m_rects) {
        if (r.active && r.kind == k) {
            outX = r.CenterX();
            outY = r.CenterY();
            return true;
        }
    }
    return false;
}

void World::ApplyMiniGameOverrides() {
    m_miniGameMaxX = 0.0f;
    for (auto& r : m_rects) {
        if (r.typeId == 0) {
            // Synthetic invisible floorRect appended in LoadLevel(20): keep invisible & excluded from victory X!
            r.visible = false;
            continue;
        }
        m_miniGameMaxX = std::max(m_miniGameMaxX, r.x2);
        if (r.typeId == 472) {
            r.spriteName = "2x_hidgame_block_40x40";
            r.kind = RectKind::Solid;
            r.isSolid = true;
            r.mech = MechType::None;
        } else if (r.typeId == 473) {
            r.spriteName = "2x_hidgame_block_120x120";
            r.kind = RectKind::Solid;
            r.isSolid = true;
            r.mech = MechType::None;
        } else if (r.typeId == 474) {
            r.spriteName = "2x_hidgame_block_160x40";
            r.kind = RectKind::Solid;
            r.isSolid = true;
            r.mech = MechType::None;
        } else if (r.typeId == 475) {
            r.spriteName = "2x_hidgame_block_400x40";
            r.kind = RectKind::Solid;
            r.isSolid = true;
            r.mech = MechType::None;
        } else if (r.typeId == 476) {
            r.spriteName = "2x_hidgame_spike_40x40";
            r.kind = RectKind::Hazard;
            r.mech = MechType::None;
        } else if (r.typeId == 477) {
            r.spriteName = "2x_hidgame_water_40x40";
            r.kind = RectKind::Hazard;
            r.mech = MechType::None;
        } else if (r.typeId == 478) {
            r.spriteName = "2x_hidgame_block_160x40";
            r.kind = RectKind::Solid;
            r.isSolid = true;
            r.mech = MechType::None;
        } else if (r.typeId == 58) {
            r.active = false;
        }
    }
}

void World::RestartLevel(bool clearStageCheckpoint) {
    if (clearStageCheckpoint) {
        m_ink.ClearStageCheckpoint();
    }
    const bool useStageCp = (!m_cpActive && m_ink.active && m_ink.stageCpActive);
    const float savedLevelTime = m_levelTime;
    for (auto& r : m_rects) {
        r.ResetMechanicState();
    }
    ApplyInitialTrackPositions();
    m_waterSim.RebuildFromRects(m_rects);
    if (m_cpActive && m_cpRectStates.size() == m_rects.size()) {
        for (size_t i = 0; i < m_rects.size(); ++i) {
            GameRect& r = m_rects[i];
            const RectCpState& st = m_cpRectStates[i];
            bool hasTrack = (r.moveDurationX > 0.01f || r.moveDurationY > 0.01f ||
                             (std::fabs(r.orbitSpeed) > 0.001f && std::fabs(r.orbitRadius) > 0.5f));
            if (r.mech == MechType::BreakBrick || r.mech == MechType::ToggleBlock ||
                r.mech == MechType::SwitchButton || r.kind == RectKind::CrumbleBlock ||
                r.mech == MechType::Monster || r.mech == MechType::ChasingEnemy ||
                r.typeId == 488 || r.typeId == 173 ||
                (InkMechCatalog::IsInkEngineMechTid(r.typeId) && !InkMechCatalog::IsRespawningInkTid(r.typeId)) ||
                hasTrack) {
                r.active = st.active;
                r.visible = st.visible;
                r.isSolid = st.isSolid;
                r.buttonPressed = st.buttonPressed;
                r.mechOn = st.mechOn;
                r.triggered = st.triggered;
                r.mechTimer = st.mechTimer;
                r.moveTimerX = st.moveTimerX;
                r.pauseTimerX = st.pauseTimerX;
                r.moveTimerY = st.moveTimerY;
                r.pauseTimerY = st.pauseTimerY;
                r.orbitTime = st.orbitTime;
                r.curMoveDirX = st.curMoveDirX;
                r.curMoveDirY = st.curMoveDirY;
                r.baseX1 = st.baseX1;
                r.baseY1 = st.baseY1;
                r.rawX1 = st.rawX1;
                r.rawY1 = st.rawY1;
                r.rawX2 = st.rawX2;
                r.rawY2 = st.rawY2;
                r.param1 = st.param1;
                r.crumbleTimer = st.crumbleTimer;
                r.respawnTimer = st.respawnTimer;
                r.vx = st.vx;
                r.vy = st.vy;
                r.UpdateCoordinates();
                r.prevX1 = r.x1;
                r.prevY1 = r.y1;
                r.renderPrevX1 = r.x1;
                r.renderPrevY1 = r.y1;
                r.renderPrevRawX1 = r.rawX1;
                r.renderPrevRawY1 = r.rawY1;
                r.renderPrevRawX2 = r.rawX2;
                r.renderPrevRawY2 = r.rawY2;
                r.renderPrevAimAngle = r.curAimAngle;
                r.renderPrevMechTimer = r.mechTimer;
            }
        }
        // Sync entities parented to moving/orbiting platforms so frame 0 has no 1-frame snap.
        for (int pass = 0; pass < 4; ++pass) {
            for (size_t idx : m_parentedIndices) {
                GameRect& r = m_rects[idx];
                if (r.parentIdx >= 0 && r.parentIdx < (int)m_rects.size()) {
                    const GameRect& p = m_rects[(size_t)r.parentIdx];
                    r.SetRawPos1(p.rawX1 + r.parentOffsetX, p.rawY1 + r.parentOffsetY);
                    r.baseX1 = r.rawX1;
                    r.baseY1 = r.rawY1;
                    r.prevX1 = r.x1;
                    r.prevY1 = r.y1;
                    r.renderPrevX1 = r.x1;
                    r.renderPrevY1 = r.y1;
                    r.renderPrevRawX1 = r.rawX1;
                    r.renderPrevRawY1 = r.rawY1;
                    r.renderPrevRawX2 = r.rawX2;
                    r.renderPrevRawY2 = r.rawY2;
                    r.renderPrevAimAngle = r.curAimAngle;
                    r.renderPrevMechTimer = r.mechTimer;
                }
            }
        }
    }
    if (m_isMiniGame) {
        ApplyMiniGameOverrides();
        m_miniGameBannerY = -50.0f;
        m_miniGameVictoryBlend = 0.0f;
        m_miniGameVictory = false;
        m_miniGameAngle = 0.0f;
    }

    const CharacterSpec& cspec = GetCharSpec(m_selectedCharacter);
    const int cpSz = (!m_isMiniGame && m_cpActive) ? m_cpSizeState : 0;
    float heroW = 0.0f, heroH = 0.0f;
    GetHeroDimsForSize(cpSz, heroW, heroH);
    m_hero.characterId = m_selectedCharacter;
    m_hero.sizeState = cpSz;
    m_hero.isMini = (cpSz < 0);
    m_overlapSizePortalIdx = -1;
    m_sizePortalCooldown = 0.0f;
    m_hero.x1 = m_cpActive ? m_cpX : (useStageCp ? m_ink.stageCpX : m_rawSpawnX);
    m_hero.y1 = m_cpActive ? m_cpY : (useStageCp ? m_ink.stageCpY : m_rawSpawnY);
    m_hero.x2 = m_hero.x1 + heroW;
    m_hero.y2 = m_hero.y1 + heroH;
    DepenetrateHeroFromSolids(!m_cpActive && !useStageCp);
    if (!m_cpActive && !useStageCp) {
        m_hero.spawnX1 = m_hero.x1;
        m_hero.spawnY1 = m_hero.y1;
        m_hero.spawnX2 = m_hero.x2;
        m_hero.spawnY2 = m_hero.y2;
    }
    m_usedPracticeCheckpoint = m_cpActive;
    m_heroPrevX1 = m_hero.x1;
    m_heroPrevY1 = m_hero.y1;
    m_queuedJumpPress = false;
    m_queuedSpecialPress = false;
    m_ink.queuedAttackPress = false;
    m_ink.queuedAttackAngle = 0.0f;
    m_ink.queuedAttackHasAngle = false;
    m_renderAlpha = 1.0f;
    m_hero.vx = 0.0f;
    m_hero.vy = 0.0f;
    m_hero.inputVx = 0.0f;
    m_hero.inputActive = false;
    m_hero.wallJumpVx = 0.0f;
    m_hero.dashVx = 0.0f;
    m_hero.dashVy = 0.0f;
    m_hero.specialCooldown = 0.0f;
    m_hero.specialMaxCooldown = cspec.specialCooldown;
    m_hero.jarioFloatTimer = 0.0f;
    m_hero.teleporting = false;
    m_hero.gravityDir = 1.0f;
    m_hero.hasShield = false;
    m_hero.invulnTimer = 0.0f;
    m_hero.footstepTimer = 0.0f;
    m_hero.mushroomHappyTimer = 0.0f;
    m_hero.dashTrailTimer = 0.0f;
    m_hero.deathKind = 0;
    m_hero.deathAnimFrame = 0.0f;
    m_hero.jumpHoldTimer = 0.0f;
    m_hero.forcedJumpTimer = 0.0f;
    m_hero.jumpBufferTimer = 0.0f;
    m_hero.didDoubleJump = false;
    m_hero.dead = false;
    m_hero.deadTimer = 0.0f;
    m_hero.onGround = false;
    m_hero.onGroundSubsteps = 0;
    m_hero.onCeiling = false;
    m_hero.onCeilingSubsteps = 0;
    m_hero.surfaceYDir = 1;
    m_hero.onWallLeft = false;
    m_hero.onWallRight = false;
    m_hero.onWallJumpSubsteps = 0;
    m_hero.onWallSlideSubsteps = 0;
    m_hero.coyoteSubsteps = 0;
    m_hero.surfaceJumpUsed = false;
    m_hero.lastWallNormal = 0;
    m_usedTuningModifiers = m_tuning.HasGameplayModifiers();
    if (!m_isMiniGame && m_tuning.sizeOverride == 1) {
        SetHeroSize(-1, true);
    } else if (!m_isMiniGame && m_tuning.sizeOverride == 2) {
        SetHeroSize(0, true);
    } else if (!m_isMiniGame && m_tuning.sizeOverride == 3) {
        SetHeroSize(1, true);
    }
    m_hero.jumpsRemaining = GetMaxAirJumps();
    m_hero.inWater = false;
    m_hero.waterSubsteps = 0;
    m_hero.inSand = false;
    m_hero.sandSubsteps = 0;
    if (m_cpActive) {
        m_hero.gravityDir = m_cpGravDir;
    }
    m_hero.inBubbleRectIdx = -1;
    m_hero.inCannonRectIdx = -1;
    m_hero.cannonFlightRectIdx = -1;
    m_hero.inUfoRectIdx = -1;
    m_hero.iceSubsteps = 0;
    m_hero.heroAnimId = 0;
    m_hero.heroAnimFrame = 0.0f;
    m_hero.heroFlyVariant = 0;
    m_hero.facingRight = m_cpActive ? m_cpFacingRight : true;
    m_hero.saltoRemaining = 0.0f;
    m_hero.saltoSpinDir = 1.0f;
    m_hero.lastAirAngleDeg = 0.0f;

    m_particles.clear();
    m_afterimages.clear();
    m_inkMarks.clear();
    m_inkWallTimer = 0.0f;
    m_inkRunTimer = 0.0f;
    m_scarfInit = false;
    m_projectiles.clear();
    m_lasers.clear();
    m_currentRunGhost.clear();
    m_ghostSampleAccum = 0.0f;
    m_hitstopTimer = 0.0f;
    m_squashX = 1.0f;
    m_squashY = 1.0f;
    m_afterimageTimer = 0.0f;
    m_portalCooldown = 0.0f;
    m_runDustTimer = 0.0f;
    m_waterBubbleTimer = 0.4f;
    m_ufoSmokeTimer = 0.0f;
    m_physAccum = 0.0f;
    m_physTime = m_cpActive ? m_cpPhysTime : 0.0f;
    m_timeSlowTimer = 0.0f;
    m_audio.SetMusicPitchScale(1.0f);
    m_shakeTimer = 0.0f;
    m_shakeMag = 0.0f;
    m_camPunchX = 0.0f;
    m_camPunchY = 0.0f;
    m_camPunchVx = 0.0f;
    m_camPunchVy = 0.0f;
    m_camLookAheadX = 0.0f;
    m_camBossFocusX = 0.0f;
    m_camBossFocusY = 0.0f;
    m_camPeekX = 0.0f;
    m_camPeekY = 0.0f;
    if (clearStageCheckpoint) {
        m_inkWipeTimer = 0.0f;
        m_inkWipeRespawned = false;
        m_inkDeathFocusX = 0.0f;
        m_inkDeathFocusY = 0.0f;
    } else {
        m_inkWipeRespawned = true;
        m_inkDeathFocusX = m_hero.CenterX();
        m_inkDeathFocusY = m_hero.CenterY();
    }
    m_hitFlashTimer = 0.0f;
    m_ink.ResetCombatState();
    if (m_cpActive && m_ink.active) {
        m_ink.yinYangPhase = m_cpYinYangPhase;
    }
    if (m_ink.active) {
        m_inkRenderer.ResetCutFoliage();
        InitInkBossFromRects();
    }
    m_prevEffectiveZoom = GetEffectiveZoom();
    m_shockTimer = 0.0f;
    m_slowMoBlend = 0.0f;
    m_standingRectIdx = -1;
    m_ceilingRectIdx = -1;
    m_wallRectIdx = -1;
    m_switchActivated = m_cpActive ? m_cpSwitchActivated : (useStageCp ? m_ink.stageCpSwitch : false);
    m_prevInUfoBeam = false;
    m_collected = 0;
    if (useStageCp) {
        for (auto& r : m_rects) {
            if (r.kind == RectKind::Collectible &&
                std::find(m_ink.stageCpCollectedUids.begin(), m_ink.stageCpCollectedUids.end(), r.uid) != m_ink.stageCpCollectedUids.end()) {
                r.collected = true;
                m_collected++;
            }
            if (r.typeId == InkTid::kCheckpoint &&
                std::find(m_ink.stageCpActivatedUids.begin(), m_ink.stageCpActivatedUids.end(), r.uid) != m_ink.stageCpActivatedUids.end()) {
                r.buttonPressed = true;
            }
        }
    }
    m_levelTime = useStageCp ? savedLevelTime : 0.0f;
    m_levelComplete = false;
    m_completeTimer = 0.0f;
    RecordGhostSample();

    if (!m_isMiniGame && m_deaths > 0) {
        SpawnAnimatedFx(m_hero.CenterX(), m_hero.CenterY(), "hero_APPEAR_dust_", 8, 28.0f, 0.50f, 0.30f);
        m_audio.PlaySoundEffect("character_appearance", 0.75f);
    }

    // If hero died far from spawn (e.g., high vertical climb or huge level), snap camera closer so hero is immediately visible
    m_displayZoom = m_cameraZoom;
    m_ink.zoomTarget = 0.0f;
    m_ink.zoomPulse = 0.0f;
    const float camZoom = GetEffectiveZoom();
    m_prevEffectiveZoom = camZoom;
    float viewW = WinPlatform::GetBaseVirtualWidth() / camZoom;
    float viewH = WinPlatform::GetBaseVirtualHeight() / camZoom;
    float targetCamX = m_hero.CenterX() - viewW * 0.5f;
    float targetCamY = m_hero.CenterY() - viewH * 0.5f;
    if (std::hypot(targetCamX - m_camX, targetCamY - m_camY) > 420.0f) {
        m_camX = targetCamX;
        m_camY = targetCamY;
    }
}

void World::SpawnBurst(float x, float y, int count, bool isBlood) {
    constexpr size_t kMaxParticles = 320;
    const CharacterSpec& cspec = GetCharSpec(m_selectedCharacter);
    // Exact Die() charId==7 (0x53dd8..0x53e80): Possible Guy shatters into 20 tumbling cube blocks!
    if (isBlood && (m_isMiniGame || m_selectedCharacter == 7)) {
        for (int i = 0; i < 20; ++i) {
            if (m_particles.size() >= kMaxParticles) break;
            Particle p;
            p.x = x + RandRange(-8.0f, 8.0f);
            p.y = y + RandRange(-8.0f, 8.0f);
            p.vx = RandRange(-200.0f, 200.0f);
            p.vy = RandRange(-500.0f, 180.0f);
            p.maxLife = RandRange(0.45f, 0.85f);
            p.life = p.maxLife;
            p.scale = RandRange(0.10f, 0.20f);
            p.angleDeg = RandRange(0.0f, 360.0f);
            p.angularVel = RandRange(-480.0f, 480.0f);
            p.sprite = "2x_hidgame_hero_b_boo";
            p.gravity = true;
            m_particles.push_back(p);
        }
        return;
    }
    for (int i = 0; i < count; ++i) {
        if (m_particles.size() >= kMaxParticles) break;
        Particle p;
        p.x = x + RandRange(-6.0f, 6.0f);
        p.y = y + RandRange(-6.0f, 6.0f);
        if (isBlood) {
            p.vx = RandRange(-220.0f, 220.0f);
            p.vy = RandRange(-280.0f, -40.0f);
            p.maxLife = RandRange(0.35f, 0.68f);
            p.scale = RandRange(0.35f, 0.55f);
            p.angleDeg = RandRange(0.0f, 360.0f);
            p.angularVel = RandRange(-380.0f, 380.0f);
            if (i < 3 && cspec.debrisPrefix) {
                p.sprite = FormatSpriteFrame(cspec.debrisPrefix, cspec.debrisFrames, i, false);
                p.scale = RandRange(0.42f, 0.56f);
            } else if (i < 6 && cspec.bloodDebrisPrefix) {
                p.sprite = std::string(cspec.bloodDebrisPrefix) + std::to_string((i % 3) + 1);
                p.scale = RandRange(0.40f, 0.54f);
            } else {
                p.sprite = FormatSpriteFrame(cspec.bloodPrefix, cspec.bloodFrames, std::rand(), false);
            }
            p.gravity = true;
        } else {
            p.vx = RandRange(-55.0f, 55.0f);
            p.vy = RandRange(-75.0f, -15.0f);
            p.maxLife = RandRange(0.22f, 0.40f);
            p.scale = RandRange(0.30f, 0.48f);
            int idx = (std::rand() % 9) + 1;
            p.sprite = "smoke_run_0" + std::to_string(idx);
            p.gravity = false;
        }
        p.life = p.maxLife;
        m_particles.push_back(p);
    }
}

void World::SpawnAnimatedFx(float x, float y, const char* prefix, int count, float fps, float scale, float life, bool additive) {
    constexpr size_t kMaxParticles = 320;
    if (!prefix || count <= 0 || m_particles.size() >= kMaxParticles) return;
    Particle p;
    p.x = x;
    p.y = y;
    p.animPrefix = prefix;
    p.animCount = count;
    p.animFps = fps;
    p.animFrame = 0.0f;
    p.sprite = FormatSpriteFrame(prefix, count, 0, true);
    p.scale = scale;
    p.maxLife = life;
    p.life = life;
    p.fadeOut = false;
    p.additive = additive;
    m_particles.push_back(p);
}

void World::SpawnBrickDebris(const GameRect& r) {
    constexpr size_t kMaxParticles = 320;
    for (int i = 0; i < 6; ++i) {
        if (m_particles.size() >= kMaxParticles) break;
        Particle p;
        p.x = r.CenterX() + RandRange(-10.0f, 10.0f);
        p.y = r.CenterY() + RandRange(-6.0f, 6.0f);
        p.vx = RandRange(-140.0f, 140.0f);
        p.vy = RandRange(-220.0f, -50.0f);
        p.angleDeg = RandRange(0.0f, 360.0f);
        p.angularVel = RandRange(-420.0f, 420.0f);
        p.scale = RandRange(0.38f, 0.52f);
        p.maxLife = RandRange(0.45f, 0.72f);
        p.life = p.maxLife;
        p.gravity = true;
        if (r.typeId == 440) {
            p.sprite = "2x_bonus2_brick_debris";
        } else if (r.typeId == 481) {
            p.sprite = "2x_bonus7_brick_part_" + std::to_string((i % 3) + 1);
        } else {
            p.sprite = "2x_brick_debris_0" + std::to_string((i % 3) + 1);
        }
        m_particles.push_back(p);
    }
}

void World::KillHero(const char* sfxName, int deathKind) {
    if (m_hero.dead) return;

    if (m_tuning.invincible) {
        if (deathKind != 4) {
            if (m_hero.invulnTimer <= 0.0f) {
                m_hero.invulnTimer = 0.20f;
                SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 4, false);
            }
            return;
        }
        // Pitfall rescue bounce when Invincible is enabled
        if (m_hero.y1 > m_worldBottom + 120.0f) {
            m_hero.y1 = m_worldBottom + 90.0f;
            m_hero.y2 = m_hero.y1 + m_hero.Height();
            m_hero.vy = -560.0f;
            m_hero.jumpHoldTimer = 0.16f;
            m_hero.onGround = false;
            m_hero.onCeiling = false;
            m_hero.inCannonRectIdx = -1;
            m_hero.cannonFlightRectIdx = -1;
            m_hero.jumpsRemaining = std::max(1, GetMaxAirJumps());
            SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 8, false);
            m_audio.PlaySoundEffect("jump3");
        } else {
            m_hero.y1 = m_worldTop - 750.0f;
            m_hero.y2 = m_hero.y1 + m_hero.Height();
            m_hero.vy = 120.0f;
        }
        m_heroPrevY1 = m_hero.y1;
        return;
    }

    // Exact gameRect::Die (0x53f32): Shield & post-shield invuln / Stickman blink / Ink Dash i-frames protect against non-pitfall hits!
    if (deathKind != 4) {
        if (m_hero.invulnTimer > 0.0f || m_hero.teleporting || IsInkDashInvuln()) {
            return;
        }
        if (m_hero.hasShield) {
            m_hero.hasShield = false;
            m_hero.invulnTimer = 2.0f;
            m_shieldConsumedFlag = true;
            m_hero.vy = std::min(m_hero.vy, -180.0f);
            SpawnAnimatedFx(m_hero.CenterX(), m_hero.CenterY(), "smoke_small_", 10, 28.0f, 0.55f, 0.36f);
            SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 8, false);
            TriggerShake(5.0f, 0.22f);
            TriggerHitFlash({0.28f, 0.88f, 1.0f, 0.30f}, 0.14f);
            TriggerShockwave(m_hero.CenterX(), m_hero.CenterY(), 1.0f, 0.48f, {0.28f, 0.92f, 1.0f, 1.0f});
            if (m_juiceEnabled && m_hitstopEnabled) m_hitstopTimer = 0.030f;
            m_audio.PlaySoundEffect("shield_disappear");
            return;
        }
    }

    if (m_juiceEnabled && m_hitstopEnabled) m_hitstopTimer = 0.026f;
    if (m_deathMarkers.size() >= 12) {
        m_deathMarkers.erase(m_deathMarkers.begin());
    }
    m_deathMarkers.push_back({ m_hero.CenterX(), m_hero.CenterY(), deathKind });

    if (m_hero.inBubbleRectIdx >= 0 && m_hero.inBubbleRectIdx < (int)m_rects.size()) {
        auto& b = m_rects[(size_t)m_hero.inBubbleRectIdx];
        b.active = false;
        b.visible = false;
        b.respawnTimer = 3.0f;
    }
    if (m_hero.inUfoRectIdx >= 0 && m_hero.inUfoRectIdx < (int)m_rects.size()) {
        auto& u = m_rects[(size_t)m_hero.inUfoRectIdx];
        u.ufoState = 2;
        u.ufoAnimFrame = 0.0f;
    }
    m_hero.inBubbleRectIdx = -1;
    m_hero.inCannonRectIdx = -1;
    m_hero.cannonFlightRectIdx = -1;
    m_hero.inUfoRectIdx = -1;
    m_hero.iceSubsteps = 0;
    m_hero.isMini = false;
    m_hero.sizeState = 0;
    m_overlapSizePortalIdx = -1;
    m_sizePortalCooldown = 0.0f;
    m_hero.deathKind = deathKind;
    m_hero.deathAnimFrame = 0.0f;
    m_hero.dead = true;
    if (m_ink.active) {
        m_hero.deadTimer = 0.11f;
        m_inkWipeDuration = 0.22f;
        m_inkWipeTimer = m_inkWipeDuration;
        m_inkWipeRespawned = false;
        m_inkDeathFocusX = m_hero.CenterX();
        m_inkDeathFocusY = m_hero.CenterY();
    } else {
        m_hero.deadTimer = (deathKind == 2 || deathKind == 3) ? 0.50f : 0.44f;
    }
    if (deathKind == 1) {
        if (IsInkWashMode()) {
            SpawnInkDeathBloom(m_hero.CenterX(), m_hero.CenterY());
            TriggerShake(4.5f, 0.22f);
            TriggerHitFlash({0.78f, 0.16f, 0.12f, 0.22f}, 0.14f);
            TriggerShockwave(m_hero.CenterX(), m_hero.CenterY(), 0.72f, 0.44f, {0.84f, 0.18f, 0.12f, 1.0f});
        } else {
            SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 14, true);
            TriggerShake(4.5f, 0.20f);
            TriggerHitFlash({1.0f, 0.14f, 0.10f, 0.26f}, 0.12f);
            TriggerShockwave(m_hero.CenterX(), m_hero.CenterY(), 0.78f, 0.40f, {1.0f, 0.36f, 0.18f, 1.0f});
        }
    } else if (deathKind == 2 || deathKind == 3) {
        if (IsInkWashMode()) {
            SpawnInkDeathBloom(m_hero.CenterX(), m_hero.CenterY());
        } else {
            SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), 6, false);
        }
        TriggerShake(5.5f, 0.25f);
        if (deathKind == 2) {
            TriggerHitFlash(IsInkWashMode() ? Color4{0.24f, 0.42f, 0.48f, 0.22f} : Color4{0.42f, 0.85f, 1.0f, 0.30f}, 0.14f);
            TriggerShockwave(m_hero.CenterX(), m_hero.CenterY(), 0.82f, 0.42f, {0.40f, 0.88f, 1.0f, 1.0f});
        } else {
            TriggerHitFlash(IsInkWashMode() ? Color4{0.84f, 0.20f, 0.12f, 0.22f} : Color4{1.0f, 0.42f, 0.12f, 0.28f}, 0.14f);
            TriggerShockwave(m_hero.CenterX(), m_hero.CenterY(), 0.82f, 0.42f, {1.0f, 0.46f, 0.16f, 1.0f});
        }
    } else {
        if (IsInkWashMode()) SpawnInkDeathBloom(m_hero.CenterX(), m_hero.CenterY());
        TriggerShake(3.0f, 0.15f);
        TriggerHitFlash({0.85f, 0.15f, 0.15f, 0.20f}, 0.10f);
        TriggerShockwave(m_hero.CenterX(), m_hero.CenterY(), 0.60f, 0.36f, {1.0f, 0.30f, 0.22f, 1.0f});
    }
    const float deathVx = m_hero.vx;
    const float deathVy = m_hero.vy;
    m_hero.vx = 0.0f;
    m_hero.vy = 0.0f;
    m_hero.inputVx = 0.0f;
    m_hero.inputActive = false;
    m_hero.wallJumpVx = 0.0f;
    m_hero.dashVx = 0.0f;
    m_hero.dashVy = 0.0f;
    m_hero.teleporting = false;
    m_hero.jumpHoldTimer = 0.0f;
    m_hero.forcedJumpTimer = 0.0f;
    m_hero.onCeiling = false;
    m_hero.onCeilingSubsteps = 0;
    m_hero.onGroundSubsteps = 0;
    m_hero.onWallJumpSubsteps = 0;
    m_hero.onWallSlideSubsteps = 0;
    m_hero.coyoteSubsteps = 0;
    m_hero.saltoRemaining = 0.0f;
    m_hero.surfaceYDir = 1;
    m_hero.gravityDir = 1.0f;
    m_standingRectIdx = -1;
    m_ceilingRectIdx = -1;
    m_wallRectIdx = -1;
    m_ink.ResetCombatState();
    m_deaths++;
    if (deathKind == 2) m_deltaElectricDeaths++;
    else if (deathKind == 3) m_deltaFireDeaths++;

    if (m_ink.active) {
        m_audio.PlaySoundEffect("ink_death", 0.85f);
        m_audio.PlaySoundEffect("ink_wipe_respawn", 0.72f);
        const float dLen = std::hypot(deathVx, deathVy);
        const float pDirX = (dLen > 25.0f) ? (-deathVx / dLen) : (m_hero.facingRight ? -1.0f : 1.0f);
        const float pDirY = (dLen > 25.0f) ? (-deathVy / dLen) : -0.35f;
        TriggerDirectionalPunch(pDirX, pDirY, 5.5f);
        WinPlatform::SetGamepadRumble(0.75f, 0.45f, 0.20f);
    } else if (sfxName && std::strcmp(sfxName, "death1") == 0) {
        // Exact gameRect::Die (0x53f48..0x53f6e): Char 0 mixes death1..3 & death_light1..3; others use death_light1..3
        if (m_selectedCharacter == 0 && (std::rand() & 1)) {
            m_audio.PlaySoundVariant(kDeathSfx, 3);
        } else {
            m_audio.PlaySoundVariant(kDeathLightSfx, 3);
        }
    } else if (sfxName && std::strcmp(sfxName, "character_fall1") == 0) {
        m_audio.PlaySoundVariant(kFallSfx, 5);
    } else if (sfxName && std::strcmp(sfxName, "teeth_monster") == 0) {
        m_audio.PlaySoundVariant(kMonsterSfx, 3);
    } else {
        m_audio.PlaySoundEffect(sfxName ? sfxName : "death_light1");
    }
}

void World::GetHeroDimsForSize(int sizeState, float& outW, float& outH) const {
    if (m_isMiniGame) {
        outW = 13.0f;
        outH = 15.0f;
        return;
    }
    const CharacterSpec& cspec = GetCharSpec(m_selectedCharacter);
    if (sizeState < 0) {
        outW = cspec.miniWidth;
        outH = cspec.miniHeight;
    } else if (sizeState > 0) {
        outW = std::round(cspec.width * kHeroGiantScaleMul);
        outH = std::round(cspec.height * kHeroGiantScaleMul);
    } else {
        outW = cspec.width;
        outH = cspec.height;
    }
}

void World::SetHeroSize(int newSizeState, bool silent) {
    newSizeState = std::max(-1, std::min(1, newSizeState));
    if (m_hero.sizeState == newSizeState) return;
    int oldSize = m_hero.sizeState;
    float cx = m_hero.CenterX();
    float bottomY = m_hero.y2;
    float topY = m_hero.y1;
    bool onCeil = m_hero.onCeiling || (m_hero.gravityDir < 0.0f);
    m_hero.sizeState = newSizeState;
    m_hero.isMini = (newSizeState < 0);
    float newW = 0.0f, newH = 0.0f;
    GetHeroDimsForSize(newSizeState, newW, newH);
    m_hero.x1 = cx - newW * 0.5f;
    m_hero.x2 = m_hero.x1 + newW;
    if (onCeil) {
        m_hero.y1 = topY;
        m_hero.y2 = m_hero.y1 + newH;
    } else {
        m_hero.y2 = bottomY;
        m_hero.y1 = m_hero.y2 - newH;
    }

    // Safely depenetrate when growing larger near ceilings/floors/walls
    if (newSizeState > oldSize) {
        for (int iter = 0; iter < 4; ++iter) {
            bool moved = false;
            for (size_t idx : m_solidIndices) {
                const auto& r = m_rects[idx];
                if (!r.active || !r.isSolid) continue;
                if (Overlaps(m_hero.x1 + 0.5f, m_hero.y1 + 0.5f, m_hero.x2 - 0.5f, m_hero.y2 - 0.5f,
                             r.x1, r.y1, r.x2, r.y2)) {
                    float dUp    = m_hero.y2 - r.y1;
                    float dDown  = r.y2 - m_hero.y1;
                    float dLeft  = m_hero.x2 - r.x1;
                    float dRight = r.x2 - m_hero.x1;
                    float minD = std::min(std::min(dUp, dDown), std::min(dLeft, dRight));
                    if (minD == dUp)        { m_hero.y2 = r.y1; m_hero.y1 = m_hero.y2 - newH; }
                    else if (minD == dDown) { m_hero.y1 = r.y2; m_hero.y2 = m_hero.y1 + newH; }
                    else if (minD == dLeft) { m_hero.x2 = r.x1; m_hero.x1 = m_hero.x2 - newW; }
                    else                    { m_hero.x1 = r.x2; m_hero.x2 = m_hero.x1 + newW; }
                    moved = true;
                }
            }
            if (!moved) break;
        }
    }

    m_heroPrevX1 = m_hero.x1;
    m_heroPrevY1 = m_hero.y1;
    if (!silent) {
        SpawnBurst(m_hero.CenterX(), m_hero.CenterY(), (newSizeState > oldSize) ? 12 : 8, false);
        m_audio.PlaySoundEffect((newSizeState > oldSize) ? "max" : "min");
        if (newSizeState > 0) {
            TriggerSquash(1.22f, 1.22f);
            if (m_juiceEnabled) TriggerShake(2.2f, 0.10f);
        }
    }
}

void World::SetHeroMini(bool mini, bool silent) {
    SetHeroSize(mini ? -1 : 0, silent);
}

void World::DebugTriggerBalloonBounce() {
    m_hero.vy = kJumpVel * m_tuning.jumpPowerMul;
    m_hero.jumpHoldTimer = kJumpHoldDuration;
    m_hero.forcedJumpTimer = kJumpHoldDuration;
    m_hero.onGround = false;
    m_hero.onGroundSubsteps = 0;
    m_hero.onCeiling = false;
    m_hero.onCeilingSubsteps = 0;
    m_hero.surfaceJumpUsed = true;
    m_hero.coyoteSubsteps = 0;
    m_hero.didDoubleJump = false;
    m_hero.saltoRemaining = 0.0f;
    m_hero.jumpsRemaining = GetMaxAirJumps();
    m_hero.heroAnimId = 28;
    m_hero.heroAnimFrame = 0.0f;
}

void World::DebugTeleportHero(float cx, float cy) {
    float hw = m_hero.Width();
    float hh = m_hero.Height();
    m_hero.x1 = cx - hw * 0.5f;
    m_hero.y1 = cy - hh * 0.5f;
    m_hero.x2 = m_hero.x1 + hw;
    m_hero.y2 = m_hero.y1 + hh;
    m_heroPrevX1 = m_hero.x1;
    m_heroPrevY1 = m_hero.y1;
    const float deathVx = m_hero.vx;
    const float deathVy = m_hero.vy;
    m_hero.vx = 0.0f;
    m_hero.vy = 0.0f;
    m_hero.inputVx = 0.0f;
    m_hero.wallJumpVx = 0.0f;
    m_hero.dashVx = 0.0f;
    m_hero.dashVy = 0.0f;
    m_hero.inBubbleRectIdx = -1;
    m_hero.inCannonRectIdx = -1;
    m_hero.cannonFlightRectIdx = -1;
    m_hero.inUfoRectIdx = -1;
}

void World::DebugSnapCameraToHero() {
    const float camZoom = GetEffectiveZoom();
    m_prevEffectiveZoom = camZoom;
    const float viewW = WinPlatform::GetBaseVirtualWidth() / camZoom;
    const float viewH = WinPlatform::GetBaseVirtualHeight() / camZoom;
    m_camX = m_hero.CenterX() - viewW * 0.5f;
    m_camY = m_hero.CenterY() - viewH * 0.5f;
}

