#include "engine/AudioSystem.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

// Embedded public-domain single-file OGG Vorbis decoder (zero external DLLs!)
#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#include "third_party/stb_vorbis.c"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace {
    constexpr uint32_t kMixRate = 44100;
    constexpr int kMixChannels = 2;
    constexpr int kBufferFrames = 512; // ~11.6 ms per ring buffer
    constexpr int kNumBuffers = 4;

    struct ActiveVoice {
        std::shared_ptr<SoundBuffer> owner; // Keeps PCM buffer alive across threads!
        const int16_t* samples = nullptr;   // stereo interleaved @ 44100Hz
        size_t totalFrames = 0;
        size_t posFrames = 0;
        float volume = 0.85f;
        bool loop = false;
    };

    std::mutex g_mixMutex;
    std::mutex g_soundsMutex;
    std::vector<ActiveVoice> g_sfxVoices;
    ActiveVoice g_bgmVoice{};
    double g_bgmPosFrac = 0.0;
    float g_bgmPitchCur = 1.0f;
    std::atomic<float> g_bgmPitchTarget{ 1.0f };
    std::atomic<bool> g_bgmPlaying{ false };
    std::atomic<float> g_masterSfxVol{ 0.85f };
    std::atomic<float> g_masterBgmVol{ 0.50f };

    HWAVEOUT g_hwo = nullptr;
    HANDLE g_waveEvent = nullptr;
    std::atomic<bool> g_mixerRunning{ false };
    std::atomic<uint64_t> g_lastMixerFailMs{ 0 };
    std::thread g_mixerThread;
    WAVEHDR g_hdrs[kNumBuffers]{};
    int16_t g_ringBufs[kNumBuffers][kBufferFrames * kMixChannels]{};

    // Convert any 16-bit PCM (mono/stereo, arbitrary sample rate) to 44100Hz stereo int16 once on load!
    void ConvertToMixFormat(SoundBuffer& buf) {
        if (buf.pcm.empty() || buf.bitsPerSample != 16 || buf.channels == 0 || buf.sampleRate == 0) return;
        if (buf.sampleRate == kMixRate && buf.channels == kMixChannels) return;

        const int16_t* src = reinterpret_cast<const int16_t*>(buf.pcm.data());
        size_t srcFrames = buf.pcm.size() / (sizeof(int16_t) * buf.channels);
        if (srcFrames == 0) return;

        size_t dstFrames = (size_t)((uint64_t)srcFrames * kMixRate / buf.sampleRate);
        if (dstFrames == 0) dstFrames = 1;

        std::vector<uint8_t> out(dstFrames * kMixChannels * sizeof(int16_t));
        int16_t* dst = reinterpret_cast<int16_t*>(out.data());
        double ratio = (double)buf.sampleRate / (double)kMixRate;

        for (size_t i = 0; i < dstFrames; ++i) {
            double srcPos = i * ratio;
            size_t idx0 = std::min((size_t)srcPos, srcFrames - 1);
            size_t idx1 = std::min(idx0 + 1, srcFrames - 1);
            float frac = (float)std::max(0.0, std::min(1.0, srcPos - (double)idx0));

            if (buf.channels == 1) {
                float s = src[idx0] * (1.0f - frac) + src[idx1] * frac;
                int16_t v = (int16_t)std::max(-32768.0f, std::min(32767.0f, s));
                dst[i * 2 + 0] = v;
                dst[i * 2 + 1] = v;
            } else {
                float l = src[idx0 * buf.channels + 0] * (1.0f - frac) + src[idx1 * buf.channels + 0] * frac;
                float r = src[idx0 * buf.channels + 1] * (1.0f - frac) + src[idx1 * buf.channels + 1] * frac;
                dst[i * 2 + 0] = (int16_t)std::max(-32768.0f, std::min(32767.0f, l));
                dst[i * 2 + 1] = (int16_t)std::max(-32768.0f, std::min(32767.0f, r));
            }
        }

        buf.pcm = std::move(out);
        buf.sampleRate = kMixRate;
        buf.channels = kMixChannels;
    }

    void FillMixBuffer(int16_t* outStereo, int numFrames) {
        int32_t acc[kBufferFrames * kMixChannels]{};
        std::shared_ptr<SoundBuffer> retired[24];
        size_t retiredCount = 0;

        {
            std::lock_guard<std::mutex> lk(g_mixMutex);

            // 1. Mix looping BGM with live master BGM volume & smooth Slow-Mo time-dilation pitch shifting!
            if (g_bgmPlaying.load() && g_bgmVoice.samples && g_bgmVoice.totalFrames > 0) {
                const int volQ8 = (int)(std::max(0.0f, std::min(1.0f, g_masterBgmVol.load())) * 256.0f);
                const float targetPitch = std::max(0.50f, std::min(1.50f, g_bgmPitchTarget.load()));
                g_bgmPitchCur += (targetPitch - g_bgmPitchCur) * 0.18f;
                const size_t totalF = g_bgmVoice.totalFrames;
                if (std::fabs(g_bgmPitchCur - 1.0f) < 0.002f) {
                    g_bgmPitchCur = 1.0f;
                    size_t pos = (size_t)g_bgmPosFrac % totalF;
                    for (int i = 0; i < numFrames; ++i) {
                        size_t f = pos++;
                        if (pos >= totalF) pos = 0;
                        acc[i * 2 + 0] += ((int32_t)g_bgmVoice.samples[f * 2 + 0] * volQ8) >> 8;
                        acc[i * 2 + 1] += ((int32_t)g_bgmVoice.samples[f * 2 + 1] * volQ8) >> 8;
                    }
                    g_bgmPosFrac = (double)pos;
                    g_bgmVoice.posFrames = pos;
                } else {
                    const double step = (double)g_bgmPitchCur;
                    for (int i = 0; i < numFrames; ++i) {
                        size_t f0 = (size_t)g_bgmPosFrac % totalF;
                        size_t f1 = (f0 + 1 < totalF) ? (f0 + 1) : 0;
                        float frac = (float)(g_bgmPosFrac - std::floor(g_bgmPosFrac));
                        float sL = (float)g_bgmVoice.samples[f0 * 2 + 0] * (1.0f - frac) +
                                   (float)g_bgmVoice.samples[f1 * 2 + 0] * frac;
                        float sR = (float)g_bgmVoice.samples[f0 * 2 + 1] * (1.0f - frac) +
                                   (float)g_bgmVoice.samples[f1 * 2 + 1] * frac;
                        acc[i * 2 + 0] += ((int32_t)sL * volQ8) >> 8;
                        acc[i * 2 + 1] += ((int32_t)sR * volQ8) >> 8;
                        g_bgmPosFrac += step;
                        if (g_bgmPosFrac >= (double)totalF) {
                            g_bgmPosFrac -= (double)totalF;
                        }
                    }
                    g_bgmVoice.posFrames = (size_t)g_bgmPosFrac % totalF;
                }
            }

            // 2. Mix active SFX voices with live master SFX volume
            const float sfxGain = std::max(0.0f, std::min(1.0f, g_masterSfxVol.load()));
            for (size_t v = 0; v < g_sfxVoices.size();) {
                ActiveVoice& vc = g_sfxVoices[v];
                if (!vc.samples || vc.posFrames >= vc.totalFrames) {
                    if (retiredCount < 24 && vc.owner) {
                        retired[retiredCount++] = std::move(vc.owner);
                    }
                    vc.samples = nullptr;
                    if (v + 1 < g_sfxVoices.size()) {
                        g_sfxVoices[v] = std::move(g_sfxVoices.back());
                    }
                    g_sfxVoices.pop_back();
                    continue;
                }
                const int volQ8 = (int)(std::min(1.25f, vc.volume * sfxGain) * 256.0f);
                size_t avail = vc.totalFrames - vc.posFrames;
                int count = (int)std::min<size_t>((size_t)numFrames, avail);
                for (int i = 0; i < count; ++i) {
                    size_t f = vc.posFrames++;
                    acc[i * 2 + 0] += ((int32_t)vc.samples[f * 2 + 0] * volQ8) >> 8;
                    acc[i * 2 + 1] += ((int32_t)vc.samples[f * 2 + 1] * volQ8) >> 8;
                }
                if (vc.posFrames >= vc.totalFrames) {
                    if (retiredCount < 24 && vc.owner) {
                        retired[retiredCount++] = std::move(vc.owner);
                    }
                    vc.samples = nullptr;
                    if (v + 1 < g_sfxVoices.size()) {
                        g_sfxVoices[v] = std::move(g_sfxVoices.back());
                    }
                    g_sfxVoices.pop_back();
                } else {
                    ++v;
                }
            }
        }

        // Soft-knee limiter above +/-26000 eliminates harsh digital clipping during dense multi-SFX mixes
        for (int i = 0; i < numFrames * kMixChannels; ++i) {
            int32_t s = acc[i];
            constexpr int32_t kKnee = 26000;
            constexpr int32_t kHeadroom = 6767;
            if (s > kKnee) {
                int32_t over = s - kKnee;
                s = kKnee + (over * kHeadroom) / (over + kHeadroom);
            } else if (s < -kKnee) {
                int32_t over = -s - kKnee;
                s = -(kKnee + (over * kHeadroom) / (over + kHeadroom));
            }
            if (s > 32767) s = 32767;
            else if (s < -32768) s = -32768;
            outStereo[i] = (int16_t)s;
        }
    }

    void MixerThreadProc() {
        while (g_mixerRunning.load()) {
            bool submittedAny = false;
            for (int b = 0; b < kNumBuffers; ++b) {
                if (g_hdrs[b].dwFlags & WHDR_DONE) {
                    FillMixBuffer(g_ringBufs[b], kBufferFrames);
                    if (waveOutWrite(g_hwo, &g_hdrs[b], sizeof(WAVEHDR)) != MMSYSERR_NOERROR) {
                        // Audio device disconnected/reset: exit mixer cleanly instead of spinning
                        g_lastMixerFailMs.store(GetTickCount64());
                        g_mixerRunning.store(false);
                        return;
                    }
                    submittedAny = true;
                }
            }
            if (!submittedAny && g_waveEvent) {
                WaitForSingleObject(g_waveEvent, 20);
            }
        }
    }

    void StopMixer() {
        g_mixerRunning.store(false);
        if (g_waveEvent) SetEvent(g_waveEvent);
        if (g_mixerThread.joinable()) g_mixerThread.join();
        if (g_hwo) {
            waveOutReset(g_hwo);
            for (int b = 0; b < kNumBuffers; ++b) {
                waveOutUnprepareHeader(g_hwo, &g_hdrs[b], sizeof(WAVEHDR));
            }
            waveOutClose(g_hwo);
            g_hwo = nullptr;
        }
        if (g_waveEvent) {
            CloseHandle(g_waveEvent);
            g_waveEvent = nullptr;
        }
        std::lock_guard<std::mutex> lk(g_mixMutex);
        g_sfxVoices.clear();
        g_bgmVoice = ActiveVoice{};
        g_bgmPosFrac = 0.0;
        g_bgmPitchCur = 1.0f;
        g_bgmPitchTarget.store(1.0f);
        g_bgmPlaying.store(false);
    }

    bool EnsureMixerStarted() {
        if (g_hwo) {
            if (g_mixerRunning.load()) return true;
            uint64_t failMs = g_lastMixerFailMs.load();
            if (failMs != 0 && (GetTickCount64() - failMs) < 1500) return false;
            // Previous mixer thread exited (e.g. audio device disconnected); clean up before re-opening
            StopMixer();
        } else {
            uint64_t failMs = g_lastMixerFailMs.load();
            if (failMs != 0 && (GetTickCount64() - failMs) < 1500) return false;
        }

        WAVEFORMATEX wfx{};
        wfx.wFormatTag = WAVE_FORMAT_PCM;
        wfx.nChannels = kMixChannels;
        wfx.nSamplesPerSec = kMixRate;
        wfx.wBitsPerSample = 16;
        wfx.nBlockAlign = (wfx.nChannels * wfx.wBitsPerSample) / 8;
        wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

        g_waveEvent = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        if (!g_waveEvent) {
            g_lastMixerFailMs.store(GetTickCount64());
            return false;
        }

        if (waveOutOpen(&g_hwo, WAVE_MAPPER, &wfx, (DWORD_PTR)g_waveEvent, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
            CloseHandle(g_waveEvent);
            g_waveEvent = nullptr;
            g_hwo = nullptr;
            g_lastMixerFailMs.store(GetTickCount64());
            return false;
        }
        g_lastMixerFailMs.store(0);

        for (int b = 0; b < kNumBuffers; ++b) {
            std::memset(&g_hdrs[b], 0, sizeof(WAVEHDR));
            std::memset(g_ringBufs[b], 0, sizeof(g_ringBufs[b]));
            g_hdrs[b].lpData = reinterpret_cast<LPSTR>(g_ringBufs[b]);
            g_hdrs[b].dwBufferLength = sizeof(g_ringBufs[b]);
            waveOutPrepareHeader(g_hwo, &g_hdrs[b], sizeof(WAVEHDR));
            waveOutWrite(g_hwo, &g_hdrs[b], sizeof(WAVEHDR));
        }

        {
            std::lock_guard<std::mutex> lk(g_mixMutex);
            g_sfxVoices.reserve(24);
        }

        g_mixerRunning.store(true);
        g_mixerThread = std::thread(MixerThreadProc);
        return true;
    }

    std::atomic<bool> g_preloadedCommonSfx{ false };
    std::atomic<bool> g_preloadCancel{ false };
    std::thread g_preloadThread;
}

