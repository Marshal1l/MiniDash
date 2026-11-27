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

class AudioSystem {
public:
    bool Init(const std::string& assetsRoot);
    void Shutdown();

    bool LoadSound(const std::string& name);
    void PlaySoundEffect(const std::string& name);

    // Looping BGM playback (minidash_theme, world_select, music_gameplay_01..3, music_bonusworld_01..05)
    void PlayMusic(const std::string& name);
    void StopMusic();
    void SetMusicEnabled(bool enabled);
    void SetSfxEnabled(bool enabled);
    bool IsMusicEnabled() const { return m_musicEnabled; }
    bool IsSfxEnabled() const { return m_sfxEnabled; }
    const std::string& GetCurrentMusic() const { return m_currentMusic; }

    // Diagnostic check for embedded stb_vorbis decoding
    size_t TestDecodeOggBytes(const std::string& name);

private:
    bool DecodeOggVorbis(const std::string& path, SoundBuffer& out);
    bool DecodeWav(const std::string& path, SoundBuffer& out);
    void StartLoopingMusicBuffer(const std::shared_ptr<SoundBuffer>& buf);

    std::string m_assetsRoot;
    std::string m_currentMusic;
    bool m_sfxEnabled = true;
    bool m_musicEnabled = true;
    std::unordered_map<std::string, std::shared_ptr<SoundBuffer>> m_sounds;
};
