#pragma once
#include <string>

enum class GameLang : int {
    English = 0,
    Chinese = 1
};

namespace Loc {
    inline GameLang& LangStorage() {
        static GameLang s_lang = GameLang::English;
        return s_lang;
    }

    inline GameLang GetLang() { return LangStorage(); }
    inline void SetLang(GameLang lang) { LangStorage() = lang; }
    inline bool IsZh() { return LangStorage() == GameLang::Chinese; }

    inline const char* GetLangCode() {
        return IsZh() ? "zh" : "en";
    }

    inline void SetLangCode(const std::string& code) {
        if (code == "zh" || code == "zh-CN" || code == "zh_CN" || code == "cn") {
            LangStorage() = GameLang::Chinese;
        } else {
            LangStorage() = GameLang::English;
        }
    }

    inline void ToggleLang() {
        LangStorage() = IsZh() ? GameLang::English : GameLang::Chinese;
    }

    inline const char* L(const char* en, const char* zh) {
        return IsZh() ? zh : en;
    }
}