bool AudioSystem::Init(const std::string& assetsRoot) {
    if (g_preloadThread.joinable()) {
        g_preloadCancel.store(true);
        g_preloadThread.join();
    }
    m_assetsRoot = assetsRoot;
    g_masterSfxVol.store(m_sfxVolume);
    g_masterBgmVol.store(m_musicVolume);
    g_preloadedCommonSfx.store(false);
    g_preloadCancel.store(false);
    g_lastMixerFailMs.store(0);
    return true;
}

void AudioSystem::Shutdown() {
    g_preloadCancel.store(true);
    if (g_preloadThread.joinable()) {
        g_preloadThread.join();
    }
    StopMixer();
    {
        std::lock_guard<std::mutex> lk(g_soundsMutex);
        m_sounds.clear();
    }
    m_lastPlayMs.clear();
    m_currentMusic.clear();
    g_preloadedCommonSfx.store(false);
    g_lastMixerFailMs.store(0);
}

bool AudioSystem::DecodeWav(const std::string& path, SoundBuffer& out) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    uint8_t riff[12]{};
    if (std::fread(riff, 1, 12, f) != 12 || std::memcmp(riff, "RIFF", 4) != 0 || std::memcmp(riff + 8, "WAVE", 4) != 0) {
        std::fclose(f);
        return false;
    }
    bool haveFmt = false, haveData = false;
    uint16_t audioFmt = 0;
    constexpr uint32_t kMaxWavChunkBytes = 64u * 1024u * 1024u;
    while (!haveData) {
        uint8_t chHdr[8]{};
        if (std::fread(chHdr, 1, 8, f) != 8) break;
        uint32_t chSize = *(uint32_t*)(chHdr + 4);
        if (std::memcmp(chHdr, "fmt ", 4) == 0 && chSize >= 16) {
            if (chSize > kMaxWavChunkBytes) break;
            uint8_t fmt[16]{};
            if (std::fread(fmt, 1, 16, f) != 16) break;
            audioFmt = *(uint16_t*)(fmt + 0);
            out.channels = *(uint16_t*)(fmt + 2);
            out.sampleRate = *(uint32_t*)(fmt + 4);
            out.bitsPerSample = *(uint16_t*)(fmt + 14);
            if (chSize > 16 && std::fseek(f, (long)(chSize - 16), SEEK_CUR) != 0) break;
            haveFmt = true;
        } else if (std::memcmp(chHdr, "data", 4) == 0) {
            if (!haveFmt || audioFmt != 1 || out.bitsPerSample != 16 || out.channels == 0 || out.sampleRate == 0 || chSize == 0 || chSize > kMaxWavChunkBytes) {
                break;
            }
            out.pcm.resize(chSize);
            if (std::fread(out.pcm.data(), 1, chSize, f) != chSize) {
                out.pcm.clear();
                break;
            }
            haveData = true;
        } else {
            if (chSize > kMaxWavChunkBytes) break;
            uint32_t skip = (chSize + 1u) & ~1u;
            if (std::fseek(f, (long)skip, SEEK_CUR) != 0) break;
        }
    }
    std::fclose(f);
    if (!haveFmt || !haveData) return false;
    ConvertToMixFormat(out);
    return true;
}

