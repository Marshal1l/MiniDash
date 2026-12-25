#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

struct SoundBuffer {
    uint32_t sampleRate = 44100;
    uint16_t channels = 2;
    uint16_t bitsPerSample = 16;
    std::vector<uint8_t> pcm;
};

struct AudioCatalogEntry {
    const char* id;
    const char* nameEn;
    const char* nameZh;
    int category; // BGM: 0; SFX: 0=HERO, 1=MECH, 2=ITEM, 3=ENV, 4=UI
};

class AudioSystem {
public:
    ~AudioSystem() { Shutdown(); }
    bool Init(const std::string& assetsRoot);
    void Shutdown();

    bool LoadSound(const std::string& name);
    void PlaySoundEffect(const std::string& name, float gain = 1.0f);
    void PlaySoundVariant(const char* const* names, int count, float gain = 1.0f);
    void SetListenerPosition(float worldX, float worldY, float audibleRadius = 460.0f);
    void PlaySoundEffectPan(const std::string& name, float gain = 1.0f, float pan = 0.0f);
    void PlaySoundEffectSpatial(const std::string& name, float worldX, float worldY, float gain = 1.0f);
    void SetEnvironmentFilter(float lowPassAmount, float reverbAmount); // 0..1 each
    float GetLowPassAmount() const;
    float GetReverbAmount() const;
    void RefreshCustomMusicTracks();
    const std::vector<std::string>& GetCustomMusicFiles() const;
    bool IsPlayingCustomMusic() const;

    // Looping BGM playback (minidash_theme, world_select, music_gameplay_01..3, music_bonusworld_01..05)
    void PlayMusic(const std::string& name);
    void PlayMusicForceRestart(const std::string& name);
    void StopMusic();
    void PlayMusicOverlay(const std::string& name, float initialGain = 0.0f);
    void StopMusicOverlay();
    void SetMusicOverlayGain(float gain);
    float GetMusicOverlayGain() const;
    void SetMusicPaused(bool paused);
    bool IsMusicPaused() const;
    bool IsMusicPlaying() const;
    bool GetMusicPlaybackTime(float& outCurSec, float& outTotalSec) const;
    bool GetMusicBeatInfo(float bpm, int& outBeatIndex, float& outBeatPhase, float& outDownbeatPulse) const;
    void StopAllSfx();
    void GetSpectrumBands(float outBands[16]) const;
    float GetOutputPeak() const;
    void SetMusicEnabled(bool enabled);
    void SetSfxEnabled(bool enabled);
    void SetSfxVolume(float vol);
    void SetMusicVolume(float vol);
    void SetMusicPitchScale(float scale);
    float GetSfxVolume() const { return m_sfxVolume; }
    float GetMusicVolume() const { return m_musicVolume; }
    bool IsMusicEnabled() const { return m_musicEnabled; }
    bool IsSfxEnabled() const { return m_sfxEnabled; }
    const std::string& GetCurrentMusic() const { return m_currentMusic; }

    static const std::vector<AudioCatalogEntry>& GetJukeboxBgmCatalog();
    static const std::vector<AudioCatalogEntry>& GetJukeboxSfxCatalog();

    // Diagnostic check for embedded stb_vorbis decoding
    size_t TestDecodeOggBytes(const std::string& name);

private:
    bool DecodeOggVorbis(const std::string& path, SoundBuffer& out);
    bool DecodeWav(const std::string& path, SoundBuffer& out);
    void GenerateProceduralThunder();
    void GenerateProceduralInkAudio();
    void PreloadCommonSfx();
    void StartLoopingMusicBuffer(const std::shared_ptr<SoundBuffer>& buf);
    bool LoadCustomMusicBuffer(const std::string& name, std::shared_ptr<SoundBuffer>& outBuf);

    std::string m_assetsRoot;
    std::string m_customMusicDir;
    std::string m_currentMusic;
    std::vector<std::string> m_customMusicFiles;
    bool m_playingCustomMusic = false;
    float m_listenerX = 0.0f;
    float m_listenerY = 0.0f;
    float m_audibleRadius = 460.0f;
    bool m_sfxEnabled = true;
    bool m_musicEnabled = true;
    float m_sfxVolume = 0.85f;
    float m_musicVolume = 0.50f;
    std::unordered_map<std::string, std::shared_ptr<SoundBuffer>> m_sounds;
    std::unordered_map<std::string, uint64_t> m_lastPlayMs;
};
