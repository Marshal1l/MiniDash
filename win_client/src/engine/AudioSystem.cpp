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
    ActiveVoice g_bgmOverlayVoice{};
    std::string g_currentOverlayMusicId;
    std::atomic<float> g_bgmOverlayGainTarget{ 0.0f };
    float g_bgmOverlayGainCur = 0.0f;
    double g_bgmPosFrac = 0.0;
    float g_bgmPitchCur = 1.0f;
    std::atomic<float> g_bgmPitchTarget{ 1.0f };
    std::atomic<bool> g_bgmPlaying{ false };
    std::atomic<bool> g_bgmPaused{ false };
    std::atomic<uint32_t> g_bgmPosFramesAtomic{ 0 };
    std::atomic<uint32_t> g_bgmTotalFramesAtomic{ 0 };
    std::atomic<float> g_masterSfxVol{ 0.85f };
    std::atomic<float> g_masterBgmVol{ 0.50f };
    std::atomic<float> g_outputPeak{ 0.0f };
    std::atomic<float> g_spectrum[16]{};
    float g_specSmooth[16]{};
    bool g_specInit = false;
    float g_specWindow[256]{};
    float g_specCoeff[16]{};
    float g_specTilt[16]{};

    void EnsureSpectrumTables() {
        if (g_specInit) return;
        constexpr float kPi2 = 6.28318530718f;
        constexpr float kSampleRateEff = (float)kMixRate * 0.5f; // 22050 Hz (stride 2)
        constexpr float kCenterFreqs[16] = {
            55.f, 80.f, 115.f, 165.f, 230.f, 320.f, 450.f, 630.f,
            880.f, 1240.f, 1750.f, 2450.f, 3450.f, 4800.f, 6600.f, 8800.f
        };
        for (int n = 0; n < 256; ++n) {
            g_specWindow[n] = 0.5f * (1.0f - std::cos(kPi2 * (float)n / 255.0f));
        }
        for (int b = 0; b < 16; ++b) {
            float omega = kPi2 * kCenterFreqs[b] / kSampleRateEff;
            g_specCoeff[b] = 2.0f * std::cos(omega);
            g_specTilt[b] = 0.68f + 0.085f * (float)b;
            g_spectrum[b].store(0.0f, std::memory_order_relaxed);
            g_specSmooth[b] = 0.0f;
        }
        g_specInit = true;
    }

    void ClearSpectrum() {
        for (int b = 0; b < 16; ++b) {
            g_specSmooth[b] = 0.0f;
            g_spectrum[b].store(0.0f, std::memory_order_relaxed);
        }
        g_outputPeak.store(0.0f, std::memory_order_relaxed);
    }

    void AnalyzeSpectrum(const int16_t* outStereo, int numFrames) {
        EnsureSpectrumTables();
        const int avail = std::min(numFrames / 2, 256);
        if (avail < 32) return;
        float mono[256]{};
        float peak = 0.0f;
        for (int n = 0; n < avail; ++n) {
            float l = (float)outStereo[n * 4 + 0] * (1.0f / 32768.0f);
            float r = (float)outStereo[n * 4 + 1] * (1.0f / 32768.0f);
            float m = 0.5f * (l + r);
            float a = std::fabs(m);
            if (a > peak) peak = a;
            mono[n] = m * g_specWindow[n];
        }
        const float invN = 1.0f / (float)avail;
        for (int b = 0; b < 16; ++b) {
            const float coeff = g_specCoeff[b];
            float q0 = 0.0f, q1 = 0.0f, q2 = 0.0f;
            for (int n = 0; n < avail; ++n) {
                q0 = coeff * q1 - q2 + mono[n];
                q2 = q1;
                q1 = q0;
            }
            float power = q1 * q1 + q2 * q2 - q1 * q2 * coeff;
            if (power < 0.0f) power = 0.0f;
            float mag = std::sqrt(power) * invN * 4.4f * g_specTilt[b];
            float norm = std::min(1.0f, std::sqrt(std::max(0.0f, mag)));
            float prev = g_specSmooth[b];
            float next = (norm > prev) ? (prev + (norm - prev) * 0.65f) : (prev * 0.82f);
            g_specSmooth[b] = (next < 0.002f) ? 0.0f : next;
            g_spectrum[b].store(g_specSmooth[b], std::memory_order_relaxed);
        }
        float pPrev = g_outputPeak.load(std::memory_order_relaxed);
        float pNext = (peak > pPrev) ? peak : (pPrev * 0.86f);
        g_outputPeak.store(pNext, std::memory_order_relaxed);
    }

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
                const size_t totalF = g_bgmVoice.totalFrames;
                g_bgmTotalFramesAtomic.store((uint32_t)totalF, std::memory_order_relaxed);
                if (!g_bgmPaused.load(std::memory_order_relaxed)) {
                    const int volQ8 = (int)(std::max(0.0f, std::min(1.0f, g_masterBgmVol.load())) * 256.0f);
                    const float targetOv = std::max(0.0f, std::min(1.0f, g_bgmOverlayGainTarget.load(std::memory_order_relaxed)));
                    const bool hasOv = (g_bgmOverlayVoice.samples && g_bgmOverlayVoice.totalFrames > 0);
                    const size_t ovTotalF = hasOv ? g_bgmOverlayVoice.totalFrames : 1;
                    const float targetPitch = std::max(0.50f, std::min(1.50f, g_bgmPitchTarget.load()));
                    g_bgmPitchCur += (targetPitch - g_bgmPitchCur) * 0.18f;
                    if (std::fabs(g_bgmPitchCur - 1.0f) < 0.002f) {
                        g_bgmPitchCur = 1.0f;
                        size_t pos = (size_t)g_bgmPosFrac % totalF;
                        for (int i = 0; i < numFrames; ++i) {
                            size_t f = pos++;
                            if (pos >= totalF) pos = 0;
                            g_bgmOverlayGainCur += (targetOv - g_bgmOverlayGainCur) * 0.0008f;
                            int32_t sL = g_bgmVoice.samples[f * 2 + 0];
                            int32_t sR = g_bgmVoice.samples[f * 2 + 1];
                            if (hasOv && g_bgmOverlayGainCur > 0.0005f) {
                                size_t ovF = f % ovTotalF;
                                const int ovQ8 = (int)(g_bgmOverlayGainCur * 256.0f);
                                sL += ((int32_t)g_bgmOverlayVoice.samples[ovF * 2 + 0] * ovQ8) >> 8;
                                sR += ((int32_t)g_bgmOverlayVoice.samples[ovF * 2 + 1] * ovQ8) >> 8;
                            }
                            acc[i * 2 + 0] += (sL * volQ8) >> 8;
                            acc[i * 2 + 1] += (sR * volQ8) >> 8;
                        }
                        g_bgmPosFrac = (double)pos;
                        g_bgmVoice.posFrames = pos;
                    } else {
                        const double step = (double)g_bgmPitchCur;
                        for (int i = 0; i < numFrames; ++i) {
                            size_t f0 = (size_t)g_bgmPosFrac % totalF;
                            size_t f1 = (f0 + 1 < totalF) ? (f0 + 1) : 0;
                            float frac = (float)(g_bgmPosFrac - std::floor(g_bgmPosFrac));
                            g_bgmOverlayGainCur += (targetOv - g_bgmOverlayGainCur) * 0.0008f;
                            float sL = (float)g_bgmVoice.samples[f0 * 2 + 0] * (1.0f - frac) +
                                       (float)g_bgmVoice.samples[f1 * 2 + 0] * frac;
                            float sR = (float)g_bgmVoice.samples[f0 * 2 + 1] * (1.0f - frac) +
                                       (float)g_bgmVoice.samples[f1 * 2 + 1] * frac;
                            if (hasOv && g_bgmOverlayGainCur > 0.0005f) {
                                size_t ov0 = f0 % ovTotalF;
                                size_t ov1 = f1 % ovTotalF;
                                float oL = (float)g_bgmOverlayVoice.samples[ov0 * 2 + 0] * (1.0f - frac) +
                                           (float)g_bgmOverlayVoice.samples[ov1 * 2 + 0] * frac;
                                float oR = (float)g_bgmOverlayVoice.samples[ov0 * 2 + 1] * (1.0f - frac) +
                                           (float)g_bgmOverlayVoice.samples[ov1 * 2 + 1] * frac;
                                sL += oL * g_bgmOverlayGainCur;
                                sR += oR * g_bgmOverlayGainCur;
                            }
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
                g_bgmPosFramesAtomic.store((uint32_t)g_bgmVoice.posFrames, std::memory_order_relaxed);
            } else {
                g_bgmPosFramesAtomic.store(0u, std::memory_order_relaxed);
                g_bgmTotalFramesAtomic.store(0u, std::memory_order_relaxed);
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
        AnalyzeSpectrum(outStereo, numFrames);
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
        g_bgmPaused.store(false);
        g_bgmPosFramesAtomic.store(0u, std::memory_order_relaxed);
        g_bgmTotalFramesAtomic.store(0u, std::memory_order_relaxed);
        ClearSpectrum();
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
    EnsureSpectrumTables();
    GenerateProceduralThunder();
    GenerateProceduralInkAudio();
    return true;
}

void AudioSystem::GenerateProceduralThunder() {
    auto buf = std::make_shared<SoundBuffer>();
    buf->sampleRate = kMixRate;
    buf->channels = kMixChannels;
    buf->bitsPerSample = 16;
    constexpr size_t kFrames = 105840; // ~2.4s @ 44100 Hz
    buf->pcm.resize(kFrames * kMixChannels * sizeof(int16_t));
    int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());

    uint32_t rngL = 0x5A3C91F7u;
    uint32_t rngR = 0xC17B4D29u;
    auto nextNoise = [](uint32_t& st) {
        st = st * 1664525u + 1013904223u;
        return ((float)((st >> 8) & 0xFFFFu) / 32767.5f) - 1.0f;
    };

    float lpL1 = 0.0f, lpL2 = 0.0f, lpR1 = 0.0f, lpR2 = 0.0f;
    for (size_t i = 0; i < kFrames; ++i) {
        float t = (float)i / (float)kMixRate;
        float nL = nextNoise(rngL);
        float nR = nextNoise(rngR);

        // Initial sharp lightning crack (0..0.14s)
        float crackEnv = std::exp(-t * 24.0f);
        float crackL = nL * crackEnv * 0.72f;
        float crackR = nR * crackEnv * 0.72f;

        // Overlapping low-pass filtered rumble swells (0.04..2.4s)
        float env1 = (t < 0.09f) ? (t / 0.09f) : std::exp(-(t - 0.09f) * 1.65f);
        float env2 = (t < 0.55f) ? 0.0f : std::sin(std::min(1.0f, (t - 0.55f) / 1.85f) * 3.1415926f) * 0.65f;
        float swell = env1 * 0.85f + env2 * 0.72f;
        float wobble = 0.78f + 0.22f * std::sin(t * 9.5f) * std::cos(t * 4.3f);

        lpL1 += 0.042f * (nL - lpL1);
        lpL2 += 0.018f * (lpL1 - lpL2);
        lpR1 += 0.040f * (nR - lpR1);
        lpR2 += 0.017f * (lpR1 - lpR2);

        float sL = crackL + lpL2 * swell * wobble * 3.8f;
        float sR = crackR + lpR2 * swell * (0.78f + 0.22f * std::sin(t * 9.1f + 0.7f)) * 3.8f;
        if (t > 2.0f) {
            float fade = std::max(0.0f, (2.4f - t) / 0.4f);
            sL *= fade; sR *= fade;
        }
        int32_t iL = (int32_t)std::max(-32767.0f, std::min(32767.0f, sL * 28000.0f));
        int32_t iR = (int32_t)std::max(-32767.0f, std::min(32767.0f, sR * 28000.0f));
        dst[i * 2 + 0] = (int16_t)iL;
        dst[i * 2 + 1] = (int16_t)iR;
    }

    std::lock_guard<std::mutex> lk(g_soundsMutex);
    m_sounds["__thunder_rumble"] = std::move(buf);
}

void AudioSystem::GenerateProceduralInkAudio() {
    auto makeBuf = [](size_t frames) {
        auto b = std::make_shared<SoundBuffer>();
        b->sampleRate = kMixRate;
        b->channels = kMixChannels;
        b->bitsPerSample = 16;
        b->pcm.resize(frames * kMixChannels * sizeof(int16_t));
        return b;
    };
    auto nextNoise = [](uint32_t& st) {
        st = st * 1664525u + 1013904223u;
        return ((float)((st >> 8) & 0xFFFFu) / 32767.5f) - 1.0f;
    };
    auto clamp16 = [](float v) -> int16_t {
        return (int16_t)std::max(-32767.0f, std::min(32767.0f, v));
    };
    auto store = [&](const char* id, std::shared_ptr<SoundBuffer> b) {
        std::lock_guard<std::mutex> lk(g_soundsMutex);
        m_sounds[id] = std::move(b);
    };
    constexpr float kTwoPi = 6.2831853f;
    constexpr float kSr = (float)kMixRate;
    constexpr float kPi = 3.14159265f;

    // Helper: simple 1-pole bandpass via lowpass - lower lowpass
    auto stepBp = [kTwoPi, kSr](float x, float fHz, float qWide, float& lpHi, float& lpLo) -> float {
        float aHi = 1.0f - std::exp(-kTwoPi * std::min(16000.0f, fHz * qWide) / kSr);
        float aLo = 1.0f - std::exp(-kTwoPi * std::max(40.0f, fHz / qWide) / kSr);
        lpHi += aHi * (x - lpHi);
        lpLo += aLo * (x - lpLo);
        return lpHi - lpLo;
    };

    // 1. "ink_dash" (~0.24s): stereo sweeping brush-on-Xuan-paper & wind slice (2400 -> 850Hz)
    {
        const size_t n = (size_t)(kSr * 0.24f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x13579BDFu, rR = 0x2468ACE1u;
        float hiL = 0, loL = 0, hiR = 0, loR = 0, ph = 0;
        for (size_t i = 0; i < n; ++i) {
            float t = (float)i / kSr;
            float u = (float)i / (float)n;
            float freq = 2400.0f * std::pow(850.0f / 2400.0f, u);
            float atk = std::min(1.0f, t / 0.010f);
            float env = atk * std::exp(-t * 11.5f);
            float nL = nextNoise(rL), nR = nextNoise(rR);
            float bpL = stepBp(nL, freq, 1.55f, hiL, loL);
            float bpR = stepBp(nR, freq * 1.04f, 1.55f, hiR, loR);
            ph += kTwoPi * (320.0f - 180.0f * u) / kSr;
            float body = std::sin(ph) * std::exp(-t * 24.0f) * 0.24f;
            float sL = (bpL * 1.45f + body) * env;
            float sR = (bpR * 1.45f + body) * env;
            dst[i * 2 + 0] = clamp16(sL * 24000.0f);
            dst[i * 2 + 1] = clamp16(sR * 24000.0f);
        }
        store("ink_dash", std::move(buf));
    }

    // 2. "ink_jump" (~0.16s): light upward brush/cloth flick (680 -> 1650Hz) + woody sine harmonic
    {
        const size_t n = (size_t)(kSr * 0.16f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x71E2A943u, rR = 0x9C4B12F5u;
        float hiL = 0, loL = 0, hiR = 0, loR = 0, ph = 0;
        for (size_t i = 0; i < n; ++i) {
            float t = (float)i / kSr;
            float u = (float)i / (float)n;
            float freq = 680.0f * std::pow(1650.0f / 680.0f, u);
            float env = std::min(1.0f, t / 0.008f) * std::exp(-t * 19.0f);
            float bpL = stepBp(nextNoise(rL), freq, 1.45f, hiL, loL);
            float bpR = stepBp(nextNoise(rR), freq * 1.03f, 1.45f, hiR, loR);
            ph += kTwoPi * (230.0f + 220.0f * u) / kSr;
            float wood = std::sin(ph) * std::exp(-t * 28.0f) * 0.28f;
            dst[i * 2 + 0] = clamp16((bpL * 1.05f + wood) * env * 22000.0f);
            dst[i * 2 + 1] = clamp16((bpR * 1.05f + wood) * env * 22000.0f);
        }
        store("ink_jump", std::move(buf));
    }

    // 3. "ink_land" (~0.17s): muted stone impact (lowpass transient + damped sine 135 -> 55Hz)
    {
        const size_t n = (size_t)(kSr * 0.17f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x45AB67CDu, rR = 0x89EF0123u;
        float lpL = 0, lpR = 0, ph = 0;
        for (size_t i = 0; i < n; ++i) {
            float t = (float)i / kSr;
            float u = (float)i / (float)n;
            float a = 1.0f - std::exp(-kTwoPi * 360.0f / kSr);
            lpL += a * (nextNoise(rL) - lpL);
            lpR += a * (nextNoise(rR) - lpR);
            ph += kTwoPi * (135.0f * std::pow(55.0f / 135.0f, u)) / kSr;
            float thud = std::sin(ph) * std::exp(-t * 22.0f) * 0.65f;
            float grit = std::exp(-t * 46.0f) * 1.2f;
            dst[i * 2 + 0] = clamp16((thud + lpL * grit) * 26000.0f);
            dst[i * 2 + 1] = clamp16((thud + lpR * grit) * 26000.0f);
        }
        store("ink_land", std::move(buf));
    }

    // 4. "ink_step" (~0.08s): soft dry stone-brush footstep tap
    {
        const size_t n = (size_t)(kSr * 0.08f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0xA1B2C3D4u, rR = 0xD4C3B2A1u;
        float hiL = 0, loL = 0, hiR = 0, loR = 0, ph = 0;
        for (size_t i = 0; i < n; ++i) {
            float t = (float)i / kSr;
            float env = std::min(1.0f, t / 0.004f) * std::exp(-t * 52.0f);
            float bpL = stepBp(nextNoise(rL), 520.0f, 1.8f, hiL, loL);
            float bpR = stepBp(nextNoise(rR), 550.0f, 1.8f, hiR, loR);
            ph += kTwoPi * 165.0f / kSr;
            float tap = std::sin(ph) * 0.30f;
            dst[i * 2 + 0] = clamp16((bpL * 0.9f + tap) * env * 19000.0f);
            dst[i * 2 + 1] = clamp16((bpR * 0.9f + tap) * env * 19000.0f);
        }
        store("ink_step", std::move(buf));
    }

    // 5. "ink_wall" (~0.11s): short dry charcoal scrape (1100Hz bandpass noise)
    {
        const size_t n = (size_t)(kSr * 0.11f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x3377AA55u, rR = 0x55AA7733u;
        float hiL = 0, loL = 0, hiR = 0, loR = 0;
        for (size_t i = 0; i < n; ++i) {
            float t = (float)i / kSr;
            float env = std::min(1.0f, t / 0.006f) * std::exp(-t * 28.0f);
            float bpL = stepBp(nextNoise(rL), 1100.0f, 1.5f, hiL, loL);
            float bpR = stepBp(nextNoise(rR), 1140.0f, 1.5f, hiR, loR);
            dst[i * 2 + 0] = clamp16(bpL * env * 21000.0f);
            dst[i * 2 + 1] = clamp16(bpR * env * 21000.0f);
        }
        store("ink_wall", std::move(buf));
    }

    // 6. "ink_break" (~0.26s): hollow bamboo/wood crack (420Hz + 780Hz staggered + splinter noise)
    {
        const size_t n = (size_t)(kSr * 0.26f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x62F193A5u, rR = 0x19E4C7B2u;
        float hiL = 0, loL = 0, hiR = 0, loR = 0;
        for (size_t i = 0; i < n; ++i) {
            float t = (float)i / kSr;
            float b1 = std::sin(kTwoPi * 420.0f * t) * std::exp(-t * 28.0f) * 0.55f;
            float t2 = std::max(0.0f, t - 0.018f);
            float b2 = (t >= 0.018f) ? (std::sin(kTwoPi * 780.0f * t2) * std::exp(-t2 * 36.0f) * 0.42f) : 0.0f;
            float splEnv = std::exp(-t * 20.0f) + ((t >= 0.028f) ? 0.55f * std::exp(-(t - 0.028f) * 32.0f) : 0.0f);
            float bpL = stepBp(nextNoise(rL), 1450.0f, 1.9f, hiL, loL);
            float bpR = stepBp(nextNoise(rR), 1520.0f, 1.9f, hiR, loR);
            dst[i * 2 + 0] = clamp16((b1 + b2 + bpL * splEnv * 0.95f) * 25000.0f);
            dst[i * 2 + 1] = clamp16((b1 * 0.94f + b2 * 1.06f + bpR * splEnv * 0.95f) * 25000.0f);
        }
        store("ink_break", std::move(buf));
    }

    // 7. "ink_lantern" (~0.52s): resonant jade/bronze chime (659.25 + 1318.5 + 1975.5Hz) + soft flame puff
    {
        const size_t n = (size_t)(kSr * 0.52f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0xDEADBEEFu, rR = 0xCAFEBABEu;
        float hiL = 0, loL = 0, hiR = 0, loR = 0;
        for (size_t i = 0; i < n; ++i) {
            float t = (float)i / kSr;
            float atk = std::min(1.0f, t / 0.004f);
            float c1L = std::sin(kTwoPi * 659.25f * t) * std::exp(-t * 5.2f) * 0.48f;
            float c1R = std::sin(kTwoPi * 660.85f * t) * std::exp(-t * 5.2f) * 0.48f;
            float c2L = std::sin(kTwoPi * 1318.50f * t) * std::exp(-t * 7.8f) * 0.25f;
            float c2R = std::sin(kTwoPi * 1321.10f * t) * std::exp(-t * 7.8f) * 0.25f;
            float c3  = std::sin(kTwoPi * 1975.50f * t) * std::exp(-t * 11.5f) * 0.12f;
            float puff = std::exp(-t * 36.0f) * 0.35f;
            float pL = stepBp(nextNoise(rL), 900.0f, 1.8f, hiL, loL) * puff;
            float pR = stepBp(nextNoise(rR), 940.0f, 1.8f, hiR, loR) * puff;
            dst[i * 2 + 0] = clamp16(((c1L + c2L + c3) * atk + pL) * 24000.0f);
            dst[i * 2 + 1] = clamp16(((c1R + c2R + c3) * atk + pR) * 24000.0f);
        }
        store("ink_lantern", std::move(buf));
    }

    // 8. "ink_death" (~0.45s): liquid ink-on-water splash (cascading lowpass + droplet resonances)
    {
        const size_t n = (size_t)(kSr * 0.45f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x51839247u, rR = 0x74293815u;
        float lpL1 = 0, lpL2 = 0, lpR1 = 0, lpR2 = 0;
        for (size_t i = 0; i < n; ++i) {
            float t = (float)i / kSr;
            float u = (float)i / (float)n;
            float cut = 1400.0f * std::pow(240.0f / 1400.0f, u);
            float a = 1.0f - std::exp(-kTwoPi * cut / kSr);
            lpL1 += a * (nextNoise(rL) - lpL1);
            lpL2 += a * (lpL1 - lpL2);
            lpR1 += a * (nextNoise(rR) - lpR1);
            lpR2 += a * (lpR1 - lpR2);
            float env = std::min(1.0f, t / 0.015f) * std::exp(-t * 5.6f);
            float d1 = std::sin(kTwoPi * (260.0f + 190.0f * u) * t) * std::exp(-t * 14.0f) * 0.18f;
            float t2 = std::max(0.0f, t - 0.09f);
            float d2 = (t >= 0.09f) ? (std::sin(kTwoPi * (380.0f + 220.0f * t2) * t2) * std::exp(-t2 * 22.0f) * 0.14f) : 0.0f;
            dst[i * 2 + 0] = clamp16((lpL2 * env * 2.1f + d1 + d2) * 24000.0f);
            dst[i * 2 + 1] = clamp16((lpR2 * env * 2.1f + d1 * 0.9f + d2 * 1.1f) * 24000.0f);
        }
        store("ink_death", std::move(buf));
    }

    // 9. "ink_seal" (~0.55s): ceremonial stone seal stamp impact (16ms paper slap + 92->44Hz sub wood thud)
    {
        const size_t n = (size_t)(kSr * 0.55f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x88332211u, rR = 0x11223388u;
        float hiL = 0, loL = 0, hiR = 0, loR = 0, ph = 0;
        for (size_t i = 0; i < n; ++i) {
            float t = (float)i / kSr;
            float u = (float)i / (float)n;
            float slapEnv = std::exp(-t * 120.0f) * (t < 0.03f ? 1.0f : 0.0f);
            float bpL = stepBp(nextNoise(rL), 1250.0f, 1.9f, hiL, loL) * slapEnv * 1.15f;
            float bpR = stepBp(nextNoise(rR), 1310.0f, 1.9f, hiR, loR) * slapEnv * 1.15f;
            ph += kTwoPi * (92.0f * std::pow(44.0f / 92.0f, std::min(1.0f, u * 1.8f))) / kSr;
            float thud = std::sin(ph) * std::exp(-t * 6.8f) * 0.78f;
            float wood = std::sin(kTwoPi * 210.0f * t) * std::exp(-t * 22.0f) * 0.22f;
            dst[i * 2 + 0] = clamp16((bpL + thud + wood) * 27000.0f);
            dst[i * 2 + 1] = clamp16((bpR + thud + wood) * 27000.0f);
        }
        store("ink_seal", std::move(buf));
    }

    // 10. "ink_amb_wind" (~4.0s seamless loop): mountain wind + soft pentatonic harmonic drone
    {
        const size_t nLoop = (size_t)(kSr * 4.0f);
        const size_t nXfade = (size_t)(kSr * 0.6f);
        const size_t nGen = nLoop + nXfade;
        std::vector<float> tmpL(nGen, 0.0f), tmpR(nGen, 0.0f);
        uint32_t rL = 0x29471835u, rR = 0x73819462u;
        float lpL1 = 0, lpL2 = 0, lpR1 = 0, lpR2 = 0;
        for (size_t i = 0; i < nGen; ++i) {
            float t = (float)i / kSr;
            float lfo = 0.62f + 0.38f * std::sin(kTwoPi * t / 4.0f);
            float cut = 260.0f + 190.0f * lfo;
            float a = 1.0f - std::exp(-kTwoPi * cut / kSr);
            lpL1 += a * (nextNoise(rL) - lpL1);
            lpL2 += a * (lpL1 - lpL2);
            lpR1 += a * (nextNoise(rR) - lpR1);
            lpR2 += a * (lpR1 - lpR2);
            float drone = (std::sin(kTwoPi * 146.83f * t) * 0.06f +
                           std::sin(kTwoPi * 220.00f * t) * 0.045f +
                           std::sin(kTwoPi * 293.66f * t) * 0.025f) * (0.65f + 0.35f * lfo);
            tmpL[i] = lpL2 * 1.45f * (0.60f + 0.40f * lfo) + drone;
            tmpR[i] = lpR2 * 1.45f * (0.60f + 0.40f * (1.0f - 0.35f * lfo)) + drone * 0.94f;
        }
        auto buf = makeBuf(nLoop);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        for (size_t i = 0; i < nLoop; ++i) {
            float sL = tmpL[i], sR = tmpR[i];
            if (i < nXfade) {
                float w = 0.5f - 0.5f * std::cos(kPi * ((float)i / (float)nXfade));
                sL = sL * w + tmpL[nLoop + i] * (1.0f - w);
                sR = sR * w + tmpR[nLoop + i] * (1.0f - w);
            }
            dst[i * 2 + 0] = clamp16(sL * 10800.0f);
            dst[i * 2 + 1] = clamp16(sR * 10800.0f);
        }
        store("ink_amb_wind", std::move(buf));
    }

    // 11. "ink_amb_rain" (~4.0s seamless loop): gentle rain hiss (1.2k..4.5kHz) + low mountain wind (220Hz)
    {
        const size_t nLoop = (size_t)(kSr * 4.0f);
        const size_t nXfade = (size_t)(kSr * 0.6f);
        const size_t nGen = nLoop + nXfade;
        std::vector<float> tmpL(nGen, 0.0f), tmpR(nGen, 0.0f);
        uint32_t rL = 0x91827364u, rR = 0x46372819u;
        float hiL = 0, loL = 0, hiR = 0, loR = 0, wL = 0, wR = 0;
        const float aWind = 1.0f - std::exp(-kTwoPi * 220.0f / kSr);
        for (size_t i = 0; i < nGen; ++i) {
            float t = (float)i / kSr;
            float nL = nextNoise(rL), nR = nextNoise(rR);
            float rainL = stepBp(nL, 2350.0f, 1.92f, hiL, loL);
            float rainR = stepBp(nR, 2450.0f, 1.92f, hiR, loR);
            wL += aWind * (nL - wL);
            wR += aWind * (nR - wR);
            float gust = 0.78f + 0.22f * std::sin(kTwoPi * t / 4.0f);
            tmpL[i] = (rainL * 0.56f + wL * 1.15f) * gust;
            tmpR[i] = (rainR * 0.56f + wR * 1.15f) * gust;
        }
        auto buf = makeBuf(nLoop);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        for (size_t i = 0; i < nLoop; ++i) {
            float sL = tmpL[i], sR = tmpR[i];
            if (i < nXfade) {
                float w = 0.5f - 0.5f * std::cos(kPi * ((float)i / (float)nXfade));
                sL = sL * w + tmpL[nLoop + i] * (1.0f - w);
                sR = sR * w + tmpR[nLoop + i] * (1.0f - w);
            }
            dst[i * 2 + 0] = clamp16(sL * 11200.0f);
            dst[i * 2 + 1] = clamp16(sR * 11200.0f);
        }
        store("ink_amb_rain", std::move(buf));
    }

    // 12. "ink_slash" (~0.18s): fast high-Q brush/blade air-slice + crisp metallic sheen
    {
        const size_t n = (size_t)(kSr * 0.18f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x71F3A5C9u, rR = 0xC9A5F371u;
        float hiL = 0, loL = 0, hiR = 0, loR = 0;
        float phSheen = 0.0f, phWhoosh = 0.0f;
        for (size_t i = 0; i < n; ++i) {
            float t = (float)i / kSr;
            float u = (float)i / (float)n;
            float freq = 3400.0f + (1150.0f - 3400.0f) * u;
            float env = std::min(1.0f, t / 0.006f) * std::exp(-t * 21.0f);
            float bpL = stepBp(nextNoise(rL), freq, 1.65f, hiL, loL);
            float bpR = stepBp(nextNoise(rR), freq * 1.03f, 1.65f, hiR, loR);
            phSheen += kTwoPi * (1880.0f + (1420.0f - 1880.0f) * u) / kSr;
            phWhoosh += kTwoPi * (380.0f + (210.0f - 380.0f) * u) / kSr;
            float sheen = std::sin(phSheen) * std::exp(-t * 48.0f) * 0.22f;
            float whoosh = std::sin(phWhoosh) * std::exp(-t * 24.0f) * 0.24f;
            dst[i * 2 + 0] = clamp16((bpL * 1.15f * env + sheen + whoosh) * 24000.0f);
            dst[i * 2 + 1] = clamp16((bpR * 1.15f * env + sheen * 0.96f + whoosh) * 24000.0f);
        }
        store("ink_slash", std::move(buf));
    }

    // 13. "ink_clash" (~0.24s): metallic blade-on-steel pogo clang (inharmonic partials + crisp transient)
    {
        const size_t n = (size_t)(kSr * 0.24f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x5A3C9E17u, rR = 0x179E3C5Au;
        float hiL = 0, loL = 0, hiR = 0, loR = 0;
        for (size_t i = 0; i < n; ++i) {
            float t = (float)i / kSr;
            float clickEnv = std::exp(-t * 95.0f);
            float clkL = stepBp(nextNoise(rL), 3200.0f, 1.8f, hiL, loL) * clickEnv * 0.95f;
            float clkR = stepBp(nextNoise(rR), 3320.0f, 1.8f, hiR, loR) * clickEnv * 0.95f;
            float p1L = std::sin(kTwoPi * 1480.0f * t) * std::exp(-t * 15.0f) * 0.44f;
            float p1R = std::sin(kTwoPi * 1486.0f * t) * std::exp(-t * 15.0f) * 0.44f;
            float p2L = std::sin(kTwoPi * 2310.0f * t) * std::exp(-t * 20.0f) * 0.28f;
            float p2R = std::sin(kTwoPi * 2322.0f * t) * std::exp(-t * 20.0f) * 0.28f;
            float p3L = std::sin(kTwoPi * 3690.0f * t) * std::exp(-t * 28.0f) * 0.16f;
            float p3R = std::sin(kTwoPi * 3676.0f * t) * std::exp(-t * 28.0f) * 0.16f;
            float atk = std::min(1.0f, t / 0.002f);
            dst[i * 2 + 0] = clamp16((clkL + (p1L + p2L + p3L) * atk) * 25000.0f);
            dst[i * 2 + 1] = clamp16((clkR + (p1R + p2R + p3R) * atk) * 25000.0f);
        }
        store("ink_clash", std::move(buf));
    }

    // 14. "ink_parry" (~0.34s): crisp metallic blade ring blooming into pentatonic Guqin harmonic overtones (D5, A5)
    {
        const size_t n = (size_t)(kSr * 0.34f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x9F2C4B13u, rR = 0x31B4C2F9u;
        float hiL = 0, loL = 0, hiR = 0, loR = 0;
        for (size_t i = 0; i < n; ++i) {
            float t = (float)i / kSr;
            float atk = std::min(1.0f, t / 0.0018f);
            float clkEnv = std::exp(-t * 110.0f);
            float clkL = stepBp(nextNoise(rL), 3600.0f, 1.85f, hiL, loL) * clkEnv * 0.85f;
            float clkR = stepBp(nextNoise(rR), 3740.0f, 1.85f, hiR, loR) * clkEnv * 0.85f;
            float m1 = std::sin(kTwoPi * 1850.0f * t) * std::exp(-t * 28.0f) * 0.30f;
            float m2 = std::sin(kTwoPi * 2940.0f * t) * std::exp(-t * 36.0f) * 0.22f;
            float m3 = std::sin(kTwoPi * 4420.0f * t) * std::exp(-t * 46.0f) * 0.14f;
            float hD5L = std::sin(kTwoPi * 587.33f * t) * std::exp(-t * 6.8f) * 0.36f;
            float hD5R = std::sin(kTwoPi * 589.10f * t) * std::exp(-t * 6.8f) * 0.34f;
            float hA5L = std::sin(kTwoPi * 880.00f * t) * std::exp(-t * 8.2f) * 0.24f;
            float hA5R = std::sin(kTwoPi * 877.80f * t) * std::exp(-t * 8.2f) * 0.26f;
            float hD6  = std::sin(kTwoPi * 1174.66f * t) * std::exp(-t * 12.5f) * 0.14f;
            dst[i * 2 + 0] = clamp16((clkL + (m1 + m2 + m3 + hD5L + hA5L + hD6) * atk) * 26000.0f);
            dst[i * 2 + 1] = clamp16((clkR + (m1 * 0.96f + m2 * 1.03f + m3 + hD5R + hA5R + hD6) * atk) * 26000.0f);
        }
        store("ink_parry", std::move(buf));
    }

    // 15. "ink_boss_wave" (~0.46s): deep Taiko slam (130 -> 48 Hz) + low-pass ink shockwave sweep
    {
        const size_t n = (size_t)(kSr * 0.46f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x3A5E7C91u, rR = 0x19C7E5A3u;
        float lpL = 0, lpR = 0, ph = 0.0f, phSub = 0.0f;
        for (size_t i = 0; i < n; ++i) {
            float t = (float)i / kSr;
            float u = (float)i / (float)n;
            float cut = 950.0f * std::pow(160.0f / 950.0f, u);
            float a = 1.0f - std::exp(-kTwoPi * cut / kSr);
            lpL += a * (nextNoise(rL) - lpL);
            lpR += a * (nextNoise(rR) - lpR);
            float windEnv = std::min(1.0f, t / 0.012f) * std::exp(-t * 6.2f);
            ph += kTwoPi * (130.0f * std::pow(48.0f / 130.0f, std::min(1.0f, u * 1.6f))) / kSr;
            phSub += kTwoPi * (65.0f * std::pow(36.0f / 65.0f, u)) / kSr;
            float taiko = std::sin(ph) * std::exp(-t * 7.5f) * 0.72f +
                          std::sin(phSub) * std::exp(-t * 5.2f) * 0.34f;
            float crack = std::sin(kTwoPi * 260.0f * t) * std::exp(-t * 42.0f) * 0.25f;
            dst[i * 2 + 0] = clamp16((taiko + crack + lpL * windEnv * 0.65f) * 26500.0f);
            dst[i * 2 + 1] = clamp16((taiko + crack + lpR * windEnv * 0.65f) * 26500.0f);
        }
        store("ink_boss_wave", std::move(buf));
    }

    // Shared circular-wrapped Guqin pluck helper for seamless 8.0s pentatonic music loops
    auto addGuqinNote = [&](std::vector<float>& bufL, std::vector<float>& bufR, size_t nLoop,
                            float startSec, float freq, float durSec, float amp, float pan, bool harmonic) {
        const size_t startF = (size_t)(startSec * kSr) % nLoop;
        const size_t lenF = (size_t)(durSec * kSr);
        const float gainL = amp * (0.72f - pan * 0.28f);
        const float gainR = amp * (0.72f + pan * 0.28f);
        for (size_t k = 0; k < lenF; ++k) {
            float t = (float)k / kSr;
            float atk = std::min(1.0f, t / (harmonic ? 0.004f : 0.006f));
            float env = atk * std::exp(-t * (harmonic ? 1.55f : 1.95f));
            float vib = (t > 0.18f) ? (0.0022f * std::sin(kTwoPi * 4.6f * t) * std::min(1.0f, (t - 0.18f) * 3.0f)) : 0.0f;
            float f = freq * (1.0f + vib);
            float sig = 0.0f;
            if (harmonic) {
                sig = std::sin(kTwoPi * f * t) * 0.78f +
                      std::sin(kTwoPi * f * 2.0f * t) * 0.22f * std::exp(-t * 3.0f);
            } else {
                sig = std::sin(kTwoPi * f * t) * 0.62f +
                      std::sin(kTwoPi * f * 2.0f * t) * 0.26f * std::exp(-t * 2.4f) +
                      std::sin(kTwoPi * f * 3.0f * t) * 0.12f * std::exp(-t * 4.2f) +
                      std::sin(kTwoPi * f * 4.0f * t) * 0.06f * std::exp(-t * 6.5f);
            }
            size_t idx = (startF + k) % nLoop;
            bufL[idx] += sig * env * gainL;
            bufR[idx] += sig * env * gainR;
        }
    };

    auto addXiaoPhrase = [&](std::vector<float>& bufL, std::vector<float>& bufR, size_t nLoop,
                             float startSec, float freq, float durSec, float amp, float pan, uint32_t& rng) {
        const size_t startF = (size_t)(startSec * kSr) % nLoop;
        const size_t lenF = (size_t)(durSec * kSr);
        const float gainL = amp * (0.68f - pan * 0.26f);
        const float gainR = amp * (0.68f + pan * 0.26f);
        float hi = 0.0f, lo = 0.0f, ph = 0.0f;
        for (size_t k = 0; k < lenF; ++k) {
            float t = (float)k / kSr;
            float u = (float)k / (float)lenF;
            float env = std::sin(kPi * std::min(1.0f, u / 0.22f) * 0.5f) *
                        std::sin(kPi * std::min(1.0f, (1.0f - u) / 0.30f) * 0.5f);
            float vib = 0.0045f * std::sin(kTwoPi * 4.8f * t) * std::min(1.0f, t * 2.0f);
            float glide = (t < 0.08f) ? (1.0f - 0.025f * (1.0f - t / 0.08f)) : 1.0f;
            float f = freq * glide * (1.0f + vib);
            ph += kTwoPi * f / kSr;
            float breath = stepBp(nextNoise(rng), freq * 2.0f, 1.94f, hi, lo) * 0.22f;
            float flute = std::sin(ph) * 0.68f + std::sin(ph * 2.0f) * 0.14f + breath;
            size_t idx = (startF + k) % nLoop;
            bufL[idx] += flute * env * gainL;
            bufR[idx] += flute * env * gainR;
        }
    };

    // 16. "ink_bgm_guqin" (exact 8.0s = 352800 frames seamless loop): mountain breeze + Xiao + D-pentatonic Guqin
    {
        const size_t nLoop = (size_t)(kSr * 8.0f);
        std::vector<float> tmpL(nLoop, 0.0f), tmpR(nLoop, 0.0f);
        uint32_t rL = 0x1E2D3C4Bu, rR = 0x4B3C2D1Eu, rXiao = 0x62738495u;
        float lpL1 = 0, lpL2 = 0, lpR1 = 0, lpR2 = 0;
        for (size_t i = 0; i < nLoop; ++i) {
            float t = (float)i / kSr;
            float lfo = 0.60f + 0.40f * std::sin(kTwoPi * t / 8.0f);
            float a = 1.0f - std::exp(-kTwoPi * (240.0f + 160.0f * lfo) / kSr);
            lpL1 += a * (nextNoise(rL) - lpL1); lpL2 += a * (lpL1 - lpL2);
            lpR1 += a * (nextNoise(rR) - lpR1); lpR2 += a * (lpR1 - lpR2);
            tmpL[i] += lpL2 * 0.48f * (0.65f + 0.35f * lfo);
            tmpR[i] += lpR2 * 0.48f * (0.65f + 0.35f * (1.0f - 0.30f * lfo));
        }
        // D-major pentatonic (D4, E4, G4, A4, B4, D5, E5, A5)
        addXiaoPhrase(tmpL, tmpR, nLoop, 0.25f, 293.66f, 2.60f, 0.14f, -0.22f, rXiao);
        addXiaoPhrase(tmpL, tmpR, nLoop, 3.10f, 440.00f, 2.20f, 0.13f,  0.24f, rXiao);
        addXiaoPhrase(tmpL, tmpR, nLoop, 5.55f, 329.63f, 2.25f, 0.12f, -0.15f, rXiao);
        struct PluckNote { float t; float f; float d; float a; float p; bool h; };
        static const PluckNote kGuqinSeq[] = {
            { 0.00f, 293.66f, 2.8f, 0.28f, -0.35f, false }, // D4
            { 0.75f, 440.00f, 2.5f, 0.20f,  0.30f, true  }, // A4 harmonic
            { 1.50f, 329.63f, 2.4f, 0.22f, -0.15f, false }, // E4
            { 2.15f, 392.00f, 2.6f, 0.24f,  0.20f, false }, // G4
            { 3.00f, 587.33f, 3.0f, 0.21f, -0.25f, true  }, // D5 harmonic
            { 3.65f, 493.88f, 2.2f, 0.20f,  0.35f, false }, // B4
            { 4.30f, 440.00f, 2.8f, 0.26f, -0.10f, false }, // A4
            { 5.00f, 659.25f, 2.6f, 0.18f,  0.28f, true  }, // E5 harmonic
            { 5.85f, 392.00f, 2.4f, 0.23f, -0.32f, false }, // G4
            { 6.50f, 880.00f, 2.4f, 0.15f,  0.18f, true  }, // A5 harmonic
            { 7.10f, 329.63f, 2.2f, 0.21f, -0.18f, false }  // E4
        };
        for (const auto& nt : kGuqinSeq) {
            addGuqinNote(tmpL, tmpR, nLoop, nt.t, nt.f, nt.d, nt.a, nt.p, nt.h);
        }
        auto buf = makeBuf(nLoop);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        for (size_t i = 0; i < nLoop; ++i) {
            dst[i * 2 + 0] = clamp16(tmpL[i] * 20000.0f);
            dst[i * 2 + 1] = clamp16(tmpR[i] * 20000.0f);
        }
        store("ink_bgm_guqin", std::move(buf));
    }

    // 17. "ink_bgm_storm" (exact 8.0s = 352800 frames seamless loop): rain + low Xiao drone + deep Guqin plucks
    {
        const size_t nLoop = (size_t)(kSr * 8.0f);
        std::vector<float> tmpL(nLoop, 0.0f), tmpR(nLoop, 0.0f);
        uint32_t rL = 0x7A6B5C4Du, rR = 0x4D5C6B7Au, rXiao = 0x8F7E6D5Cu;
        float hiL = 0, loL = 0, hiR = 0, loR = 0, wL = 0, wR = 0;
        const float aWind = 1.0f - std::exp(-kTwoPi * 210.0f / kSr);
        for (size_t i = 0; i < nLoop; ++i) {
            float t = (float)i / kSr;
            float nL = nextNoise(rL), nR = nextNoise(rR);
            float rainL = stepBp(nL, 2250.0f, 1.92f, hiL, loL);
            float rainR = stepBp(nR, 2380.0f, 1.92f, hiR, loR);
            wL += aWind * (nL - wL); wR += aWind * (nR - wR);
            float gust = 0.78f + 0.22f * std::sin(kTwoPi * t / 8.0f);
            float drone = (std::sin(kTwoPi * 146.83f * t) * 0.055f +
                           std::sin(kTwoPi * 220.00f * t) * 0.038f) * (0.72f + 0.28f * std::sin(kTwoPi * t / 4.0f));
            tmpL[i] += (rainL * 0.26f + wL * 0.44f) * gust + drone;
            tmpR[i] += (rainR * 0.26f + wR * 0.44f) * gust + drone * 0.94f;
        }
        addXiaoPhrase(tmpL, tmpR, nLoop, 0.40f, 220.00f, 3.10f, 0.14f, -0.25f, rXiao);
        addXiaoPhrase(tmpL, tmpR, nLoop, 4.20f, 164.81f, 3.20f, 0.14f,  0.22f, rXiao);
        struct BassNote { float t; float f; float d; float a; float p; bool h; };
        static const BassNote kStormSeq[] = {
            { 0.00f, 146.83f, 3.2f, 0.34f, -0.20f, false }, // D3
            { 1.00f, 220.00f, 2.4f, 0.22f,  0.28f, false }, // A3
            { 2.00f, 293.66f, 2.8f, 0.20f, -0.32f, true  }, // D4 harmonic
            { 3.00f, 196.00f, 2.6f, 0.26f,  0.18f, false }, // G3
            { 4.00f, 146.83f, 3.0f, 0.35f,  0.20f, false }, // D3
            { 5.25f, 329.63f, 2.4f, 0.18f, -0.28f, true  }, // E4 harmonic
            { 6.00f, 220.00f, 2.5f, 0.25f,  0.30f, false }, // A3
            { 7.00f, 440.00f, 2.2f, 0.15f, -0.18f, true  }  // A4 harmonic
        };
        for (const auto& nt : kStormSeq) {
            addGuqinNote(tmpL, tmpR, nLoop, nt.t, nt.f, nt.d, nt.a, nt.p, nt.h);
        }
        auto buf = makeBuf(nLoop);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        for (size_t i = 0; i < nLoop; ++i) {
            dst[i * 2 + 0] = clamp16(tmpL[i] * 20000.0f);
            dst[i * 2 + 1] = clamp16(tmpR[i] * 20000.0f);
        }
        store("ink_bgm_storm", std::move(buf));
    }

    // 18. "ink_bgm_drums" (exact 8.0s = 352800 frames, 120 BPM = 16 beats phase-locked War Taiko + Bamboo Clapper!)
    {
        const size_t nLoop = (size_t)(kSr * 8.0f);
        std::vector<float> tmpL(nLoop, 0.0f), tmpR(nLoop, 0.0f);
        auto addTaiko = [&](float startSec, float accent) {
            const size_t startF = (size_t)(startSec * kSr) % nLoop;
            const size_t lenF = (size_t)(0.42f * kSr);
            float ph = 0.0f;
            uint32_t rng = 0x51A2B3C4u ^ (uint32_t)(startSec * 1000.0f);
            float lp = 0.0f;
            const float a = 1.0f - std::exp(-kTwoPi * 360.0f / kSr);
            for (size_t k = 0; k < lenF; ++k) {
                float t = (float)k / kSr;
                float u = (float)k / (float)lenF;
                ph += kTwoPi * (115.0f * std::pow(52.0f / 115.0f, std::min(1.0f, u * 1.9f))) / kSr;
                lp += a * (nextNoise(rng) - lp);
                float body = std::sin(ph) * std::exp(-t * 9.5f) * 0.72f;
                float slap = lp * std::exp(-t * 58.0f) * 0.65f;
                float sig = (body + slap) * accent;
                size_t idx = (startF + k) % nLoop;
                tmpL[idx] += sig;
                tmpR[idx] += sig * 0.96f;
            }
        };
        auto addClapper = [&](float startSec, float accent, float pan) {
            const size_t startF = (size_t)(startSec * kSr) % nLoop;
            const size_t lenF = (size_t)(0.09f * kSr);
            const float gL = accent * (0.68f - pan * 0.30f);
            const float gR = accent * (0.68f + pan * 0.30f);
            for (size_t k = 0; k < lenF; ++k) {
                float t = (float)k / kSr;
                float env = std::min(1.0f, t / 0.0015f) * std::exp(-t * 52.0f);
                float sig = (std::sin(kTwoPi * 980.0f * t) * 0.65f +
                             std::sin(kTwoPi * 1480.0f * t) * 0.45f) * env;
                size_t idx = (startF + k) % nLoop;
                tmpL[idx] += sig * gL;
                tmpR[idx] += sig * gR;
            }
        };
        // Katana ZERO-inspired dark-synth analog 8th-note sub-bass pulse (low-pass saw + warm fundamental)
        auto addSynthSubNote = [&](float startSec, float freq, float durSec, float amp) {
            const size_t startF = (size_t)(startSec * kSr) % nLoop;
            const size_t lenF = (size_t)(durSec * kSr);
            float ph = 0.0f;
            float lp = 0.0f;
            const float a = 1.0f - std::exp(-kTwoPi * 260.0f / kSr);
            for (size_t k = 0; k < lenF; ++k) {
                float t = (float)k / kSr;
                ph = std::fmod(ph + freq / kSr, 1.0f);
                float saw = ph * 2.0f - 1.0f;
                lp += a * (saw - lp);
                float env = std::min(1.0f, t / 0.006f) * std::exp(-t * 9.0f);
                float sig = (lp * 0.55f + std::sin(kTwoPi * freq * t) * 0.45f) * env * amp;
                size_t idx = (startF + k) % nLoop;
                tmpL[idx] += sig;
                tmpR[idx] += sig;
            }
        };

        for (int bar = 0; bar < 4; ++bar) {
            float base = (float)bar * 2.0f;
            addTaiko(base + 0.00f, 0.78f); // beat 1
            addTaiko(base + 0.75f, 0.44f); // syncopated and-of-2
            addTaiko(base + 1.00f, 0.66f); // beat 3
            addTaiko(base + 1.50f, 0.50f); // beat 4
            if (bar == 1 || bar == 3) {
                addTaiko(base + 1.75f, 0.58f); // driving bar-end fill
                if (bar == 3) addTaiko(base + 1.875f, 0.46f);
            }
            // Crisp bamboo clapper (梆子) off-beats
            addClapper(base + 0.50f, 0.24f, -0.35f);
            addClapper(base + 1.25f, 0.20f,  0.35f);
            addClapper(base + 1.50f, 0.26f, -0.20f);
            // Dark-synth analog 8th-note sub-bass ostinato (D2=73.42 / A1=55.00 / G1=49.00)
            const float rootFreq = (bar == 2) ? 55.00f : ((bar == 3) ? 49.00f : 73.42f);
            for (int st = 0; st < 8; ++st) {
                float stepAccent = (st == 0 || st == 4) ? 0.24f : ((st & 1) ? 0.14f : 0.18f);
                addSynthSubNote(base + (float)st * 0.25f, rootFreq, 0.23f, stepAccent);
            }
            // Low driving D3/A3 ostinato pluck underneath drums
            addGuqinNote(tmpL, tmpR, nLoop, base + 0.00f, 146.83f, 0.55f, 0.20f, -0.15f, false);
            addGuqinNote(tmpL, tmpR, nLoop, base + 0.50f, 146.83f, 0.45f, 0.14f,  0.15f, false);
            addGuqinNote(tmpL, tmpR, nLoop, base + 1.00f, (bar & 1) ? 196.00f : 220.00f, 0.55f, 0.18f, -0.12f, false);
            addGuqinNote(tmpL, tmpR, nLoop, base + 1.50f, 146.83f, 0.45f, 0.16f,  0.12f, false);
        }
        auto buf = makeBuf(nLoop);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        for (size_t i = 0; i < nLoop; ++i) {
            dst[i * 2 + 0] = clamp16(tmpL[i] * 21000.0f);
            dst[i * 2 + 1] = clamp16(tmpR[i] * 21000.0f);
        }
        store("ink_bgm_drums", std::move(buf));
    }
}

void AudioSystem::Shutdown() {
    g_preloadCancel.store(true);
    if (g_preloadThread.joinable()) {
        g_preloadThread.join();
    }
    StopMixer();
    {
        std::lock_guard<std::mutex> lk(g_mixMutex);
        g_bgmVoice = ActiveVoice{};
        g_bgmOverlayVoice = ActiveVoice{};
        g_currentOverlayMusicId.clear();
        g_bgmOverlayGainTarget.store(0.0f);
        g_bgmOverlayGainCur = 0.0f;
    }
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
    g_bgmOverlayVoice = ActiveVoice{};
    g_currentOverlayMusicId.clear();
    g_bgmOverlayGainTarget.store(0.0f);
    g_bgmOverlayGainCur = 0.0f;
    g_bgmPaused.store(false);
    g_bgmPosFramesAtomic.store(0u, std::memory_order_relaxed);
    g_bgmTotalFramesAtomic.store((uint32_t)g_bgmVoice.totalFrames, std::memory_order_relaxed);
    g_bgmPlaying.store(true);
}

void AudioSystem::PlayMusic(const std::string& name) {
    if (name == m_currentMusic && g_bgmPlaying.load()) {
        g_bgmPaused.store(false);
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

void AudioSystem::PlayMusicForceRestart(const std::string& name) {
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
    std::shared_ptr<SoundBuffer> oldBgm, oldOv;
    {
        std::lock_guard<std::mutex> lk(g_mixMutex);
        oldBgm = std::move(g_bgmVoice.owner);
        oldOv = std::move(g_bgmOverlayVoice.owner);
        g_bgmPlaying.store(false);
        g_bgmPaused.store(false);
        g_bgmVoice = ActiveVoice{};
        g_bgmOverlayVoice = ActiveVoice{};
        g_currentOverlayMusicId.clear();
        g_bgmOverlayGainTarget.store(0.0f);
        g_bgmOverlayGainCur = 0.0f;
        g_bgmPosFramesAtomic.store(0u, std::memory_order_relaxed);
        g_bgmTotalFramesAtomic.store(0u, std::memory_order_relaxed);
        if (g_sfxVoices.empty()) ClearSpectrum();
    }
}

void AudioSystem::PlayMusicOverlay(const std::string& name, float initialGain) {
    if (!m_musicEnabled || name.empty()) {
        StopMusicOverlay();
        return;
    }
    const float clamped = std::max(0.0f, std::min(1.0f, initialGain));
    {
        std::lock_guard<std::mutex> lk(g_mixMutex);
        if (g_bgmOverlayVoice.samples && g_currentOverlayMusicId == name) {
            g_bgmOverlayGainTarget.store(clamped, std::memory_order_relaxed);
            return;
        }
    }
    if (!LoadSound(name)) {
        StopMusicOverlay();
        return;
    }
    std::shared_ptr<SoundBuffer> buf;
    {
        std::lock_guard<std::mutex> lk(g_soundsMutex);
        auto it = m_sounds.find(name);
        if (it != m_sounds.end()) buf = it->second;
    }
    if (!buf || buf->pcm.empty()) {
        StopMusicOverlay();
        return;
    }
    std::shared_ptr<SoundBuffer> oldOv;
    {
        std::lock_guard<std::mutex> lk(g_mixMutex);
        oldOv = std::move(g_bgmOverlayVoice.owner);
        g_bgmOverlayVoice.owner = buf;
        g_bgmOverlayVoice.samples = reinterpret_cast<const int16_t*>(buf->pcm.data());
        g_bgmOverlayVoice.totalFrames = buf->pcm.size() / (sizeof(int16_t) * kMixChannels);
        g_bgmOverlayVoice.posFrames = 0;
        g_bgmOverlayVoice.volume = 1.0f;
        g_bgmOverlayVoice.loop = true;
        g_currentOverlayMusicId = name;
        g_bgmOverlayGainTarget.store(clamped, std::memory_order_relaxed);
        g_bgmOverlayGainCur = clamped;
    }
}

void AudioSystem::StopMusicOverlay() {
    std::shared_ptr<SoundBuffer> oldOv;
    {
        std::lock_guard<std::mutex> lk(g_mixMutex);
        oldOv = std::move(g_bgmOverlayVoice.owner);
        g_bgmOverlayVoice = ActiveVoice{};
        g_currentOverlayMusicId.clear();
        g_bgmOverlayGainTarget.store(0.0f, std::memory_order_relaxed);
        g_bgmOverlayGainCur = 0.0f;
    }
}

void AudioSystem::SetMusicOverlayGain(float gain) {
    g_bgmOverlayGainTarget.store(std::max(0.0f, std::min(1.0f, gain)), std::memory_order_relaxed);
}

float AudioSystem::GetMusicOverlayGain() const {
    return g_bgmOverlayGainTarget.load(std::memory_order_relaxed);
}

void AudioSystem::SetMusicPaused(bool paused) {
    g_bgmPaused.store(paused);
}

bool AudioSystem::IsMusicPaused() const {
    return g_bgmPaused.load(std::memory_order_relaxed);
}

bool AudioSystem::IsMusicPlaying() const {
    return g_bgmPlaying.load(std::memory_order_relaxed) && !g_bgmPaused.load(std::memory_order_relaxed);
}

bool AudioSystem::GetMusicPlaybackTime(float& outCurSec, float& outTotalSec) const {
    uint32_t total = g_bgmTotalFramesAtomic.load(std::memory_order_relaxed);
    if (!g_bgmPlaying.load(std::memory_order_relaxed) || total == 0) {
        outCurSec = 0.0f;
        outTotalSec = 0.0f;
        return false;
    }
    uint32_t pos = g_bgmPosFramesAtomic.load(std::memory_order_relaxed);
    outCurSec = (float)pos / (float)kMixRate;
    outTotalSec = (float)total / (float)kMixRate;
    return true;
}

void AudioSystem::StopAllSfx() {
    std::lock_guard<std::mutex> lk(g_mixMutex);
    g_sfxVoices.clear();
    if (!g_bgmPlaying.load() || g_bgmPaused.load()) ClearSpectrum();
}

void AudioSystem::GetSpectrumBands(float outBands[16]) const {
    if (!g_mixerRunning.load(std::memory_order_relaxed)) {
        for (int b = 0; b < 16; ++b) outBands[b] = 0.0f;
        return;
    }
    for (int b = 0; b < 16; ++b) {
        outBands[b] = g_spectrum[b].load(std::memory_order_relaxed);
    }
}

float AudioSystem::GetOutputPeak() const {
    if (!g_mixerRunning.load(std::memory_order_relaxed)) return 0.0f;
    return g_outputPeak.load(std::memory_order_relaxed);
}

const std::vector<AudioCatalogEntry>& AudioSystem::GetJukeboxBgmCatalog() {
    static const std::vector<AudioCatalogEntry> kBgm = {
        { "minidash_theme",       "Mini Dash Theme",     "主菜单主题曲",     0 },
        { "world_select",         "World Select",        "世界地图旋律",     0 },
        { "music_gameplay_01",    "World 1: Doodle",     "世界 1 · 涂鸦",    0 },
        { "music_gameplay_02",    "World 2: Factory",    "世界 2 · 工业",    0 },
        { "music_gameplay_3",     "World 3: Clay",       "世界 3 · 粘土",    0 },
        { "music_bonusworld_01",  "Bonus 1: Retro",      "奖励 1 · 复古",    0 },
        { "music_bonusworld_02",  "Bonus 2: MiniBoy",    "奖励 2 · 掌机",    0 },
        { "music_bonusworld_03",  "Bonus 3: 8-Bit",      "奖励 3 · 像素",    0 },
        { "music_bonusworld_04",  "Bonus 4: Noir",       "奖励 4 · 黑白",    0 },
        { "music_bonusworld_05",  "Bonus 5/6: ZX Dark",  "奖励 5/6 · 暗夜",  0 }
    };
    return kBgm;
}

const std::vector<AudioCatalogEntry>& AudioSystem::GetJukeboxSfxCatalog() {
    static const std::vector<AudioCatalogEntry> kSfx = {
        // 0: HERO (46)
        { "jump1", "Jump 1", "跳跃 1", 0 },
        { "jump2", "Jump 2", "跳跃 2", 0 },
        { "jump3", "Jump 3", "跳跃 3", 0 },
        { "jump4", "Jump 4", "跳跃 4", 0 },
        { "jump5", "Jump 5", "跳跃 5", 0 },
        { "jump_voice1", "Jump Voice 1", "跳跃人声 1", 0 },
        { "jump_voice2", "Jump Voice 2", "跳跃人声 2", 0 },
        { "jump_voice3", "Jump Voice 3", "跳跃人声 3", 0 },
        { "jump_voice4", "Jump Voice 4", "跳跃人声 4", 0 },
        { "jump_voice5", "Jump Voice 5", "跳跃人声 5", 0 },
        { "jump_voice6", "Jump Voice 6", "跳跃人声 6", 0 },
        { "jump_voice7", "Jump Voice 7", "跳跃人声 7", 0 },
        { "double_jump1", "Double Jump 1", "二段跳 1", 0 },
        { "double_jump2", "Double Jump 2", "二段跳 2", 0 },
        { "double_jump3", "Double Jump 3", "二段跳 3", 0 },
        { "double_jump4", "Double Jump 4", "二段跳 4", 0 },
        { "double_jump_voice1", "DJump Voice 1", "二段人声 1", 0 },
        { "double_jump_voice2", "DJump Voice 2", "二段人声 2", 0 },
        { "double_jump_voice3", "DJump Voice 3", "二段人声 3", 0 },
        { "double_jump_voice4", "DJump Voice 4", "二段人声 4", 0 },
        { "double_jump_voice5", "DJump Voice 5", "二段人声 5", 0 },
        { "double_jump_voice6", "DJump Voice 6", "二段人声 6", 0 },
        { "double_jump_voice7", "DJump Voice 7", "二段人声 7", 0 },
        { "land1", "Land 1", "落地 1", 0 },
        { "land2", "Land 2", "落地 2", 0 },
        { "land3", "Land 3", "落地 3", 0 },
        { "run_grass", "Run Grass", "草地脚步", 0 },
        { "run_solid", "Run Solid", "石砖脚步", 0 },
        { "stick_wall", "Stick Wall", "贴墙", 0 },
        { "stick_wall1", "Stick Wall 1", "贴墙 1", 0 },
        { "stick_wall2", "Stick Wall 2", "贴墙 2", 0 },
        { "stick_wall3", "Stick Wall 3", "贴墙 3", 0 },
        { "character_appearance", "Hero Spawn", "角色登场", 0 },
        { "character_fall1", "Fall 1", "坠落 1", 0 },
        { "character_fall2", "Fall 2", "坠落 2", 0 },
        { "character_fall3", "Fall 3", "坠落 3", 0 },
        { "character_fall4", "Fall 4", "坠落 4", 0 },
        { "character_fall5", "Fall 5", "坠落 5", 0 },
        { "death1", "Death 1", "死亡 1", 0 },
        { "death2", "Death 2", "死亡 2", 0 },
        { "death3", "Death 3", "死亡 3", 0 },
        { "death_light1", "Light Death 1", "轻死亡 1", 0 },
        { "death_light2", "Light Death 2", "轻死亡 2", 0 },
        { "death_light3", "Light Death 3", "轻死亡 3", 0 },
        { "death_fire", "Fire Death", "烈焰死亡", 0 },
        { "death_electric", "Electric Death", "电击死亡", 0 },
        // 1: MECH (18)
        { "brick_cleave_v1", "Brick Smash 1", "碎砖 1", 1 },
        { "brick_cleave_v2", "Brick Smash 2", "碎砖 2", 1 },
        { "canon_bonus", "Cannon Enter", "进入大炮", 1 },
        { "canon_fire", "Cannon Fire", "大炮发射", 1 },
        { "explosion", "Explosion", "爆炸", 1 },
        { "rocket_fire", "Rocket Fire", "火箭发射", 1 },
        { "teleport_in", "Portal In", "传送进入", 1 },
        { "teleport_out", "Portal Out", "传送离开", 1 },
        { "trap", "Bear Trap", "捕兽夹", 1 },
        { "teeth_monster", "Chomper", "咬齿怪", 1 },
        { "teeth_monster1", "Chomper 1", "咬齿怪 1", 1 },
        { "teeth_monster2", "Chomper 2", "咬齿怪 2", 1 },
        { "teeth_panel", "Switch Gate", "机关门", 1 },
        { "teeth_panel1", "Switch Gate 1", "机关门 1", 1 },
        { "teeth_panel2", "Switch Gate 2", "机关门 2", 1 },
        { "teeth_panel3", "Switch Gate 3", "机关门 3", 1 },
        { "jump_into_flying_saucer", "UFO Board", "登上飞碟", 1 },
        { "bonus_ufo", "UFO Cruise", "飞碟飞行", 1 },
        // 2: ITEM (7)
        { "take_mushroom", "Take Mushroom", "拾取蘑菇", 2 },
        { "take_secret", "Take Secret", "拾取彩蛋", 2 },
        { "baloon_pop", "Balloon Pop", "气球弹破", 2 },
        { "bubble_pop", "Bubble Pop", "泡泡破裂", 2 },
        { "shield_disappear", "Shield Break", "护盾破碎", 2 },
        { "min", "Shrink Portal", "变小音效", 2 },
        { "max", "Grow Portal", "变大音效", 2 },
        // 3: ENV (17)
        { "water_splash", "Water Splash", "水花溅起", 3 },
        { "water_splash1", "Water Splash 1", "水花 1", 3 },
        { "water_splash2", "Water Splash 2", "水花 2", 3 },
        { "sand_splash1", "Sand Splash 1", "流沙 1", 3 },
        { "sand_splash2", "Sand Splash 2", "流沙 2", 3 },
        { "sand_splash3", "Sand Splash 3", "流沙 3", 3 },
        { "bird1", "Bird Chirp 1", "鸟鸣 1", 3 },
        { "bird2", "Bird Chirp 2", "鸟鸣 2", 3 },
        { "bird3", "Bird Chirp 3", "鸟鸣 3", 3 },
        { "bird5", "Bird Chirp 5", "鸟鸣 5", 3 },
        { "bird7", "Bird Chirp 7", "鸟鸣 7", 3 },
        { "bird9", "Bird Chirp 9", "鸟鸣 9", 3 },
        { "bird10", "Bird Chirp 10", "鸟鸣 10", 3 },
        { "bird1x", "Bird Flock 1", "惊鸟 1", 3 },
        { "bird2x", "Bird Flock 2", "惊鸟 2", 3 },
        { "bird3x", "Bird Flock 3", "惊鸟 3", 3 },
        { "__thunder_rumble", "Thunder Rumble", "雷暴轰鸣", 3 },
        // 4: UI (9)
        { "mouseover", "UI Hover", "悬停音效", 4 },
        { "mouseup", "UI Click", "点击音效", 4 },
        { "panel_move", "Panel Move", "面板滑动", 4 },
        { "buy", "Shop Buy", "商店购买", 4 },
        { "achievment_unlock", "Mission Unlock", "成就解锁", 4 },
        { "level_finished", "Level Clear", "关卡完成", 4 },
        { "level_finished_idle_time", "Clear Idle", "结算待机", 4 },
        { "world_complete", "World Clear", "世界通关", 4 },
        { "world_complete_with_applause", "World Applause", "通关欢呼", 4 }
    };
    return kSfx;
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