bool AudioSystem::DecodeOggVorbis(const std::string& path, SoundBuffer& out) {
    int channels = 0;
    int sampleRate = 0;
    short* decoded = nullptr;
    int numSamples = stb_vorbis_decode_filename(path.c_str(), &channels, &sampleRate, &decoded);
    if (numSamples <= 0 || !decoded || channels <= 0 || sampleRate <= 0) {
        if (decoded) std::free(decoded);
        return false;
    }
    out.channels = (uint16_t)channels;
    out.sampleRate = (uint32_t)sampleRate;
    out.bitsPerSample = 16;
    size_t byteLen = (size_t)numSamples * (size_t)channels * sizeof(short);
    out.pcm.resize(byteLen);
    std::memcpy(out.pcm.data(), decoded, byteLen);
    std::free(decoded);
    ConvertToMixFormat(out);
    return true;
}

bool AudioSystem::LoadSound(const std::string& name) {
    {
        std::lock_guard<std::mutex> lk(g_soundsMutex);
        auto it = m_sounds.find(name);
        if (it != m_sounds.end()) return it->second && !it->second->pcm.empty();
    }

    auto buf = std::make_shared<SoundBuffer>();
    std::string oggPath = m_assetsRoot + "/sounds/" + name + ".ogg";
    std::string wavPath = m_assetsRoot + "/sounds/" + name + ".wav";

    bool ok = DecodeOggVorbis(oggPath, *buf) || DecodeWav(wavPath, *buf);
    if (!ok) {
        buf = std::make_shared<SoundBuffer>();
    }
    {
        std::lock_guard<std::mutex> lk(g_soundsMutex);
        auto it = m_sounds.find(name);
        if (it != m_sounds.end()) {
            return it->second && !it->second->pcm.empty();
        }
        m_sounds[name] = buf;
    }
    return ok;
}

size_t AudioSystem::TestDecodeOggBytes(const std::string& name) {
    if (!LoadSound(name)) return 0;
    std::lock_guard<std::mutex> lk(g_soundsMutex);
    auto it = m_sounds.find(name);
    return (it != m_sounds.end() && it->second) ? it->second->pcm.size() : 0;
}

void AudioSystem::PlaySoundEffect(const std::string& name, float gain) {
    if (!m_sfxEnabled || name.empty() || m_sfxVolume <= 0.005f) return;
    if (!EnsureMixerStarted()) return;
    PreloadCommonSfx();

    // Duplicate SFX throttle (35ms window) prevents clipping when multiple turrets/hazards trigger simultaneously
    uint64_t nowMs = GetTickCount64();
    auto lastIt = m_lastPlayMs.find(name);
    if (lastIt != m_lastPlayMs.end() && (nowMs - lastIt->second) < 35) {
        return;
    }
    m_lastPlayMs[name] = nowMs;

    std::shared_ptr<SoundBuffer> buf;
    {
        std::lock_guard<std::mutex> lk(g_soundsMutex);
        auto it = m_sounds.find(name);
        if (it != m_sounds.end()) buf = it->second;
    }
    if (!buf) {
        LoadSound(name);
        std::lock_guard<std::mutex> lk(g_soundsMutex);
        auto it = m_sounds.find(name);
        if (it != m_sounds.end()) buf = it->second;
    }
    if (!buf || buf->pcm.empty()) return;

    ActiveVoice vc;
    vc.owner = buf;
    vc.samples = reinterpret_cast<const int16_t*>(buf->pcm.data());
    vc.totalFrames = buf->pcm.size() / (sizeof(int16_t) * kMixChannels);
    vc.posFrames = 0;
    vc.volume = std::max(0.05f, std::min(1.2f, gain));
    vc.loop = false;

    std::lock_guard<std::mutex> lk(g_mixMutex);
    if (g_sfxVoices.size() >= 24) {
        g_sfxVoices.erase(g_sfxVoices.begin());
    }
    g_sfxVoices.push_back(std::move(vc));
}

void AudioSystem::PlaySoundVariant(const char* const* names, int count, float gain) {
    if (!names || count <= 0 || !m_sfxEnabled) return;
    int idx = std::rand() % count;
    PlaySoundEffect(names[idx], gain);
}

void AudioSystem::PreloadCommonSfx() {
    if (g_preloadedCommonSfx.exchange(true)) return;
    if (g_preloadThread.joinable()) {
        g_preloadCancel.store(true);
        g_preloadThread.join();
    }
    g_preloadCancel.store(false);
    g_preloadThread = std::thread([this]() {
        static const char* kCommonSfx[] = {
            "jump1", "jump2", "jump3", "jump4", "jump5",
            "jump_voice1", "jump_voice2", "jump_voice3", "jump_voice4", "jump_voice5", "jump_voice6", "jump_voice7",
            "double_jump1", "double_jump2", "double_jump3", "double_jump4",
            "double_jump_voice1", "double_jump_voice2", "double_jump_voice3", "double_jump_voice4",
            "double_jump_voice5", "double_jump_voice6", "double_jump_voice7",
            "land1", "land2", "land3",
            "stick_wall1", "stick_wall2", "stick_wall3",
            "run_grass", "run_solid", "character_appearance", "shield_disappear",
            "death1", "death2", "death3", "death_light1", "death_light2", "death_light3", "death_fire", "death_electric",
            "character_fall1", "character_fall2", "character_fall3", "character_fall4", "character_fall5",
            "take_mushroom", "take_secret", "level_finished", "level_finished_idle_time",
            "world_complete", "world_complete_with_applause", "world_select",
            "teeth_panel", "teeth_panel1", "teeth_panel2",
            "achievment_unlock", "buy", "panel_move",
            "baloon_pop", "bubble_pop", "teleport_in", "teleport_out",
            "min", "max", "canon_fire", "canon_bonus", "rocket_fire", "explosion",
            "brick_cleave_v1", "brick_cleave_v2",
            "water_splash", "water_splash1", "water_splash2",
            "sand_splash1", "sand_splash2", "sand_splash3",
            "trap", "teeth_monster", "teeth_monster1", "teeth_monster2", "jump_into_flying_saucer", "bonus_ufo",
            "bird1", "bird2", "bird3", "bird5", "bird7", "bird9", "bird10", "bird1x", "bird2x", "bird3x"
        };
        for (const char* sfx : kCommonSfx) {
            if (g_preloadCancel.load()) break;
            LoadSound(sfx);
        }
    });
}

void AudioSystem::StartLoopingMusicBuffer(const std::shared_ptr<SoundBuffer>& buf) {
    if (!buf || buf->pcm.empty()) {
        std::lock_guard<std::mutex> lk(g_mixMutex);
        g_bgmPlaying.store(false);
        g_bgmVoice = ActiveVoice{};
        return;
    }
    if (!EnsureMixerStarted()) return;
    PreloadCommonSfx();

    std::lock_guard<std::mutex> lk(g_mixMutex);
    g_bgmVoice.owner = buf;
    g_bgmVoice.samples = reinterpret_cast<const int16_t*>(buf->pcm.data());
    g_bgmVoice.totalFrames = buf->pcm.size() / (sizeof(int16_t) * kMixChannels);
    g_bgmVoice.posFrames = 0;
    g_bgmPosFrac = 0.0;
    g_bgmVoice.volume = m_musicVolume;
    g_bgmVoice.loop = true;
    g_bgmPlaying.store(true);
}

void AudioSystem::PlayMusic(const std::string& name) {
    if (name == m_currentMusic && g_bgmPlaying.load()) {
        return;
    }
    m_currentMusic = name;
    if (!m_musicEnabled || name.empty()) {
        StopMusic();
        return;
    }
    if (!LoadSound(name)) {
        StopMusic();
        return;
    }
    std::shared_ptr<SoundBuffer> buf;
    {
        std::lock_guard<std::mutex> lk(g_soundsMutex);
        auto it = m_sounds.find(name);
        if (it != m_sounds.end()) buf = it->second;
    }
    StartLoopingMusicBuffer(buf);
}

void AudioSystem::StopMusic() {
    std::lock_guard<std::mutex> lk(g_mixMutex);
    g_bgmPlaying.store(false);
    g_bgmVoice = ActiveVoice{};
}

void AudioSystem::SetMusicEnabled(bool enabled) {
    if (m_musicEnabled == enabled) return;
    m_musicEnabled = enabled;
    if (!m_musicEnabled) {
        StopMusic();
    } else if (!m_currentMusic.empty()) {
        std::string track = m_currentMusic;
        m_currentMusic.clear();
        PlayMusic(track);
    }
}

void AudioSystem::SetSfxEnabled(bool enabled) {
    m_sfxEnabled = enabled;
}

void AudioSystem::SetSfxVolume(float vol) {
    m_sfxVolume = std::max(0.0f, std::min(1.0f, vol));
    g_masterSfxVol.store(m_sfxVolume);
}

void AudioSystem::SetMusicVolume(float vol) {
    m_musicVolume = std::max(0.0f, std::min(1.0f, vol));
    g_masterBgmVol.store(m_musicVolume);
}

void AudioSystem::SetMusicPitchScale(float scale) {
    g_bgmPitchTarget.store(std::max(0.50f, std::min(1.50f, scale)));
}
