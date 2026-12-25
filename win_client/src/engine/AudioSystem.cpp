#include "engine/AudioSystem.h"
#include "platform/win_platform.h"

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
        float panL = 1.0f;
        float panR = 1.0f;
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
    double g_bgmOverlayPosFrac = 0.0;
    float g_bgmPitchCur = 1.0f;
    std::atomic<float> g_bgmPitchTarget{ 1.0f };
    std::atomic<bool> g_bgmPlaying{ false };
    std::atomic<bool> g_bgmPaused{ false };
    std::atomic<uint32_t> g_bgmPosFramesAtomic{ 0 };
    std::atomic<uint32_t> g_bgmTotalFramesAtomic{ 0 };
    std::atomic<float> g_masterSfxVol{ 0.85f };
    std::atomic<float> g_masterBgmVol{ 0.50f };
    std::atomic<float> g_envLowPassTarget{ 0.0f };
    std::atomic<float> g_envReverbTarget{ 0.0f };
    float g_envLowPassCur = 0.0f;
    float g_envReverbCur = 0.0f;
    float g_lp1L = 0.0f, g_lp2L = 0.0f;
    float g_lp1R = 0.0f, g_lp2R = 0.0f;
    bool g_reverbDirty = false;

    // Lightweight Cavern Schroeder Reverb: 4 stereo-offset feedback combs (~29, 37, 43, 53ms) + 2 allpass diffusers (~5ms, 1.7ms)
    constexpr int kCombLensL[4] = { 1279, 1637, 1889, 2339 };
    constexpr int kCombLensR[4] = { 1303, 1663, 1913, 2371 };
    constexpr int kApLensL[2]   = { 223, 73 };
    constexpr int kApLensR[2]   = { 233, 79 };
    float g_combBufL[4][2400]{};
    float g_combBufR[4][2400]{};
    float g_combDampL[4]{};
    float g_combDampR[4]{};
    int   g_combIdxL[4]{};
    int   g_combIdxR[4]{};
    float g_apBufL[2][256]{};
    float g_apBufR[2][256]{};
    int   g_apIdxL[2]{};
    int   g_apIdxR[2]{};

    inline float FlushDenorm(float v) {
        return (std::fabs(v) < 1e-12f) ? 0.0f : v;
    }

    void ClearReverbBuffers() {
        std::memset(g_combBufL, 0, sizeof(g_combBufL));
        std::memset(g_combBufR, 0, sizeof(g_combBufR));
        std::memset(g_combDampL, 0, sizeof(g_combDampL));
        std::memset(g_combDampR, 0, sizeof(g_combDampR));
        std::memset(g_combIdxL, 0, sizeof(g_combIdxL));
        std::memset(g_combIdxR, 0, sizeof(g_combIdxR));
        std::memset(g_apBufL, 0, sizeof(g_apBufL));
        std::memset(g_apBufR, 0, sizeof(g_apBufR));
        std::memset(g_apIdxL, 0, sizeof(g_apIdxL));
        std::memset(g_apIdxR, 0, sizeof(g_apIdxR));
        g_reverbDirty = false;
    }

    void ResetEnvironmentDsp() {
        g_envLowPassCur = 0.0f;
        g_envReverbCur = 0.0f;
        g_lp1L = g_lp2L = g_lp1R = g_lp2R = 0.0f;
        ClearReverbBuffers();
    }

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
                    const bool ovDirectLock = hasOv && (totalF == ovTotalF || (totalF % ovTotalF) == 0);
                    const float targetPitch = std::max(0.50f, std::min(1.50f, g_bgmPitchTarget.load()));
                    g_bgmPitchCur += (targetPitch - g_bgmPitchCur) * 0.18f;
                    if (std::fabs(g_bgmPitchCur - 1.0f) < 0.002f) {
                        g_bgmPitchCur = 1.0f;
                        size_t pos = (size_t)g_bgmPosFrac % totalF;
                        size_t ovPos = hasOv ? (ovDirectLock ? (pos % ovTotalF) : ((size_t)g_bgmOverlayPosFrac % ovTotalF)) : 0;
                        for (int i = 0; i < numFrames; ++i) {
                            size_t f = pos++;
                            if (pos >= totalF) pos = 0;
                            size_t ovF = ovPos;
                            if (hasOv) {
                                if (ovDirectLock) {
                                    ovF = f % ovTotalF;
                                    ovPos = pos % ovTotalF;
                                } else {
                                    if (++ovPos >= ovTotalF) ovPos = 0;
                                }
                            }
                            g_bgmOverlayGainCur += (targetOv - g_bgmOverlayGainCur) * 0.0008f;
                            int32_t sL = g_bgmVoice.samples[f * 2 + 0];
                            int32_t sR = g_bgmVoice.samples[f * 2 + 1];
                            if (hasOv && g_bgmOverlayGainCur > 0.0005f) {
                                const int ovQ8 = (int)(g_bgmOverlayGainCur * 256.0f);
                                sL += ((int32_t)g_bgmOverlayVoice.samples[ovF * 2 + 0] * ovQ8) >> 8;
                                sR += ((int32_t)g_bgmOverlayVoice.samples[ovF * 2 + 1] * ovQ8) >> 8;
                            }
                            acc[i * 2 + 0] += (sL * volQ8) >> 8;
                            acc[i * 2 + 1] += (sR * volQ8) >> 8;
                        }
                        g_bgmPosFrac = (double)pos;
                        g_bgmVoice.posFrames = pos;
                        if (hasOv) {
                            g_bgmOverlayPosFrac = (double)ovPos;
                            g_bgmOverlayVoice.posFrames = ovPos;
                        }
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
                            if (hasOv) {
                                if (g_bgmOverlayGainCur > 0.0005f) {
                                    size_t ov0 = ovDirectLock ? (f0 % ovTotalF) : ((size_t)g_bgmOverlayPosFrac % ovTotalF);
                                    size_t ov1 = (ov0 + 1 < ovTotalF) ? (ov0 + 1) : 0;
                                    float ovFrac = ovDirectLock ? frac : (float)(g_bgmOverlayPosFrac - std::floor(g_bgmOverlayPosFrac));
                                    float oL = (float)g_bgmOverlayVoice.samples[ov0 * 2 + 0] * (1.0f - ovFrac) +
                                               (float)g_bgmOverlayVoice.samples[ov1 * 2 + 0] * ovFrac;
                                    float oR = (float)g_bgmOverlayVoice.samples[ov0 * 2 + 1] * (1.0f - ovFrac) +
                                               (float)g_bgmOverlayVoice.samples[ov1 * 2 + 1] * ovFrac;
                                    sL += oL * g_bgmOverlayGainCur;
                                    sR += oR * g_bgmOverlayGainCur;
                                }
                                if (!ovDirectLock) {
                                    g_bgmOverlayPosFrac += step;
                                    if (g_bgmOverlayPosFrac >= (double)ovTotalF) {
                                        g_bgmOverlayPosFrac -= (double)ovTotalF;
                                    }
                                }
                            }
                            acc[i * 2 + 0] += ((int32_t)sL * volQ8) >> 8;
                            acc[i * 2 + 1] += ((int32_t)sR * volQ8) >> 8;
                            g_bgmPosFrac += step;
                            if (g_bgmPosFrac >= (double)totalF) {
                                g_bgmPosFrac -= (double)totalF;
                            }
                        }
                        g_bgmVoice.posFrames = (size_t)g_bgmPosFrac % totalF;
                        if (hasOv) {
                            if (ovDirectLock) {
                                g_bgmOverlayPosFrac = std::fmod(g_bgmPosFrac, (double)ovTotalF);
                            }
                            g_bgmOverlayVoice.posFrames = (size_t)g_bgmOverlayPosFrac % ovTotalF;
                        }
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
                const float baseGain = std::min(1.25f, vc.volume * sfxGain);
                const int volLQ8 = (int)(baseGain * vc.panL * 256.0f);
                const int volRQ8 = (int)(baseGain * vc.panR * 256.0f);
                size_t avail = vc.totalFrames - vc.posFrames;
                int count = (int)std::min<size_t>((size_t)numFrames, avail);
                for (int i = 0; i < count; ++i) {
                    size_t f = vc.posFrames++;
                    acc[i * 2 + 0] += ((int32_t)vc.samples[f * 2 + 0] * volLQ8) >> 8;
                    acc[i * 2 + 1] += ((int32_t)vc.samples[f * 2 + 1] * volRQ8) >> 8;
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

        // 3. Dynamic Master Bus Environment DSP (Lightweight Cavern Schroeder Reverb + 2-Stage Low-Pass Muffler)
        const float targetLp = std::max(0.0f, std::min(1.0f, g_envLowPassTarget.load(std::memory_order_relaxed)));
        const float targetRev = std::max(0.0f, std::min(1.0f, g_envReverbTarget.load(std::memory_order_relaxed)));
        const bool needRev = (targetRev > 0.001f || g_envReverbCur > 0.001f);
        const bool needLp  = (targetLp  > 0.005f || g_envLowPassCur > 0.005f);
        if (needRev || needLp) {
            constexpr float kCombFeedback = 0.54f;
            constexpr float kCombDamp = 0.34f;
            constexpr float kCombKeep = 1.0f - kCombDamp;
            constexpr float kApGain = 0.50f;
            constexpr float kTwoPiInvSr = 6.2831853f / (float)kMixRate;
            constexpr float kLpRatio = 720.0f / 18000.0f;

            // Smooth block-level cutoff endpoint interpolation (zero zipper noise!)
            const float lpStart = g_envLowPassCur;
            const float lpEnd = lpStart + (targetLp - lpStart) * 0.28f;
            const float fc0 = 18000.0f * std::pow(kLpRatio, std::max(0.0f, std::min(1.0f, lpStart)));
            const float fc1 = 18000.0f * std::pow(kLpRatio, std::max(0.0f, std::min(1.0f, lpEnd)));
            const float aLp0 = 1.0f - std::exp(-kTwoPiInvSr * fc0);
            const float aLp1 = 1.0f - std::exp(-kTwoPiInvSr * fc1);
            const float invN = 1.0f / (float)std::max(1, numFrames);

            if (needRev) g_reverbDirty = true;

            for (int i = 0; i < numFrames; ++i) {
                float fL = (float)acc[i * 2 + 0];
                float fR = (float)acc[i * 2 + 1];

                g_envReverbCur += (targetRev - g_envReverbCur) * 0.0012f;
                if (needRev) {
                    const float inMono = (fL + fR) * 0.5f;
                    float wetL = 0.0f;
                    float wetR = 0.0f;
                    for (int c = 0; c < 4; ++c) {
                        int idxL = g_combIdxL[c];
                        float dL = g_combBufL[c][idxL];
                        g_combDampL[c] = FlushDenorm(dL * kCombKeep + g_combDampL[c] * kCombDamp);
                        g_combBufL[c][idxL] = FlushDenorm(inMono + g_combDampL[c] * kCombFeedback);
                        if (++idxL >= kCombLensL[c]) idxL = 0;
                        g_combIdxL[c] = idxL;
                        wetL += dL;

                        int idxR = g_combIdxR[c];
                        float dR = g_combBufR[c][idxR];
                        g_combDampR[c] = FlushDenorm(dR * kCombKeep + g_combDampR[c] * kCombDamp);
                        g_combBufR[c][idxR] = FlushDenorm(inMono + g_combDampR[c] * kCombFeedback);
                        if (++idxR >= kCombLensR[c]) idxR = 0;
                        g_combIdxR[c] = idxR;
                        wetR += dR;
                    }
                    wetL *= 0.25f;
                    wetR *= 0.25f;

                    for (int a = 0; a < 2; ++a) {
                        int iL = g_apIdxL[a];
                        float bL = g_apBufL[a][iL];
                        float vL = wetL - kApGain * bL;
                        wetL = bL + kApGain * vL;
                        g_apBufL[a][iL] = FlushDenorm(vL);
                        if (++iL >= kApLensL[a]) iL = 0;
                        g_apIdxL[a] = iL;

                        int iR = g_apIdxR[a];
                        float bR = g_apBufR[a][iR];
                        float vR = wetR - kApGain * bR;
                        wetR = bR + kApGain * vR;
                        g_apBufR[a][iR] = FlushDenorm(vR);
                        if (++iR >= kApLensR[a]) iR = 0;
                        g_apIdxR[a] = iR;
                    }
                    const float wetMix = g_envReverbCur * 0.26f;
                    fL += wetL * wetMix;
                    fR += wetR * wetMix;
                }

                if (needLp) {
                    const float u = (float)i * invN;
                    const float lpAmt = lpStart + (lpEnd - lpStart) * u;
                    const float a = aLp0 + (aLp1 - aLp0) * u;
                    g_lp1L = FlushDenorm(g_lp1L + a * (fL - g_lp1L));
                    g_lp2L = FlushDenorm(g_lp2L + a * (g_lp1L - g_lp2L));
                    g_lp1R = FlushDenorm(g_lp1R + a * (fR - g_lp1R));
                    g_lp2R = FlushDenorm(g_lp2R + a * (g_lp1R - g_lp2R));
                    const float blend = std::min(1.0f, lpAmt * 20.0f);
                    fL = fL + (g_lp2L - fL) * blend;
                    fR = fR + (g_lp2R - fR) * blend;
                } else {
                    g_lp1L = g_lp2L = fL;
                    g_lp1R = g_lp2R = fR;
                }

                acc[i * 2 + 0] = (int32_t)fL;
                acc[i * 2 + 1] = (int32_t)fR;
            }
            g_envLowPassCur = lpEnd;
            if (targetLp <= 0.001f && g_envLowPassCur < 0.005f) {
                g_envLowPassCur = 0.0f;
            }
            if (targetRev <= 0.001f && g_envReverbCur < 0.001f) {
                g_envReverbCur = 0.0f;
            }
        } else {
            g_envLowPassCur = 0.0f;
            g_envReverbCur = 0.0f;
            g_lp1L = g_lp2L = g_lp1R = g_lp2R = 0.0f;
            if (g_reverbDirty) ClearReverbBuffers();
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
        g_bgmOverlayVoice = ActiveVoice{};
        g_currentOverlayMusicId.clear();
        g_bgmPosFrac = 0.0;
        g_bgmOverlayPosFrac = 0.0;
        g_bgmOverlayGainTarget.store(0.0f);
        g_bgmOverlayGainCur = 0.0f;
        g_bgmPitchCur = 1.0f;
        g_bgmPitchTarget.store(1.0f);
        g_bgmPlaying.store(false);
        g_bgmPaused.store(false);
        g_bgmPosFramesAtomic.store(0u, std::memory_order_relaxed);
        g_bgmTotalFramesAtomic.store(0u, std::memory_order_relaxed);
        ResetEnvironmentDsp();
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
    m_customMusicDir = WinPlatform::GetUserDataDir() + "/music";
    WinPlatform::EnsureDirectoryTree(m_customMusicDir);
    m_playingCustomMusic = false;
    m_listenerX = 0.0f;
    m_listenerY = 0.0f;
    m_audibleRadius = 460.0f;
    g_envLowPassTarget.store(0.0f, std::memory_order_relaxed);
    g_envReverbTarget.store(0.0f, std::memory_order_relaxed);
    g_masterSfxVol.store(m_sfxVolume);
    g_masterBgmVol.store(m_musicVolume);
    g_preloadedCommonSfx.store(false);
    g_preloadCancel.store(false);
    g_lastMixerFailMs.store(0);
    EnsureSpectrumTables();
    GenerateProceduralThunder();
    GenerateProceduralInkAudio();
    RefreshCustomMusicTracks();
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
    static constexpr float kTwoPi = 6.2831853f;
    static constexpr float kSr = (float)kMixRate;
    static constexpr float kInvSr = 1.0f / kSr;
    static constexpr float kPi = 3.14159265f;

    // Fast 4096-entry interpolated sine LUT (< -120dB distortion, ~10x faster than std::sin, initialized once thread-safely)
    static constexpr int kSinLutSize = 4096;
    static constexpr int kSinLutMask = kSinLutSize - 1;
    struct SinLutTable {
        float t[kSinLutSize + 1]{};
        SinLutTable() {
            for (int i = 0; i <= kSinLutSize; ++i) {
                t[i] = std::sin(kTwoPi * (float)i / (float)kSinLutSize);
            }
        }
    };
    static const SinLutTable kSinLut;
    auto fastSin = [](float cycles) -> float {
        int c = (int)cycles;
        float p = cycles - (float)c;
        if (p < 0.0f) p += 1.0f;
        float idxF = p * (float)kSinLutSize;
        int idx = (int)idxF;
        float frac = idxF - (float)idx;
        float s0 = kSinLut.t[idx & kSinLutMask];
        return s0 + frac * (kSinLut.t[(idx + 1) & kSinLutMask] - s0);
    };
    auto fastAlpha = [](float fHz) -> float {
        float x = kTwoPi * fHz * kInvSr;
        return (x < 0.35f) ? (x - 0.5f * x * x + 0.1666667f * x * x * x) : (1.0f - std::exp(-x));
    };
    auto softClip = [](float x) -> float {
        const float a = std::fabs(x);
        if (a <= 0.82f) return x;
        const float over = a - 0.82f;
        const float shaped = 0.82f + (over * 0.18f) / (over + 0.18f);
        return (x < 0.0f) ? -shaped : shaped;
    };
    struct Svf {
        float low = 0.0f;
        float band = 0.0f;
        inline float StepLp(float x, float f, float qInv) {
            low += f * band;
            float high = x - low - qInv * band;
            band += f * high;
            return low;
        }
        inline float StepBp(float x, float f, float qInv) {
            low += f * band;
            float high = x - low - qInv * band;
            band += f * high;
            return band;
        }
        inline float StepHp(float x, float f, float qInv) {
            low += f * band;
            float high = x - low - qInv * band;
            band += f * high;
            return high;
        }
    };
    auto svfFreq = [](float fHz) -> float {
        float w = kPi * std::max(30.0f, std::min(12000.0f, fHz)) * kInvSr;
        return std::min(0.85f, 2.0f * (w - (w * w * w) * 0.1666667f));
    };

    // Helper: simple 1-pole bandpass via lowpass - lower lowpass
    auto stepBp = [&fastAlpha](float x, float fHz, float qWide, float& lpHi, float& lpLo) -> float {
        float aHi = fastAlpha(std::min(16000.0f, fHz * qWide));
        float aLo = fastAlpha(std::max(40.0f, fHz / qWide));
        lpHi += aHi * (x - lpHi);
        lpLo += aLo * (x - lpLo);
        return lpHi - lpLo;
    };

    // --- LAUNCH PARALLEL 16.000s (705,600 frames, 120.0 BPM) ADAPTIVE CYBER-INK BGM WORKERS EARLY ---
    // Synthesized concurrently across 3 worker threads while main thread renders SFX (100% deterministic, zero shared mutable state)
    static constexpr size_t kLoop16 = (size_t)kMixRate * 16u;
    auto addPluckedString = [nextNoise, fastSin, fastAlpha, softClip](
                                std::vector<float>& outL, std::vector<float>& outR, std::vector<float>& ksBuf,
                                float startSec, float freq, float durSec, float amp, float pan,
                                float bright, float decayPerSec, float sawariBuzz, uint32_t& rng) {
        const size_t startF = (size_t)(startSec * kSr) % kLoop16;
        const size_t lenF = (size_t)(durSec * kSr);
        const float targetDelay = (kSr / std::max(55.0f, freq)) - 0.5f * (1.0f - bright);
        const int dInt = std::max(8, (int)targetDelay);
        const float dFrac = std::max(0.0f, std::min(1.0f, targetDelay - (float)dInt));
        const int bufSz = dInt + 2;
        ksBuf.assign((size_t)bufSz, 0.0f);

        float lpEx = 0.0f;
        const float exA = fastAlpha(1200.0f + 5600.0f * bright);
        float mean = 0.0f;
        for (int j = 0; j < bufSz; ++j) {
            float u = (float)j / (float)bufSz;
            lpEx += exA * (nextNoise(rng) - lpEx);
            float v = lpEx * 0.65f + fastSin(u) * 0.35f;
            ksBuf[(size_t)j] = v;
            mean += v;
        }
        mean /= (float)bufSz;
        for (int j = 0; j < bufSz; ++j) ksBuf[(size_t)j] -= mean;

        const float damping = std::exp(-decayPerSec / std::max(55.0f, freq));
        const float cY = (bright + 0.5f * (1.0f - bright)) * damping;
        const float cPrev = (0.5f * (1.0f - bright)) * damping;
        const float oneMinusFrac = 1.0f - dFrac;
        const float gL = amp * (0.72f - pan * 0.28f);
        const float gR = amp * (0.72f + pan * 0.28f);
        const size_t haas = 14u;
        const size_t relStart = (lenF * 85u) / 100u;
        const float invRel = 1.0f / (float)std::max<size_t>(1u, lenF - relStart);

        int wr = 0;
        int rd0 = bufSz - dInt;
        int rd1 = (rd0 > 0) ? (rd0 - 1) : (bufSz - 1);
        float prevY = 0.0f;
        size_t idxL = startF;
        size_t idxR = (startF + haas) % kLoop16;
        const bool hasBuzz = (sawariBuzz > 0.001f);
        float* ks = ksBuf.data();
        float* pL = outL.data();
        float* pR = outR.data();
        for (size_t k = 0; k < lenF; ++k) {
            float y = ks[rd0] * oneMinusFrac + ks[rd1] * dFrac;
            ks[wr] = y * cY + prevY * cPrev;
            prevY = y;
            if (++wr == bufSz) wr = 0;
            if (++rd0 == bufSz) rd0 = 0;
            if (++rd1 == bufSz) rd1 = 0;

            float sig = y;
            if (hasBuzz) {
                sig = softClip(sig * (1.0f + sawariBuzz * std::fabs(sig) * 2.2f));
            }
            if (k >= relStart) {
                sig *= (1.0f - (float)(k - relStart) * invRel);
            }
            pL[idxL] += sig * gL;
            pR[idxR] += sig * gR;
            if (++idxL == kLoop16) idxL = 0;
            if (++idxR == kLoop16) idxR = 0;
        }
    };

    auto addShakuhachi = [nextNoise, fastSin, fastAlpha](
                             std::vector<float>& outL, std::vector<float>& outR,
                             float startSec, float freq, float durSec, float amp, float pan, uint32_t& rng) {
        const size_t startF = (size_t)(startSec * kSr) % kLoop16;
        const size_t lenF = (size_t)(durSec * kSr);
        const float invLen = 1.0f / (float)std::max<size_t>(1u, lenF);
        const float gL = amp * (0.72f - pan * 0.26f);
        const float gR = amp * (0.72f + pan * 0.26f);
        const float aHi = fastAlpha(std::min(14000.0f, freq * 3.8f));
        const float aLo = fastAlpha(std::max(120.0f, freq * 1.15f));
        float hi = 0.0f, lo = 0.0f, ph = 0.0f, vibPh = 0.0f;
        const float fStep = freq * kInvSr;
        const float vibStep = 5.1f * kInvSr;
        size_t idx = startF;
        float* pL = outL.data();
        float* pR = outR.data();
        for (size_t k = 0; k < lenF; ++k) {
            float t = (float)k * kInvSr;
            float u = (float)k * invLen;
            float envIn = fastSin(std::min(1.0f, u * 5.2f) * 0.25f);
            float envOut = fastSin(std::min(1.0f, (1.0f - u) * 3.8f) * 0.25f);
            float env = envIn * envOut;
            float scoop = (t < 0.11f) ? (1.0f - 0.042f * (1.0f - t * 9.0909f) * (1.0f - t * 9.0909f)) : 1.0f;
            float vib = (t > 0.22f) ? (0.0055f * fastSin(vibPh) * std::min(1.0f, (t - 0.22f) * 2.5f)) : 0.0f;
            ph += fStep * scoop * (1.0f + vib);
            vibPh += vibStep;
            float x = nextNoise(rng);
            hi += aHi * (x - hi);
            lo += aLo * (x - lo);
            float breath = (hi - lo) * (0.28f + 0.22f * (1.0f - std::min(1.0f, t * 5.0f)));
            float tone = fastSin(ph) * 0.66f + fastSin(ph * 2.0f) * 0.19f + fastSin(ph * 3.0f) * 0.06f + breath;
            pL[idx] += tone * env * gL;
            pR[idx] += tone * env * gR;
            if (++idx == kLoop16) idx = 0;
        }
    };

    auto addOdaiko = [nextNoise, fastSin, fastAlpha](
                         std::vector<float>& outL, std::vector<float>& outR,
                         size_t startF, float accent, float fStart, float fEnd, float durSec, float pan) {
        const size_t lenF = (size_t)(durSec * kSr);
        float ph = 0.0f, phSub = 0.0f;
        uint32_t rng = 0x51A2B3C4u ^ (uint32_t)startF;
        const float aLp = fastAlpha(420.0f);
        float lp = 0.0f;
        float freqCur = fStart;
        const float fMul = std::pow(fEnd / fStart, 1.0f / (0.14f * kSr));
        float eBody = 0.78f, eSub = 0.34f, eSlap = 0.68f;
        const float mBody = std::exp(-7.8f * kInvSr);
        const float mSub = std::exp(-5.4f * kInvSr);
        const float mSlap = std::exp(-62.0f * kInvSr);
        const float gL = accent * (1.0f - pan * 0.22f);
        const float gR = accent * (1.0f + pan * 0.22f);
        size_t idx = startF % kLoop16;
        float* pL = outL.data();
        float* pR = outR.data();
        for (size_t k = 0; k < lenF; ++k) {
            float atk = (k < 66u) ? ((float)k * (1.0f / 66.0f)) : 1.0f;
            ph += freqCur * kInvSr;
            phSub += (freqCur * 0.5f) * kInvSr;
            if (freqCur > fEnd) freqCur *= fMul;
            lp += aLp * (nextNoise(rng) - lp);
            float sig = (fastSin(ph) * eBody + fastSin(phSub) * eSub + lp * eSlap) * atk;
            eBody *= mBody; eSub *= mSub; eSlap *= mSlap;
            pL[idx] += sig * gL;
            pR[idx] += sig * gR;
            if (++idx == kLoop16) idx = 0;
        }
    };

    auto addRimClick = [nextNoise, fastSin, svfFreq](
                           std::vector<float>& outL, std::vector<float>& outR,
                           size_t startF, float accent, float pan, float f1, float f2) {
        const size_t lenF = (size_t)(0.075f * kSr);
        uint32_t rng = 0x7A3C19E5u ^ (uint32_t)startF;
        Svf bp;
        const float fBp = svfFreq(3200.0f);
        float p1 = 0.0f, p2 = 0.0f;
        const float s1 = f1 * kInvSr, s2 = f2 * kInvSr;
        float eTone = 0.65f, eClk = 0.85f;
        const float mTone = std::exp(-66.0f * kInvSr), mClk = std::exp(-135.0f * kInvSr);
        const float gL = accent * (0.76f - pan * 0.34f);
        const float gR = accent * (0.76f + pan * 0.34f);
        size_t idx = startF % kLoop16;
        float* pL = outL.data();
        float* pR = outR.data();
        for (size_t k = 0; k < lenF; ++k) {
            float atk = (k < 36u) ? ((float)k * (1.0f / 36.0f)) : 1.0f;
            float sig = ((fastSin(p1) * 0.62f + fastSin(p2) * 0.42f) * eTone +
                         bp.StepBp(nextNoise(rng), fBp, 0.45f) * eClk * 0.52f) * atk;
            p1 += s1; p2 += s2;
            eTone *= mTone; eClk *= mClk;
            pL[idx] += sig * gL;
            pR[idx] += sig * gR;
            if (++idx == kLoop16) idx = 0;
        }
    };

    auto addCyberBassStep = [fastSin](
                                std::vector<float>& outL, std::vector<float>& outR,
                                size_t startF, float freq, float durSec, float amp, float cutPeakHz) {
        const size_t lenF = (size_t)(durSec * kSr);
        Svf svf;
        float ph = 0.0f;
        const float fStep = freq * kInvSr;
        float eAmp = amp, eCut = 1.0f;
        const float mAmp = std::exp(-8.5f * kInvSr);
        const float mCut = std::exp(-24.0f * kInvSr);
        const float baseF = (2.0f * kPi * 150.0f) * kInvSr;
        const float peakF = (2.0f * kPi * cutPeakHz) * kInvSr;
        size_t idx = startF % kLoop16;
        float* pL = outL.data();
        float* pR = outR.data();
        for (size_t k = 0; k < lenF; ++k) {
            float atk = (k < 132u) ? ((float)k * (1.0f / 132.0f)) : 1.0f;
            ph += fStep;
            if (ph >= 1.0f) ph -= 1.0f;
            float saw = ph * 2.0f - 1.0f;
            float sq = (ph < 0.5f) ? 0.45f : -0.45f;
            float f = std::min(0.82f, baseF + peakF * eCut);
            float filt = svf.StepLp(saw * 0.72f + sq * 0.28f, f, 0.42f);
            float sub = fastSin(ph) * 0.46f;
            float sig = (filt * 0.68f + sub) * eAmp * atk;
            eAmp *= mAmp; eCut *= mCut;
            pL[idx] += sig;
            pR[idx] += sig;
            if (++idx == kLoop16) idx = 0;
        }
    };

    auto applyCircularStereoDelay = [fastAlpha](
                                        std::vector<float>& outL, std::vector<float>& outR,
                                        size_t tapL, size_t tapR, float wet, float cutHz) {
        const size_t ringSz = std::max(tapL, tapR) + 1u;
        std::vector<float> dryRingL(ringSz), dryRingR(ringSz);
        for (size_t j = 0; j < ringSz; ++j) {
            size_t src = kLoop16 - ringSz + j;
            dryRingL[j] = outL[src];
            dryRingR[j] = outR[src];
        }
        const float aLp = fastAlpha(cutHz);
        float fL = 0.0f, fR = 0.0f;
        size_t wr = 0u;
        size_t rdL = ringSz - tapL;
        size_t rdR = ringSz - tapR;
        float* pL = outL.data();
        float* pR = outR.data();
        float* rL = dryRingL.data();
        float* rR = dryRingR.data();
        for (size_t i = 0; i < kLoop16; ++i) {
            float dL = pL[i], dR = pR[i];
            fL += aLp * (rR[rdL] - fL);
            fR += aLp * (rL[rdR] - fR);
            pL[i] = dL + fL * wet;
            pR[i] = dR + fR * wet;
            rL[wr] = dL;
            rR[wr] = dR;
            if (++wr == ringSz) wr = 0u;
            if (++rdL == ringSz) rdL = 0u;
            if (++rdR == ringSz) rdR = 0u;
        }
    };

    static const float kBarRoot[8]  = { 73.416f, 65.406f, 97.999f, 55.000f, 73.416f, 87.307f, 97.999f, 110.000f };
    static const float kBarFifth[8] = { 110.000f, 97.999f, 146.832f, 110.000f, 110.000f, 130.813f, 146.832f, 164.814f };

    std::shared_ptr<SoundBuffer> bufZen, bufCyber, bufDrumBoss;

    // Worker 1: "ink_bgm_zen" (exact 16.000s = 705,600 frames = 32 beats @ 120.0 BPM)
    std::thread thZen([&]() {
        std::vector<float> tmpL(kLoop16, 0.0f), tmpR(kLoop16, 0.0f), ksBuf;
        ksBuf.reserve(1024);
        uint32_t rWindL = 0x13572468u, rWindR = 0x86427531u, rStr = 0x55AA1234u, rFlute = 0x99887766u;
        float lpL1 = 0.0f, lpL2 = 0.0f, lpR1 = 0.0f, lpR2 = 0.0f;
        float phR = 0.0f, phF = 0.0f, phOct = 0.0f;
        float curRoot = kBarRoot[0], curFifth = kBarFifth[0];
        const float invLoop = 1.0f / (float)kLoop16;
        const float aBreeze = fastAlpha(260.0f);
        const float aSlide = fastAlpha(3.2f);
        for (size_t i = 0; i < kLoop16; ++i) {
            size_t bar = (i * 8u) / kLoop16;
            curRoot += aSlide * (kBarRoot[bar] - curRoot);
            curFifth += aSlide * (kBarFifth[bar] - curFifth);
            phR += curRoot * kInvSr;
            phF += curFifth * kInvSr;
            phOct += (curRoot * 2.0f) * kInvSr;
            float breathLfo = 0.72f + 0.28f * fastSin((float)i * invLoop * 2.0f);
            float drone = (fastSin(phR) * 0.11f + fastSin(phF) * 0.075f + fastSin(phOct) * 0.035f) * breathLfo;
            lpL1 += aBreeze * (nextNoise(rWindL) - lpL1); lpL2 += aBreeze * (lpL1 - lpL2);
            lpR1 += aBreeze * (nextNoise(rWindR) - lpR1); lpR2 += aBreeze * (lpR1 - lpR2);
            tmpL[i] = drone + lpL2 * 0.22f * breathLfo;
            tmpR[i] = drone * 0.96f + lpR2 * 0.22f * (1.28f - 0.35f * breathLfo);
        }
        for (int bar = 0; bar < 8; ++bar) {
            addPluckedString(tmpL, tmpR, ksBuf, (float)bar * 2.0f, kBarRoot[bar] * 2.0f, 1.80f, 0.26f, (bar & 1) ? 0.16f : -0.16f, 0.28f, 1.55f, 0.0f, rStr);
        }
        struct ZNote { float t; float f; float d; float a; float p; float br; };
        static const ZNote kZenPlucks[] = {
            {  0.000f, 293.66f, 1.75f, 0.28f, -0.34f, 0.42f }, {  0.500f, 440.00f, 1.65f, 0.24f,  0.22f, 0.46f },
            {  1.000f, 587.33f, 1.70f, 0.25f, -0.18f, 0.50f }, {  1.500f, 698.46f, 1.55f, 0.21f,  0.32f, 0.54f },
            {  1.750f, 440.00f, 1.45f, 0.18f, -0.10f, 0.44f },
            {  2.000f, 261.63f, 1.75f, 0.26f,  0.30f, 0.40f }, {  2.500f, 392.00f, 1.65f, 0.23f, -0.26f, 0.45f },
            {  3.000f, 587.33f, 1.70f, 0.24f,  0.18f, 0.50f }, {  3.500f, 523.25f, 1.55f, 0.22f, -0.30f, 0.48f },
            {  3.750f, 392.00f, 1.45f, 0.17f,  0.14f, 0.42f },
            {  4.000f, 196.00f, 1.75f, 0.25f, -0.28f, 0.36f }, {  4.500f, 293.66f, 1.65f, 0.24f,  0.24f, 0.44f },
            {  5.000f, 440.00f, 1.70f, 0.25f, -0.16f, 0.48f }, {  5.500f, 523.25f, 1.55f, 0.22f,  0.32f, 0.52f },
            {  5.750f, 587.33f, 1.50f, 0.20f, -0.20f, 0.50f },
            {  6.000f, 220.00f, 1.70f, 0.25f,  0.26f, 0.38f }, {  6.500f, 329.63f, 1.60f, 0.22f, -0.22f, 0.44f },
            {  7.000f, 440.00f, 1.50f, 0.23f,  0.14f, 0.48f }, {  7.250f, 523.25f, 1.45f, 0.20f, -0.18f, 0.52f },
            {  7.500f, 587.33f, 1.35f, 0.18f, -0.36f, 0.58f }, {  7.625f, 698.46f, 1.35f, 0.19f, -0.12f, 0.60f },
            {  7.750f, 880.00f, 1.40f, 0.20f,  0.16f, 0.62f }, {  7.875f,1046.50f, 1.45f, 0.18f,  0.38f, 0.64f },
            {  8.000f, 293.66f, 1.75f, 0.29f, -0.32f, 0.44f }, {  8.250f, 440.00f, 1.60f, 0.21f,  0.18f, 0.48f },
            {  8.500f, 587.33f, 1.70f, 0.26f, -0.16f, 0.52f }, {  9.000f, 698.46f, 1.70f, 0.24f,  0.30f, 0.55f },
            {  9.500f, 880.00f, 1.65f, 0.21f, -0.24f, 0.58f }, {  9.750f, 698.46f, 1.45f, 0.18f,  0.16f, 0.50f },
            { 10.000f, 174.61f, 1.75f, 0.26f,  0.28f, 0.36f }, { 10.500f, 261.63f, 1.65f, 0.23f, -0.24f, 0.42f },
            { 11.000f, 440.00f, 1.70f, 0.25f,  0.22f, 0.48f }, { 11.500f, 587.33f, 1.55f, 0.23f, -0.28f, 0.52f },
            { 11.750f, 523.25f, 1.45f, 0.19f,  0.14f, 0.48f },
            { 12.000f, 196.00f, 1.75f, 0.25f, -0.30f, 0.38f }, { 12.500f, 293.66f, 1.65f, 0.24f,  0.26f, 0.44f },
            { 13.000f, 392.00f, 1.70f, 0.24f, -0.18f, 0.48f }, { 13.500f, 440.00f, 1.55f, 0.23f,  0.28f, 0.50f },
            { 13.750f, 523.25f, 1.50f, 0.20f, -0.16f, 0.52f },
            { 14.000f, 220.00f, 1.70f, 0.26f,  0.28f, 0.40f }, { 14.500f, 261.63f, 1.60f, 0.22f, -0.24f, 0.44f },
            { 15.000f, 392.00f, 1.60f, 0.23f,  0.20f, 0.48f }, { 15.250f, 440.00f, 1.45f, 0.21f, -0.20f, 0.50f },
            { 15.500f, 523.25f, 1.50f, 0.22f,  0.26f, 0.52f }, { 15.750f, 440.00f, 1.40f, 0.19f, -0.14f, 0.46f }
        };
        for (const auto& zn : kZenPlucks) {
            addPluckedString(tmpL, tmpR, ksBuf, zn.t, zn.f, zn.d, zn.a, zn.p, zn.br, 1.75f, 0.0f, rStr);
        }
        struct FluteNote { float t; float f; float d; float a; float p; };
        static const FluteNote kZenFlute[] = {
            {  0.50f, 440.00f, 1.45f, 0.18f, -0.22f }, {  2.00f, 392.00f, 1.65f, 0.17f,  0.20f },
            {  4.00f, 523.25f, 1.40f, 0.19f, -0.18f }, {  5.50f, 440.00f, 0.95f, 0.17f,  0.22f },
            {  6.50f, 392.00f, 1.30f, 0.16f, -0.14f }, {  8.25f, 587.33f, 1.65f, 0.20f,  0.18f },
            { 10.00f, 698.46f, 1.40f, 0.18f, -0.22f }, { 11.50f, 523.25f, 0.95f, 0.17f,  0.16f },
            { 12.50f, 587.33f, 1.40f, 0.18f, -0.20f }, { 14.00f, 440.00f, 1.65f, 0.17f,  0.15f }
        };
        for (const auto& fn : kZenFlute) {
            addShakuhachi(tmpL, tmpR, fn.t, fn.f, fn.d, fn.a, fn.p, rFlute);
        }
        applyCircularStereoDelay(tmpL, tmpR, (size_t)(0.375f * kSr), (size_t)(0.500f * kSr), 0.26f, 2600.0f);

        auto buf = makeBuf(kLoop16);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        for (size_t i = 0; i < kLoop16; ++i) {
            dst[i * 2 + 0] = clamp16(softClip(tmpL[i] * 1.15f) * 26500.0f);
            dst[i * 2 + 1] = clamp16(softClip(tmpR[i] * 1.15f) * 26500.0f);
        }
        bufZen = std::move(buf);
    });

    // Worker 2: "ink_bgm_cyber_layer" (exact 16.000s = 705,600 frames = 32 beats @ 120.0 BPM)
    std::thread thCyber([&]() {
        std::vector<float> tmpL(kLoop16, 0.0f), tmpR(kLoop16, 0.0f);
        auto addCyberHat = [&](size_t startF, float amp, bool openHat, float pan) {
            const size_t lenF = (size_t)((openHat ? 0.11f : 0.036f) * kSr);
            uint32_t rng = 0x3F800001u ^ (uint32_t)startF;
            Svf hp;
            const float fHp = svfFreq(6800.0f);
            float env = amp;
            const float eMul = std::exp((openHat ? -28.0f : -92.0f) * kInvSr);
            const float gL = 0.78f - pan * 0.30f;
            const float gR = 0.78f + pan * 0.30f;
            size_t idx = startF % kLoop16;
            float* pL = tmpL.data();
            float* pR = tmpR.data();
            for (size_t k = 0; k < lenF; ++k) {
                float s = hp.StepHp(nextNoise(rng), fHp, 0.58f) * env;
                env *= eMul;
                pL[idx] += s * gL;
                pR[idx] += s * gR;
                if (++idx == kLoop16) idx = 0;
            }
        };
        auto addCyberSnare = [&](size_t startF, float amp) {
            const size_t lenF = (size_t)(0.16f * kSr);
            uint32_t rng = 0x19283746u ^ (uint32_t)startF;
            Svf bpL, bpR;
            const float fBp = svfFreq(2200.0f);
            float pTone = 0.0f, fTone = 240.0f;
            const float fMul = std::pow(135.0f / 240.0f, 1.0f / (0.045f * kSr));
            float eTone = 0.44f, eNs = 0.75f;
            const float mTone = std::exp(-38.0f * kInvSr), mNs = std::exp(-24.0f * kInvSr);
            size_t idx = startF % kLoop16;
            float* pL = tmpL.data();
            float* pR = tmpR.data();
            for (size_t k = 0; k < lenF; ++k) {
                float atk = (k < 32u) ? ((float)k * (1.0f / 32.0f)) : 1.0f;
                float body = fastSin(pTone) * eTone;
                float sL = (body + bpL.StepBp(nextNoise(rng), fBp, 0.58f) * eNs) * amp * atk;
                float sR = (body + bpR.StepBp(nextNoise(rng), fBp * 1.05f, 0.58f) * eNs) * amp * atk;
                pTone += fTone * kInvSr; if (fTone > 135.0f) fTone *= fMul;
                eTone *= mTone; eNs *= mNs;
                pL[idx] += sL;
                pR[idx] += sR;
                if (++idx == kLoop16) idx = 0;
            }
        };
        auto addCyberArp = [&](size_t startF, float freq, float amp, float pan) {
            const size_t lenF = (size_t)(0.145f * kSr);
            Svf lp;
            float p1 = 0.0f, p2 = 0.0f;
            const float s1 = freq * kInvSr, s2 = (freq * 1.0045f) * kInvSr;
            float env = amp, eCut = 1.0f;
            const float mEnv = std::exp(-22.0f * kInvSr), mCut = std::exp(-30.0f * kInvSr);
            const float gL = 0.74f - pan * 0.35f, gR = 0.74f + pan * 0.35f;
            const float baseF = (2.0f * kPi * 650.0f) * kInvSr;
            const float peakF = (2.0f * kPi * 3400.0f) * kInvSr;
            size_t idx = startF % kLoop16;
            float* pL = tmpL.data();
            float* pR = tmpR.data();
            for (size_t k = 0; k < lenF; ++k) {
                float atk = (k < 44u) ? ((float)k * (1.0f / 44.0f)) : 1.0f;
                p1 += s1; if (p1 >= 1.0f) p1 -= 1.0f;
                p2 += s2; if (p2 >= 1.0f) p2 -= 1.0f;
                float raw = ((p1 * 2.0f - 1.0f) + (p2 * 2.0f - 1.0f)) * 0.5f;
                float sig = lp.StepLp(raw, std::min(0.82f, baseF + peakF * eCut), 0.52f) * env * atk;
                env *= mEnv; eCut *= mCut;
                pL[idx] += sig * gL;
                pR[idx] += sig * gR;
                if (++idx == kLoop16) idx = 0;
            }
        };
        static const float kBassStepRatio[16] = {
            1.0f, 1.0f, 2.0f, 1.0f,  1.5f, 1.0f, 2.0f, 1.0f,
            1.0f, 2.0f, 1.5f, 1.0f,  2.0f, 1.5f, 1.0f, 1.5f
        };
        static const float kArpNotes[4][4] = {
            { 587.33f, 880.00f, 698.46f, 1046.50f },
            { 698.46f, 1046.50f, 880.00f, 1174.66f },
            { 783.99f, 1174.66f, 1046.50f, 880.00f },
            { 880.00f, 1318.51f, 1046.50f, 880.00f }
        };
        for (int bar = 0; bar < 8; ++bar) {
            const size_t barF = (size_t)bar * (size_t)(kMixRate * 2u);
            const float rootHz = kBarRoot[bar];
            const float brightBoost = (bar >= 4) ? 1.25f : 1.0f;
            for (int st = 0; st < 16; ++st) {
                const size_t stF = barF + (size_t)st * 5512u + (size_t)(st / 2);
                float accent = ((st % 4) == 0) ? 0.30f : (((st & 1) == 0) ? 0.22f : 0.17f);
                float cutPeak = (((st % 4) == 0) ? 1280.0f : 780.0f) * brightBoost;
                addCyberBassStep(tmpL, tmpR, stF, rootHz * kBassStepRatio[st], 0.135f, accent, cutPeak);
                if ((st & 1) == 1 || (st % 4) == 2) {
                    bool isOpen = (st == 6 || st == 14);
                    float hAmp = isOpen ? 0.22f : ((st & 1) ? 0.15f : 0.19f);
                    addCyberHat(stF, hAmp, isOpen, ((st & 2) ? 0.32f : -0.32f));
                }
                if (bar >= 4 && ((st & 1) == 0 || st == 7 || st == 15)) {
                    addCyberArp(stF, kArpNotes[bar - 4][st & 3], 0.14f, ((st & 2) ? -0.42f : 0.42f));
                }
            }
            addOdaiko(tmpL, tmpR, barF + 0u,     0.72f, 122.0f, 46.0f, 0.38f,  0.00f);
            addOdaiko(tmpL, tmpR, barF + 33075u, 0.44f, 132.0f, 52.0f, 0.26f, -0.18f);
            addOdaiko(tmpL, tmpR, barF + 44100u, 0.62f, 118.0f, 46.0f, 0.34f,  0.08f);
            if (bar == 3 || bar == 7) {
                addOdaiko(tmpL, tmpR, barF + 66150u, 0.56f, 128.0f, 50.0f, 0.24f, -0.22f);
                addOdaiko(tmpL, tmpR, barF + 71662u, 0.50f, 136.0f, 54.0f, 0.20f,  0.22f);
                addOdaiko(tmpL, tmpR, barF + 77175u, 0.60f, 130.0f, 50.0f, 0.22f, -0.18f);
                addOdaiko(tmpL, tmpR, barF + 82687u, 0.68f, 124.0f, 48.0f, 0.24f,  0.18f);
            } else {
                addOdaiko(tmpL, tmpR, barF + 66150u, 0.48f, 126.0f, 50.0f, 0.28f,  0.14f);
            }
            addCyberSnare(barF + 22050u, 0.36f);
            addCyberSnare(barF + 66150u, 0.38f);
            addRimClick(tmpL, tmpR, barF + 22050u, 0.22f, -0.26f, 1380.0f, 2480.0f);
            addRimClick(tmpL, tmpR, barF + 66150u, 0.24f,  0.26f, 1420.0f, 2560.0f);
        }
        applyCircularStereoDelay(tmpL, tmpR, (size_t)(0.250f * kSr), (size_t)(0.375f * kSr), 0.14f, 3400.0f);

        auto buf = makeBuf(kLoop16);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        for (size_t i = 0; i < kLoop16; ++i) {
            dst[i * 2 + 0] = clamp16(softClip(tmpL[i] * 0.68f) * 24500.0f);
            dst[i * 2 + 1] = clamp16(softClip(tmpR[i] * 0.68f) * 24500.0f);
        }
        bufCyber = std::move(buf);
    });

    // Worker 3: "ink_bgm_drum_boss" (exact 16.000s = 705,600 frames = 32 beats @ EXACT 120.0 BPM!)
    std::thread thDrumBoss([&]() {
        std::vector<float> tmpL(kLoop16, 0.0f), tmpR(kLoop16, 0.0f), ksBuf;
        ksBuf.reserve(1024);
        uint32_t rSham = 0xDE123456u;

        auto addWarGong = [&](size_t startF, float amp) {
            const size_t lenF = (size_t)(1.60f * kSr);
            uint32_t rng = 0x5A7C9E13u ^ (uint32_t)startF;
            Svf shL, shR;
            const float fSh = svfFreq(1800.0f);
            float p1L = 0.0f, p1R = 0.0f, p2L = 0.0f, p2R = 0.0f, p3 = 0.0f, p4 = 0.0f;
            float e1 = 0.36f, e2 = 0.24f, e3 = 0.18f, e4 = 0.14f, eNs = 0.52f;
            const float m1 = std::exp(-1.7f * kInvSr), m2 = std::exp(-2.4f * kInvSr);
            const float m3 = std::exp(-3.2f * kInvSr), m4 = std::exp(-4.8f * kInvSr), mNs = std::exp(-3.8f * kInvSr);
            size_t idx = startF % kLoop16;
            float* pL = tmpL.data();
            float* pR = tmpR.data();
            for (size_t k = 0; k < lenF; ++k) {
                float atk = (k < 220u) ? ((float)k * (1.0f / 220.0f)) : 1.0f;
                float gL = (fastSin(p1L) * e1 + fastSin(p2L) * e2 + fastSin(p3) * e3 + fastSin(p4) * e4 +
                            shL.StepBp(nextNoise(rng), fSh, 0.45f) * eNs * 0.32f) * amp * atk;
                float gR = (fastSin(p1R) * e1 + fastSin(p2R) * e2 + fastSin(p3) * e3 + fastSin(p4) * e4 +
                            shR.StepBp(nextNoise(rng), fSh * 1.05f, 0.45f) * eNs * 0.32f) * amp * atk;
                p1L += 146.83f * kInvSr; p1R += 147.90f * kInvSr;
                p2L += 211.40f * kInvSr; p2R += 209.80f * kInvSr;
                p3  += 318.20f * kInvSr; p4  += 472.50f * kInvSr;
                e1 *= m1; e2 *= m2; e3 *= m3; e4 *= m4; eNs *= mNs;
                pL[idx] += gL;
                pR[idx] += gR;
                if (++idx == kLoop16) idx = 0;
            }
        };
        addWarGong(0u, 0.56f);
        addWarGong((size_t)kMixRate * 8u, 0.62f);

        for (int b = 0; b < 32; ++b) {
            const size_t beatF = (size_t)b * 22050u;
            const int beatInBar = b & 3;
            const int bar = b >> 2;
            if (beatInBar == 0) {
                addOdaiko(tmpL, tmpR, beatF, 0.96f, 126.0f, 42.0f, 0.46f, 0.0f);
            } else if (beatInBar == 2) {
                addOdaiko(tmpL, tmpR, beatF, 0.84f, 120.0f, 45.0f, 0.40f, 0.06f);
            } else {
                addOdaiko(tmpL, tmpR, beatF, 0.72f, 134.0f, 52.0f, 0.32f, (beatInBar == 1) ? -0.14f : 0.14f);
                addRimClick(tmpL, tmpR, beatF, 0.32f, (beatInBar == 1) ? -0.30f : 0.30f, 1480.0f, 2720.0f);
            }
            const float rimPan = ((b & 1) == 0) ? -0.44f : 0.44f;
            addRimClick(tmpL, tmpR, beatF + 11025u, 0.34f, rimPan, 1520.0f, 2860.0f);
            if (beatInBar == 1 || beatInBar == 3) {
                addRimClick(tmpL, tmpR, beatF + 16537u, 0.22f, -rimPan, 1640.0f, 3040.0f);
            }
            static const float kBossRoots[8] = { 73.416f, 73.416f, 87.307f, 97.999f, 73.416f, 65.406f, 97.999f, 110.000f };
            const float bassHz = kBossRoots[bar];
            addCyberBassStep(tmpL, tmpR, beatF, bassHz, 0.22f, (beatInBar == 0) ? 0.30f : 0.24f, 960.0f);
            addCyberBassStep(tmpL, tmpR, beatF + 11025u, bassHz * ((beatInBar == 3) ? 1.5f : 1.0f), 0.19f, 0.19f, 680.0f);
        }
        for (int fillBar : { 3, 7 }) {
            const size_t barF = (size_t)fillBar * (size_t)(kMixRate * 2u);
            const bool isFinalBar = (fillBar == 7);
            for (int s = 0; s < 8; ++s) {
                if (s == 0 || s == 4) continue;
                const size_t subF = barF + 44100u + (size_t)s * 5512u;
                const float ramp = 0.46f + 0.38f * ((float)s / 7.0f) + (isFinalBar ? 0.08f : 0.0f);
                const float fHi = 148.0f - 18.0f * ((float)s / 7.0f);
                addOdaiko(tmpL, tmpR, subF, ramp, fHi, 56.0f, 0.22f, ((s & 1) ? 0.30f : -0.30f));
                addRimClick(tmpL, tmpR, subF, 0.26f + 0.10f * ((float)s / 7.0f), ((s & 1) ? -0.35f : 0.35f), 1560.0f, 2940.0f);
            }
            if (isFinalBar) {
                addOdaiko(tmpL, tmpR, barF + 85443u, 0.64f, 140.0f, 52.0f, 0.18f, 0.0f);
            }
        }
        struct ShamNote { float t; float f; float d; float a; float p; };
        static const ShamNote kBossRiff[] = {
            {  0.000f, 293.66f, 0.42f, 0.32f, -0.22f }, {  0.250f, 293.66f, 0.24f, 0.24f,  0.18f },
            {  0.500f, 349.23f, 0.38f, 0.28f, -0.18f }, {  0.750f, 392.00f, 0.28f, 0.26f,  0.24f },
            {  1.000f, 440.00f, 0.48f, 0.32f, -0.16f }, {  1.500f, 392.00f, 0.28f, 0.25f,  0.20f },
            {  1.750f, 349.23f, 0.24f, 0.24f, -0.14f },
            {  2.000f, 293.66f, 0.42f, 0.32f,  0.22f }, {  2.500f, 587.33f, 0.42f, 0.30f, -0.26f },
            {  2.750f, 523.25f, 0.26f, 0.25f,  0.22f }, {  3.000f, 440.00f, 0.46f, 0.30f, -0.18f },
            {  3.500f, 523.25f, 0.26f, 0.24f,  0.24f }, {  3.750f, 440.00f, 0.24f, 0.25f, -0.16f },
            {  4.000f, 349.23f, 0.44f, 0.30f, -0.24f }, {  4.250f, 349.23f, 0.24f, 0.23f,  0.20f },
            {  4.500f, 440.00f, 0.38f, 0.29f, -0.18f }, {  5.000f, 523.25f, 0.44f, 0.31f,  0.24f },
            {  5.500f, 587.33f, 0.42f, 0.30f, -0.20f },
            {  6.000f, 622.25f, 0.46f, 0.31f,  0.22f }, {  6.500f, 587.33f, 0.40f, 0.29f, -0.22f },
            {  7.000f, 440.00f, 0.32f, 0.30f,  0.16f }, {  7.500f, 587.33f, 0.38f, 0.32f, -0.16f },
            {  8.000f, 587.33f, 0.48f, 0.34f, -0.24f }, {  8.250f, 587.33f, 0.24f, 0.26f,  0.20f },
            {  8.500f, 698.46f, 0.42f, 0.31f, -0.20f }, {  8.750f, 783.99f, 0.26f, 0.28f,  0.26f },
            {  9.000f, 880.00f, 0.52f, 0.34f, -0.18f }, {  9.500f, 783.99f, 0.28f, 0.27f,  0.22f },
            {  9.750f, 698.46f, 0.26f, 0.26f, -0.16f },
            { 10.000f, 523.25f, 0.42f, 0.32f,  0.24f }, { 10.250f, 587.33f, 0.24f, 0.25f, -0.20f },
            { 10.500f, 698.46f, 0.38f, 0.30f,  0.22f }, { 11.000f, 587.33f, 0.42f, 0.31f, -0.24f },
            { 11.500f, 523.25f, 0.26f, 0.26f,  0.20f }, { 11.750f, 440.00f, 0.26f, 0.26f, -0.18f },
            { 12.000f, 392.00f, 0.42f, 0.31f, -0.22f }, { 12.500f, 440.00f, 0.38f, 0.29f,  0.22f },
            { 13.000f, 523.25f, 0.42f, 0.31f, -0.20f }, { 13.500f, 587.33f, 0.42f, 0.32f,  0.24f },
            { 14.000f, 622.25f, 0.42f, 0.32f, -0.24f }, { 14.250f, 587.33f, 0.24f, 0.26f,  0.20f },
            { 14.500f, 523.25f, 0.38f, 0.30f, -0.18f }, { 15.000f, 440.00f, 0.32f, 0.31f,  0.22f },
            { 15.500f, 349.23f, 0.26f, 0.28f, -0.18f }, { 15.750f, 329.63f, 0.24f, 0.28f,  0.18f }
        };
        for (const auto& sn : kBossRiff) {
            addPluckedString(tmpL, tmpR, ksBuf, sn.t, sn.f, sn.d, sn.a, sn.p, 0.68f, 3.6f, 0.38f, rSham);
        }
        applyCircularStereoDelay(tmpL, tmpR, (size_t)(0.185f * kSr), (size_t)(0.250f * kSr), 0.16f, 1900.0f);

        auto buf = makeBuf(kLoop16);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        for (size_t i = 0; i < kLoop16; ++i) {
            dst[i * 2 + 0] = clamp16(softClip(tmpL[i] * 0.54f) * 26500.0f);
            dst[i * 2 + 1] = clamp16(softClip(tmpR[i] * 0.54f) * 26500.0f);
        }
        bufDrumBoss = std::move(buf);
    });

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
        const float invLoop = 1.0f / (float)nLoop;
        float pD = 0.0f, pA = 0.0f, pD5 = 0.0f;
        const float sD = 146.83f * kInvSr, sA = 220.00f * kInvSr, sD5 = 293.66f * kInvSr;
        for (size_t i = 0; i < nGen; ++i) {
            float lfo = 0.62f + 0.38f * fastSin((float)i * invLoop);
            float a = fastAlpha(260.0f + 190.0f * lfo);
            lpL1 += a * (nextNoise(rL) - lpL1);
            lpL2 += a * (lpL1 - lpL2);
            lpR1 += a * (nextNoise(rR) - lpR1);
            lpR2 += a * (lpR1 - lpR2);
            float drone = (fastSin(pD) * 0.06f + fastSin(pA) * 0.045f + fastSin(pD5) * 0.025f) * (0.65f + 0.35f * lfo);
            pD += sD; pA += sA; pD5 += sD5;
            tmpL[i] = lpL2 * 1.45f * (0.60f + 0.40f * lfo) + drone;
            tmpR[i] = lpR2 * 1.45f * (0.60f + 0.40f * (1.0f - 0.35f * lfo)) + drone * 0.94f;
        }
        auto buf = makeBuf(nLoop);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        const float invXf = 1.0f / (float)nXfade;
        for (size_t i = 0; i < nLoop; ++i) {
            float sL = tmpL[i], sR = tmpR[i];
            if (i < nXfade) {
                float w = 0.5f - 0.5f * fastSin((float)i * invXf * 0.5f + 0.25f);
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
        const float aWind = fastAlpha(220.0f);
        const float aHiL = fastAlpha(2350.0f * 1.92f), aLoL = fastAlpha(2350.0f / 1.92f);
        const float aHiR = fastAlpha(2450.0f * 1.92f), aLoR = fastAlpha(2450.0f / 1.92f);
        const float invLoop = 1.0f / (float)nLoop;
        for (size_t i = 0; i < nGen; ++i) {
            float nL = nextNoise(rL), nR = nextNoise(rR);
            hiL += aHiL * (nL - hiL); loL += aLoL * (nL - loL);
            hiR += aHiR * (nR - hiR); loR += aLoR * (nR - loR);
            float rainL = hiL - loL, rainR = hiR - loR;
            wL += aWind * (nL - wL);
            wR += aWind * (nR - wR);
            float gust = 0.78f + 0.22f * fastSin((float)i * invLoop);
            tmpL[i] = (rainL * 0.56f + wL * 1.15f) * gust;
            tmpR[i] = (rainR * 0.56f + wR * 1.15f) * gust;
        }
        auto buf = makeBuf(nLoop);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        const float invXf = 1.0f / (float)nXfade;
        for (size_t i = 0; i < nLoop; ++i) {
            float sL = tmpL[i], sR = tmpR[i];
            if (i < nXfade) {
                float w = 0.5f - 0.5f * fastSin((float)i * invXf * 0.5f + 0.25f);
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

    // Shared circular-wrapped Guqin pluck helper for legacy 8.0s pentatonic music loops (runs on worker thread!)
    std::shared_ptr<SoundBuffer> bufLegacyGuqin, bufLegacyStorm, bufLegacyDrums;
    std::thread thLegacyBgm([&]() {
        auto addGuqinNote = [&](std::vector<float>& bufL, std::vector<float>& bufR, size_t nLoop,
                                float startSec, float freq, float durSec, float amp, float pan, bool harmonic) {
            const size_t startF = (size_t)(startSec * kSr) % nLoop;
            const size_t lenF = (size_t)(durSec * kSr);
            const float gainL = amp * (0.72f - pan * 0.28f);
            const float gainR = amp * (0.72f + pan * 0.28f);
            const float invAtk = 1.0f / (harmonic ? 0.004f : 0.006f);
            const float envMul = std::exp(-(harmonic ? 1.55f : 1.95f) * kInvSr);
            const float h2Mul = std::exp(-(harmonic ? 3.0f : 2.4f) * kInvSr);
            const float h3Mul = std::exp(-4.2f * kInvSr);
            const float h4Mul = std::exp(-6.5f * kInvSr);
            float envDec = 1.0f, e2 = 1.0f, e3 = 1.0f, e4 = 1.0f;
            float ph = 0.0f, vibPh = 0.0f;
            const float fStep = freq * kInvSr;
            const float vibStep = 4.6f * kInvSr;
            size_t idx = startF;
            for (size_t k = 0; k < lenF; ++k) {
                float t = (float)k * kInvSr;
                float atk = (t * invAtk < 1.0f) ? (t * invAtk) : 1.0f;
                float env = atk * envDec;
                float vib = (t > 0.18f) ? (0.0022f * fastSin(vibPh) * std::min(1.0f, (t - 0.18f) * 3.0f)) : 0.0f;
                ph += fStep * (1.0f + vib);
                vibPh += vibStep;
                float sig = 0.0f;
                if (harmonic) {
                    sig = fastSin(ph) * 0.78f + fastSin(ph * 2.0f) * 0.22f * e2;
                } else {
                    sig = fastSin(ph) * 0.62f +
                          fastSin(ph * 2.0f) * 0.26f * e2 +
                          fastSin(ph * 3.0f) * 0.12f * e3 +
                          fastSin(ph * 4.0f) * 0.06f * e4;
                }
                envDec *= envMul; e2 *= h2Mul; e3 *= h3Mul; e4 *= h4Mul;
                bufL[idx] += sig * env * gainL;
                bufR[idx] += sig * env * gainR;
                if (++idx == nLoop) idx = 0;
            }
        };

        auto addXiaoPhrase = [&](std::vector<float>& bufL, std::vector<float>& bufR, size_t nLoop,
                                 float startSec, float freq, float durSec, float amp, float pan, uint32_t& rng) {
            const size_t startF = (size_t)(startSec * kSr) % nLoop;
            const size_t lenF = (size_t)(durSec * kSr);
            const float invLen = 1.0f / (float)std::max<size_t>(1, lenF);
            const float gainL = amp * (0.68f - pan * 0.26f);
            const float gainR = amp * (0.68f + pan * 0.26f);
            const float aHi = fastAlpha(std::min(16000.0f, freq * 2.0f * 1.94f));
            const float aLo = fastAlpha(std::max(40.0f, (freq * 2.0f) / 1.94f));
            float hi = 0.0f, lo = 0.0f, ph = 0.0f, vibPh = 0.0f;
            const float fStep = freq * kInvSr;
            const float vibStep = 4.8f * kInvSr;
            size_t idx = startF;
            for (size_t k = 0; k < lenF; ++k) {
                float t = (float)k * kInvSr;
                float u = (float)k * invLen;
                float uIn = std::min(1.0f, u * 4.5454545f);
                float uOut = std::min(1.0f, (1.0f - u) * 3.3333333f);
                float env = fastSin(uIn * 0.25f) * fastSin(uOut * 0.25f);
                float vib = 0.0045f * fastSin(vibPh) * std::min(1.0f, t * 2.0f);
                float glide = (t < 0.08f) ? (1.0f - 0.025f * (1.0f - t * 12.5f)) : 1.0f;
                ph += fStep * glide * (1.0f + vib);
                vibPh += vibStep;
                float x = nextNoise(rng);
                hi += aHi * (x - hi);
                lo += aLo * (x - lo);
                float breath = (hi - lo) * 0.22f;
                float flute = fastSin(ph) * 0.68f + fastSin(ph * 2.0f) * 0.14f + breath;
                bufL[idx] += flute * env * gainL;
                bufR[idx] += flute * env * gainR;
                if (++idx == nLoop) idx = 0;
            }
        };

        // 16. "ink_bgm_guqin" (exact 8.0s = 352800 frames seamless loop)
        {
            const size_t nLoop = (size_t)(kSr * 8.0f);
            std::vector<float> tmpL(nLoop, 0.0f), tmpR(nLoop, 0.0f);
            uint32_t rL = 0x1E2D3C4Bu, rR = 0x4B3C2D1Eu, rXiao = 0x62738495u;
            float lpL1 = 0, lpL2 = 0, lpR1 = 0, lpR2 = 0;
            const float invLoop = 1.0f / (float)nLoop;
            for (size_t i = 0; i < nLoop; ++i) {
                float lfo = 0.60f + 0.40f * fastSin((float)i * invLoop);
                float a = fastAlpha(240.0f + 160.0f * lfo);
                lpL1 += a * (nextNoise(rL) - lpL1); lpL2 += a * (lpL1 - lpL2);
                lpR1 += a * (nextNoise(rR) - lpR1); lpR2 += a * (lpR1 - lpR2);
                tmpL[i] += lpL2 * 0.48f * (0.65f + 0.35f * lfo);
                tmpR[i] += lpR2 * 0.48f * (0.65f + 0.35f * (1.0f - 0.30f * lfo));
            }
            addXiaoPhrase(tmpL, tmpR, nLoop, 0.25f, 293.66f, 2.60f, 0.14f, -0.22f, rXiao);
            addXiaoPhrase(tmpL, tmpR, nLoop, 3.10f, 440.00f, 2.20f, 0.13f,  0.24f, rXiao);
            addXiaoPhrase(tmpL, tmpR, nLoop, 5.55f, 329.63f, 2.25f, 0.12f, -0.15f, rXiao);
            struct PluckNote { float t; float f; float d; float a; float p; bool h; };
            static const PluckNote kGuqinSeq[] = {
                { 0.00f, 293.66f, 2.8f, 0.28f, -0.35f, false }, { 0.75f, 440.00f, 2.5f, 0.20f,  0.30f, true  },
                { 1.50f, 329.63f, 2.4f, 0.22f, -0.15f, false }, { 2.15f, 392.00f, 2.6f, 0.24f,  0.20f, false },
                { 3.00f, 587.33f, 3.0f, 0.21f, -0.25f, true  }, { 3.65f, 493.88f, 2.2f, 0.20f,  0.35f, false },
                { 4.30f, 440.00f, 2.8f, 0.26f, -0.10f, false }, { 5.00f, 659.25f, 2.6f, 0.18f,  0.28f, true  },
                { 5.85f, 392.00f, 2.4f, 0.23f, -0.32f, false }, { 6.50f, 880.00f, 2.4f, 0.15f,  0.18f, true  },
                { 7.10f, 329.63f, 2.2f, 0.21f, -0.18f, false }
            };
            for (const auto& nt : kGuqinSeq) addGuqinNote(tmpL, tmpR, nLoop, nt.t, nt.f, nt.d, nt.a, nt.p, nt.h);
            auto buf = makeBuf(nLoop);
            int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
            for (size_t i = 0; i < nLoop; ++i) {
                dst[i * 2 + 0] = clamp16(tmpL[i] * 20000.0f);
                dst[i * 2 + 1] = clamp16(tmpR[i] * 20000.0f);
            }
            bufLegacyGuqin = std::move(buf);
        }

        // 17. "ink_bgm_storm" (exact 8.0s = 352800 frames seamless loop)
        {
            const size_t nLoop = (size_t)(kSr * 8.0f);
            std::vector<float> tmpL(nLoop, 0.0f), tmpR(nLoop, 0.0f);
            uint32_t rL = 0x7A6B5C4Du, rR = 0x4D5C6B7Au, rXiao = 0x8F7E6D5Cu;
            float hiL = 0, loL = 0, hiR = 0, loR = 0, wL = 0, wR = 0;
            const float aWind = fastAlpha(210.0f);
            const float aHiL = fastAlpha(2250.0f * 1.92f), aLoL = fastAlpha(2250.0f / 1.92f);
            const float aHiR = fastAlpha(2380.0f * 1.92f), aLoR = fastAlpha(2380.0f / 1.92f);
            const float invLoop = 1.0f / (float)nLoop;
            float phD = 0.0f, phA = 0.0f;
            const float sD = 146.83f * kInvSr, sA = 220.00f * kInvSr;
            for (size_t i = 0; i < nLoop; ++i) {
                float uLoop = (float)i * invLoop;
                float nL = nextNoise(rL), nR = nextNoise(rR);
                hiL += aHiL * (nL - hiL); loL += aLoL * (nL - loL);
                hiR += aHiR * (nR - hiR); loR += aLoR * (nR - loR);
                float rainL = hiL - loL, rainR = hiR - loR;
                wL += aWind * (nL - wL); wR += aWind * (nR - wR);
                float gust = 0.78f + 0.22f * fastSin(uLoop);
                float drone = (fastSin(phD) * 0.055f + fastSin(phA) * 0.038f) * (0.72f + 0.28f * fastSin(uLoop * 2.0f));
                phD += sD; phA += sA;
                tmpL[i] += (rainL * 0.26f + wL * 0.44f) * gust + drone;
                tmpR[i] += (rainR * 0.26f + wR * 0.44f) * gust + drone * 0.94f;
            }
            addXiaoPhrase(tmpL, tmpR, nLoop, 0.40f, 220.00f, 3.10f, 0.14f, -0.25f, rXiao);
            addXiaoPhrase(tmpL, tmpR, nLoop, 4.20f, 164.81f, 3.20f, 0.14f,  0.22f, rXiao);
            struct BassNote { float t; float f; float d; float a; float p; bool h; };
            static const BassNote kStormSeq[] = {
                { 0.00f, 146.83f, 3.2f, 0.34f, -0.20f, false }, { 1.00f, 220.00f, 2.4f, 0.22f,  0.28f, false },
                { 2.00f, 293.66f, 2.8f, 0.20f, -0.32f, true  }, { 3.00f, 196.00f, 2.6f, 0.26f,  0.18f, false },
                { 4.00f, 146.83f, 3.0f, 0.35f,  0.20f, false }, { 5.25f, 329.63f, 2.4f, 0.18f, -0.28f, true  },
                { 6.00f, 220.00f, 2.5f, 0.25f,  0.30f, false }, { 7.00f, 440.00f, 2.2f, 0.15f, -0.18f, true  }
            };
            for (const auto& nt : kStormSeq) addGuqinNote(tmpL, tmpR, nLoop, nt.t, nt.f, nt.d, nt.a, nt.p, nt.h);
            auto buf = makeBuf(nLoop);
            int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
            for (size_t i = 0; i < nLoop; ++i) {
                dst[i * 2 + 0] = clamp16(tmpL[i] * 20000.0f);
                dst[i * 2 + 1] = clamp16(tmpR[i] * 20000.0f);
            }
            bufLegacyStorm = std::move(buf);
        }

        // 18. "ink_bgm_drums" (exact 8.0s = 352800 frames, 120 BPM = 16 beats)
        {
            const size_t nLoop = (size_t)(kSr * 8.0f);
            std::vector<float> tmpL(nLoop, 0.0f), tmpR(nLoop, 0.0f);
            auto addTaiko = [&](float startSec, float accent) {
                const size_t startF = (size_t)(startSec * kSr) % nLoop;
                const size_t lenF = (size_t)(0.42f * kSr);
                float ph = 0.0f;
                uint32_t rng = 0x51A2B3C4u ^ (uint32_t)(startSec * 1000.0f);
                float lp = 0.0f;
                const float a = fastAlpha(360.0f);
                const float bodyMul = std::exp(-9.5f * kInvSr);
                const float slapMul = std::exp(-58.0f * kInvSr);
                const float fMul = std::pow(52.0f / 115.0f, 1.9f / (float)lenF);
                float freqCur = 115.0f, bodyEnv = 0.72f, slapEnv = 0.65f;
                size_t idx = startF;
                for (size_t k = 0; k < lenF; ++k) {
                    ph += freqCur * kInvSr;
                    if (freqCur > 52.0f) freqCur *= fMul;
                    lp += a * (nextNoise(rng) - lp);
                    float sig = (fastSin(ph) * bodyEnv + lp * slapEnv) * accent;
                    bodyEnv *= bodyMul;
                    slapEnv *= slapMul;
                    tmpL[idx] += sig;
                    tmpR[idx] += sig * 0.96f;
                    if (++idx == nLoop) idx = 0;
                }
            };
            auto addClapper = [&](float startSec, float accent, float pan) {
                const size_t startF = (size_t)(startSec * kSr) % nLoop;
                const size_t lenF = (size_t)(0.09f * kSr);
                const float gL = accent * (0.68f - pan * 0.30f);
                const float gR = accent * (0.68f + pan * 0.30f);
                const float eMul = std::exp(-52.0f * kInvSr);
                float envDec = 1.0f, p1 = 0.0f, p2 = 0.0f;
                const float s1 = 980.0f * kInvSr, s2 = 1480.0f * kInvSr;
                size_t idx = startF;
                for (size_t k = 0; k < lenF; ++k) {
                    float t = (float)k * kInvSr;
                    float env = std::min(1.0f, t * 666.6667f) * envDec;
                    float sig = (fastSin(p1) * 0.65f + fastSin(p2) * 0.45f) * env;
                    p1 += s1; p2 += s2; envDec *= eMul;
                    tmpL[idx] += sig * gL;
                    tmpR[idx] += sig * gR;
                    if (++idx == nLoop) idx = 0;
                }
            };
            auto addSynthSubNote = [&](float startSec, float freq, float durSec, float amp) {
                const size_t startF = (size_t)(startSec * kSr) % nLoop;
                const size_t lenF = (size_t)(durSec * kSr);
                float ph = 0.0f, lp = 0.0f;
                const float a = fastAlpha(260.0f);
                const float eMul = std::exp(-9.0f * kInvSr);
                const float fStep = freq * kInvSr;
                float envDec = amp;
                size_t idx = startF;
                for (size_t k = 0; k < lenF; ++k) {
                    float t = (float)k * kInvSr;
                    ph += fStep;
                    if (ph >= 1.0f) ph -= 1.0f;
                    float saw = ph * 2.0f - 1.0f;
                    lp += a * (saw - lp);
                    float env = std::min(1.0f, t * 166.6667f) * envDec;
                    float sig = (lp * 0.55f + fastSin(ph) * 0.45f) * env;
                    envDec *= eMul;
                    tmpL[idx] += sig;
                    tmpR[idx] += sig;
                    if (++idx == nLoop) idx = 0;
                }
            };
            for (int bar = 0; bar < 4; ++bar) {
                float base = (float)bar * 2.0f;
                addTaiko(base + 0.00f, 0.78f);
                addTaiko(base + 0.75f, 0.44f);
                addTaiko(base + 1.00f, 0.66f);
                addTaiko(base + 1.50f, 0.50f);
                if (bar == 1 || bar == 3) {
                    addTaiko(base + 1.75f, 0.58f);
                    if (bar == 3) addTaiko(base + 1.875f, 0.46f);
                }
                addClapper(base + 0.50f, 0.24f, -0.35f);
                addClapper(base + 1.25f, 0.20f,  0.35f);
                addClapper(base + 1.50f, 0.26f, -0.20f);
                const float rootFreq = (bar == 2) ? 55.00f : ((bar == 3) ? 49.00f : 73.42f);
                for (int st = 0; st < 8; ++st) {
                    float stepAccent = (st == 0 || st == 4) ? 0.24f : ((st & 1) ? 0.14f : 0.18f);
                    addSynthSubNote(base + (float)st * 0.25f, rootFreq, 0.23f, stepAccent);
                }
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
            bufLegacyDrums = std::move(buf);
        }
    });

    // =========================================================================
    // WAVE 2 STUDIO PROCEDURAL FOLEY, COMBAT SFX & PHASE-LOCKED 16s ADAPTIVE BGM
    // =========================================================================

    auto applyTailFade = [](float u) -> float {
        return (u > 0.88f) ? (0.5f + 0.5f * std::cos(kPi * ((u - 0.88f) / 0.12f))) : 1.0f;
    };

    // --- 19. MATERIAL-DIFFERENTIATED SURFACE FOLEY BANKS (20 SFX) ---

    // 19a. Wood / Bamboo: ink_step_wood_0, ink_step_wood_1, ink_land_wood
    {
        auto genWoodStep = [&](const char* id, uint32_t seed, float f1, float f2, float fRattle) {
            const size_t n = (size_t)(kSr * 0.095f);
            auto buf = makeBuf(n);
            int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
            uint32_t rL = seed, rR = seed ^ 0x9E3779B9u;
            Svf svfL, svfR;
            const float fTap = svfFreq(1550.0f);
            const float fBody = svfFreq(f1 * 1.15f);
            Svf bodyL, bodyR;
            float p1 = 0.0f, p2 = 0.0f, pR = 0.0f;
            float e1 = 0.52f, e2 = 0.34f, eTap = 0.95f, eRat = 0.24f;
            const float m1 = std::exp(-38.0f * kInvSr);
            const float m2 = std::exp(-56.0f * kInvSr);
            const float mTap = std::exp(-92.0f * kInvSr);
            const float mRat = std::exp(-48.0f * kInvSr);
            const size_t ratOff = (size_t)(0.009f * kSr);
            for (size_t i = 0; i < n; ++i) {
                float u = (float)i / (float)n;
                float atk = std::min(1.0f, (float)i / (0.0022f * kSr));
                float fade = applyTailFade(u);
                float nL = nextNoise(rL), nR = nextNoise(rR);
                float tapL = svfL.StepBp(nL, fTap, 0.55f) * eTap;
                float tapR = svfR.StepBp(nR, fTap * 1.03f, 0.55f) * eTap;
                float cavL = bodyL.StepBp(nL, fBody, 0.28f) * e1 * 0.65f;
                float cavR = bodyR.StepBp(nR, fBody * 1.02f, 0.28f) * e1 * 0.65f;
                float wood = fastSin(p1) * e1 + fastSin(p2) * e2;
                float ratL = 0.0f, ratR = 0.0f;
                if (i >= ratOff) {
                    float rs = fastSin(pR) * eRat;
                    ratL = rs * 0.65f;
                    ratR = rs * 1.15f;
                    pR += fRattle * kInvSr;
                    eRat *= mRat;
                }
                p1 += f1 * kInvSr; p2 += f2 * kInvSr;
                e1 *= m1; e2 *= m2; eTap *= mTap;
                float sL = softClip((wood * 0.92f + cavL + tapL * 0.42f + ratL) * atk * fade);
                float sR = softClip((wood * 1.02f + cavR + tapR * 0.42f + ratR) * atk * fade);
                dst[i * 2 + 0] = clamp16(sL * 23500.0f);
                dst[i * 2 + 1] = clamp16(sR * 23500.0f);
            }
            store(id, std::move(buf));
        };
        genWoodStep("ink_step_wood_0", 0x24A19C01u, 245.0f, 520.0f, 920.0f);
        genWoodStep("ink_step_wood_1", 0x57B20D33u, 278.0f, 588.0f, 1040.0f);

        // ink_land_wood (~0.19s): hollow bridge plank knock + staggered bamboo rattle
        const size_t n = (size_t)(kSr * 0.19f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x61C88647u, rR = 0x85EBCA6Bu;
        Svf tapL, tapR;
        const float fTap = svfFreq(1150.0f);
        float pSub = 0.0f, pW1 = 0.0f, pW2 = 0.0f, pB1 = 0.0f, pB2 = 0.0f;
        float fSub = 158.0f;
        const float fSubMul = std::pow(88.0f / 158.0f, 1.0f / (float)n);
        float eSub = 0.62f, eW1 = 0.44f, eW2 = 0.28f, eTap = 0.85f, eB1 = 0.30f, eB2 = 0.22f;
        const float mSub = std::exp(-21.0f * kInvSr), mW1 = std::exp(-28.0f * kInvSr);
        const float mW2 = std::exp(-42.0f * kInvSr), mTap = std::exp(-64.0f * kInvSr);
        const float mB1 = std::exp(-44.0f * kInvSr), mB2 = std::exp(-52.0f * kInvSr);
        const size_t b1Off = (size_t)(0.022f * kSr), b2Off = (size_t)(0.052f * kSr);
        for (size_t i = 0; i < n; ++i) {
            float u = (float)i / (float)n;
            float atk = std::min(1.0f, (float)i / (0.0025f * kSr));
            float fade = applyTailFade(u);
            float tL = tapL.StepBp(nextNoise(rL), fTap, 0.50f) * eTap;
            float tR = tapR.StepBp(nextNoise(rR), fTap * 1.04f, 0.50f) * eTap;
            float body = fastSin(pSub) * eSub + fastSin(pW1) * eW1 + fastSin(pW2) * eW2;
            float ratL = 0.0f, ratR = 0.0f;
            if (i >= b1Off) {
                float s = fastSin(pB1) * eB1;
                ratL += s * 1.15f; ratR += s * 0.68f;
                pB1 += 680.0f * kInvSr; eB1 *= mB1;
            }
            if (i >= b2Off) {
                float s = fastSin(pB2) * eB2;
                ratL += s * 0.65f; ratR += s * 1.18f;
                pB2 += 845.0f * kInvSr; eB2 *= mB2;
            }
            pSub += fSub * kInvSr; fSub *= fSubMul;
            pW1 += 232.0f * kInvSr; pW2 += 474.0f * kInvSr;
            eSub *= mSub; eW1 *= mW1; eW2 *= mW2; eTap *= mTap;
            float sL = softClip((body + tL * 0.45f + ratL) * atk * fade);
            float sR = softClip((body * 0.96f + tR * 0.45f + ratR) * atk * fade);
            dst[i * 2 + 0] = clamp16(sL * 26000.0f);
            dst[i * 2 + 1] = clamp16(sR * 26000.0f);
        }
        store("ink_land_wood", std::move(buf));
    }

    // 19b. Wet Stone / Rain: ink_step_wet_0, ink_step_wet_1, ink_land_wet, ink_water_splash
    {
        auto genWetStep = [&](const char* id, uint32_t seed, float tapHz, float splHz, float b0, float b1) {
            const size_t n = (size_t)(kSr * 0.115f);
            auto buf = makeBuf(n);
            int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
            uint32_t rL = seed, rR = seed ^ 0xA5A55A5Au;
            Svf hpL, hpR, bpL, bpR;
            const float fHp = svfFreq(2600.0f);
            const float fBp = svfFreq(splHz);
            float pTap = 0.0f, pBub = 0.0f;
            float eTap = 0.40f, eSpl = 0.92f;
            const float mTap = std::exp(-64.0f * kInvSr);
            const float mSpl = std::exp(-29.0f * kInvSr);
            const size_t bOff = (size_t)(0.012f * kSr);
            const size_t bLen = (size_t)(0.042f * kSr);
            for (size_t i = 0; i < n; ++i) {
                float u = (float)i / (float)n;
                float atk = std::min(1.0f, (float)i / (0.002f * kSr));
                float fade = applyTailFade(u);
                float nL = nextNoise(rL), nR = nextNoise(rR);
                float spL = (hpL.StepHp(nL, fHp, 0.72f) * 0.48f + bpL.StepBp(nL, fBp, 0.55f) * 0.72f) * eSpl;
                float spR = (hpR.StepHp(nR, fHp * 1.04f, 0.72f) * 0.48f + bpR.StepBp(nR, fBp * 1.05f, 0.55f) * 0.72f) * eSpl;
                float stone = fastSin(pTap) * eTap;
                float bub = 0.0f;
                if (i >= bOff && i < bOff + bLen) {
                    float bu = (float)(i - bOff) / (float)bLen;
                    float bEnv = fastSin(bu * 0.5f) * (1.0f - bu * 0.35f) * 0.24f;
                    pBub += (b0 + (b1 - b0) * bu) * kInvSr;
                    bub = fastSin(pBub) * bEnv;
                }
                pTap += tapHz * kInvSr;
                eTap *= mTap; eSpl *= mSpl;
                float sL = softClip((stone + spL * 0.78f + bub * 1.10f) * atk * fade);
                float sR = softClip((stone * 0.95f + spR * 0.78f + bub * 0.85f) * atk * fade);
                dst[i * 2 + 0] = clamp16(sL * 23000.0f);
                dst[i * 2 + 1] = clamp16(sR * 23000.0f);
            }
            store(id, std::move(buf));
        };
        genWetStep("ink_step_wet_0", 0x1A2B3C4Du, 370.0f, 3600.0f, 620.0f, 1180.0f);
        genWetStep("ink_step_wet_1", 0x4D3C2B1Au, 422.0f, 4150.0f, 740.0f, 1340.0f);

        // ink_land_wet (~0.24s): heavy wet stone impact + bursting puddle spray + twin droplets
        {
            const size_t n = (size_t)(kSr * 0.24f);
            auto buf = makeBuf(n);
            int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
            uint32_t rL = 0x3C6EF372u, rR = 0xBB67AE85u;
            Svf hpL, hpR, bpL, bpR;
            const float fHp = svfFreq(2800.0f);
            float pSub = 0.0f, fSub = 138.0f;
            const float fSubMul = std::pow(56.0f / 138.0f, 1.0f / (float)n);
            float eSub = 0.62f, eSpray = 1.05f;
            const float mSub = std::exp(-20.0f * kInvSr), mSpray = std::exp(-13.5f * kInvSr);
            float pD1 = 0.0f, pD2 = 0.0f;
            const size_t d1Off = (size_t)(0.025f * kSr), d1Len = (size_t)(0.048f * kSr);
            const size_t d2Off = (size_t)(0.068f * kSr), d2Len = (size_t)(0.052f * kSr);
            for (size_t i = 0; i < n; ++i) {
                float u = (float)i / (float)n;
                float atk = std::min(1.0f, (float)i / (0.0025f * kSr));
                float fade = applyTailFade(u);
                float nL = nextNoise(rL), nR = nextNoise(rR);
                float fSweep = svfFreq(4400.0f - 2200.0f * u);
                float spL = (hpL.StepHp(nL, fHp, 0.72f) * 0.42f + bpL.StepBp(nL, fSweep, 0.58f) * 0.78f) * eSpray;
                float spR = (hpR.StepHp(nR, fHp * 1.04f, 0.72f) * 0.42f + bpR.StepBp(nR, fSweep * 1.05f, 0.58f) * 0.78f) * eSpray;
                float thud = fastSin(pSub) * eSub;
                float dropL = 0.0f, dropR = 0.0f;
                if (i >= d1Off && i < d1Off + d1Len) {
                    float du = (float)(i - d1Off) / (float)d1Len;
                    pD1 += (540.0f + 780.0f * du) * kInvSr;
                    float ds = fastSin(pD1) * fastSin(du * 0.5f) * 0.24f;
                    dropL += ds * 1.20f; dropR += ds * 0.70f;
                }
                if (i >= d2Off && i < d2Off + d2Len) {
                    float du = (float)(i - d2Off) / (float)d2Len;
                    pD2 += (720.0f + 920.0f * du) * kInvSr;
                    float ds = fastSin(pD2) * fastSin(du * 0.5f) * 0.20f;
                    dropL += ds * 0.68f; dropR += ds * 1.22f;
                }
                pSub += fSub * kInvSr; fSub *= fSubMul;
                eSub *= mSub; eSpray *= mSpray;
                float sL = softClip((thud + spL * 0.76f + dropL) * atk * fade);
                float sR = softClip((thud + spR * 0.76f + dropR) * atk * fade);
                dst[i * 2 + 0] = clamp16(sL * 25500.0f);
                dst[i * 2 + 1] = clamp16(sR * 25500.0f);
            }
            store("ink_land_wet", std::move(buf));
        }

        // ink_water_splash (~0.38s): plunging cavity ker-plunk + stereo airy splash cascade + 4 sparkling droplets
        {
            const size_t n = (size_t)(kSr * 0.38f);
            auto buf = makeBuf(n);
            int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
            uint32_t rL = 0x510E527Fu, rR = 0x9B05688Cu;
            Svf hpL, hpR, bpL, bpR;
            const float fHp = svfFreq(2200.0f);
            float pPlunge = 0.0f, fPlunge = 185.0f;
            const float fPlungeMul = std::pow(72.0f / 185.0f, 1.0f / (0.12f * kSr));
            float ePlunge = 0.62f, eCasc = 1.15f;
            const float mPlunge = std::exp(-24.0f * kInvSr), mCasc = std::exp(-7.8f * kInvSr);
            struct Drop { size_t off; size_t len; float f0; float f1; float pan; float amp; float ph; };
            Drop drops[4] = {
                { (size_t)(0.026f * kSr), (size_t)(0.055f * kSr), 380.0f, 1050.0f, -0.45f, 0.28f, 0.0f },
                { (size_t)(0.072f * kSr), (size_t)(0.050f * kSr), 540.0f, 1380.0f,  0.42f, 0.24f, 0.0f },
                { (size_t)(0.128f * kSr), (size_t)(0.048f * kSr), 680.0f, 1620.0f, -0.30f, 0.19f, 0.0f },
                { (size_t)(0.192f * kSr), (size_t)(0.045f * kSr), 840.0f, 1920.0f,  0.35f, 0.15f, 0.0f }
            };
            for (size_t i = 0; i < n; ++i) {
                float u = (float)i / (float)n;
                float atk = std::min(1.0f, (float)i / (0.004f * kSr));
                float fade = applyTailFade(u);
                float nL = nextNoise(rL), nR = nextNoise(rR);
                float arch = std::sin(kPi * std::min(1.0f, u * 1.45f));
                float fSweep = svfFreq(1600.0f + 2900.0f * arch);
                float ripple = 0.82f + 0.18f * fastSin(u * 11.0f);
                float spL = (hpL.StepHp(nL, fHp, 0.70f) * 0.46f + bpL.StepBp(nL, fSweep, 0.56f) * 0.72f) * eCasc * ripple;
                float spR = (hpR.StepHp(nR, fHp * 1.05f, 0.70f) * 0.46f + bpR.StepBp(nR, fSweep * 1.04f, 0.56f) * 0.72f) * eCasc * ripple;
                float plunge = fastSin(pPlunge) * ePlunge;
                pPlunge += fPlunge * kInvSr;
                if (fPlunge > 72.0f) fPlunge *= fPlungeMul;
                ePlunge *= mPlunge; eCasc *= mCasc;
                float dL = 0.0f, dR = 0.0f;
                for (int d = 0; d < 4; ++d) {
                    if (i >= drops[d].off && i < drops[d].off + drops[d].len) {
                        float du = (float)(i - drops[d].off) / (float)drops[d].len;
                        drops[d].ph += (drops[d].f0 + (drops[d].f1 - drops[d].f0) * du) * kInvSr;
                        float s = fastSin(drops[d].ph) * fastSin(du * 0.5f) * drops[d].amp;
                        dL += s * (1.0f - drops[d].pan * 0.45f);
                        dR += s * (1.0f + drops[d].pan * 0.45f);
                    }
                }
                float sL = softClip((plunge + spL * 0.68f + dL) * atk * fade);
                float sR = softClip((plunge + spR * 0.68f + dR) * atk * fade);
                dst[i * 2 + 0] = clamp16(sL * 25500.0f);
                dst[i * 2 + 1] = clamp16(sR * 25500.0f);
            }
            store("ink_water_splash", std::move(buf));
        }
    }

    // 19c. Forged Metal / Basalt: ink_step_metal_0, ink_step_metal_1, ink_land_metal
    {
        auto genMetalStep = [&](const char* id, uint32_t seed, float baseHz) {
            const size_t n = (size_t)(kSr * 0.12f);
            auto buf = makeBuf(n);
            int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
            uint32_t rL = seed, rR = seed ^ 0x6A09E667u;
            Svf clkL, clkR;
            const float fClk = svfFreq(3900.0f);
            float pLo = 0.0f, p1L = 0.0f, p1R = 0.0f, p2L = 0.0f, p2R = 0.0f, p3 = 0.0f;
            const float sLo = (baseHz * 0.27f) * kInvSr;
            const float s1L = baseHz * kInvSr, s1R = (baseHz + 6.5f) * kInvSr;
            const float s2L = (baseHz * 1.73f) * kInvSr, s2R = (baseHz * 1.73f - 8.0f) * kInvSr;
            const float s3 = (baseHz * 2.68f) * kInvSr;
            float eLo = 0.34f, e1 = 0.36f, e2 = 0.24f, e3 = 0.16f, eClk = 0.92f;
            const float mLo = std::exp(-24.0f * kInvSr), m1 = std::exp(-34.0f * kInvSr);
            const float m2 = std::exp(-48.0f * kInvSr), m3 = std::exp(-68.0f * kInvSr);
            const float mClk = std::exp(-125.0f * kInvSr);
            for (size_t i = 0; i < n; ++i) {
                float u = (float)i / (float)n;
                float atk = std::min(1.0f, (float)i / (0.0012f * kSr));
                float fade = applyTailFade(u);
                float cL = clkL.StepBp(nextNoise(rL), fClk, 0.45f) * eClk;
                float cR = clkR.StepBp(nextNoise(rR), fClk * 1.03f, 0.45f) * eClk;
                float ring = fastSin(pLo) * eLo;
                float mL = fastSin(p1L) * e1 + fastSin(p2L) * e2 + fastSin(p3) * e3;
                float mR = fastSin(p1R) * e1 + fastSin(p2R) * e2 + fastSin(p3) * e3;
                pLo += sLo; p1L += s1L; p1R += s1R; p2L += s2L; p2R += s2R; p3 += s3;
                eLo *= mLo; e1 *= m1; e2 *= m2; e3 *= m3; eClk *= mClk;
                float sL = softClip((ring + mL + cL * 0.50f) * atk * fade);
                float sR = softClip((ring + mR + cR * 0.50f) * atk * fade);
                dst[i * 2 + 0] = clamp16(sL * 23500.0f);
                dst[i * 2 + 1] = clamp16(sR * 23500.0f);
            }
            store(id, std::move(buf));
        };
        genMetalStep("ink_step_metal_0", 0x31415926u, 760.0f);
        genMetalStep("ink_step_metal_1", 0x27182818u, 835.0f);

        // ink_land_metal (~0.26s): heavy iron plate clang + damped low iron ring
        const size_t n = (size_t)(kSr * 0.26f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0xC1059ED8u, rR = 0x367CD507u;
        Svf clkL, clkR;
        const float fClk = svfFreq(3200.0f);
        float pSub = 0.0f, fSub = 158.0f;
        const float fSubMul = std::pow(74.0f / 158.0f, 1.0f / (0.16f * kSr));
        float pRingL = 0.0f, pRingR = 0.0f, pM1L = 0.0f, pM1R = 0.0f, pM2L = 0.0f, pM2R = 0.0f, pM3 = 0.0f;
        float eSub = 0.56f, eRing = 0.34f, eM1 = 0.32f, eM2 = 0.22f, eM3 = 0.14f, eClk = 0.95f;
        const float mSub = std::exp(-18.0f * kInvSr), mRing = std::exp(-11.5f * kInvSr);
        const float mM1 = std::exp(-19.0f * kInvSr), mM2 = std::exp(-27.0f * kInvSr);
        const float mM3 = std::exp(-42.0f * kInvSr), mClk = std::exp(-85.0f * kInvSr);
        for (size_t i = 0; i < n; ++i) {
            float u = (float)i / (float)n;
            float atk = std::min(1.0f, (float)i / (0.0015f * kSr));
            float fade = applyTailFade(u);
            float cL = clkL.StepBp(nextNoise(rL), fClk, 0.48f) * eClk;
            float cR = clkR.StepBp(nextNoise(rR), fClk * 1.03f, 0.48f) * eClk;
            float thud = fastSin(pSub) * eSub;
            float r1L = fastSin(pRingL) * eRing + fastSin(pM1L) * eM1 + fastSin(pM2L) * eM2 + fastSin(pM3) * eM3;
            float r1R = fastSin(pRingR) * eRing + fastSin(pM1R) * eM1 + fastSin(pM2R) * eM2 + fastSin(pM3) * eM3;
            pSub += fSub * kInvSr; if (fSub > 74.0f) fSub *= fSubMul;
            pRingL += 188.0f * kInvSr; pRingR += 191.2f * kInvSr;
            pM1L += 745.0f * kInvSr; pM1R += 752.0f * kInvSr;
            pM2L += 1290.0f * kInvSr; pM2R += 1281.0f * kInvSr;
            pM3 += 2180.0f * kInvSr;
            eSub *= mSub; eRing *= mRing; eM1 *= mM1; eM2 *= mM2; eM3 *= mM3; eClk *= mClk;
            float sL = softClip((thud + r1L + cL * 0.52f) * atk * fade);
            float sR = softClip((thud + r1R + cR * 0.52f) * atk * fade);
            dst[i * 2 + 0] = clamp16(sL * 25500.0f);
            dst[i * 2 + 1] = clamp16(sR * 25500.0f);
        }
        store("ink_land_metal", std::move(buf));
    }

    // 19d. Ice / Polished Marble: ink_step_ice_0, ink_step_ice_1, ink_land_ice
    {
        auto genIceStep = [&](const char* id, uint32_t seed, float chimeHz) {
            const size_t n = (size_t)(kSr * 0.11f);
            auto buf = makeBuf(n);
            int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
            uint32_t rL = seed, rR = seed ^ 0x1F83D9ABu;
            Svf hpL, hpR;
            const float fHp = svfFreq(4200.0f);
            float pHeel = 0.0f, p1L = 0.0f, p1R = 0.0f, p2L = 0.0f, p2R = 0.0f, p3 = 0.0f;
            float eHeel = 0.28f, e1 = 0.34f, e2 = 0.22f, e3 = 0.13f, eCr = 0.72f;
            const float mHeel = std::exp(-68.0f * kInvSr), m1 = std::exp(-34.0f * kInvSr);
            const float m2 = std::exp(-46.0f * kInvSr), m3 = std::exp(-62.0f * kInvSr);
            const float mCr = std::exp(-44.0f * kInvSr);
            for (size_t i = 0; i < n; ++i) {
                float u = (float)i / (float)n;
                float atk = std::min(1.0f, (float)i / (0.0012f * kSr));
                float fade = applyTailFade(u);
                float gran = 0.65f + 0.35f * fastSin(u * 13.0f);
                float crL = hpL.StepHp(nextNoise(rL), fHp, 0.68f) * eCr * gran;
                float crR = hpR.StepHp(nextNoise(rR), fHp * 1.05f, 0.68f) * eCr * gran;
                float heel = fastSin(pHeel) * eHeel;
                float glL = fastSin(p1L) * e1 + fastSin(p2L) * e2 + fastSin(p3) * e3;
                float glR = fastSin(p1R) * e1 + fastSin(p2R) * e2 + fastSin(p3) * e3;
                pHeel += 490.0f * kInvSr;
                p1L += chimeHz * kInvSr; p1R += (chimeHz + 8.5f) * kInvSr;
                p2L += (chimeHz * 1.52f) * kInvSr; p2R += (chimeHz * 1.52f - 10.0f) * kInvSr;
                p3 += (chimeHz * 2.18f) * kInvSr;
                eHeel *= mHeel; e1 *= m1; e2 *= m2; e3 *= m3; eCr *= mCr;
                float sL = softClip((heel + glL + crL * 0.45f) * atk * fade);
                float sR = softClip((heel + glR + crR * 0.45f) * atk * fade);
                dst[i * 2 + 0] = clamp16(sL * 23000.0f);
                dst[i * 2 + 1] = clamp16(sR * 23000.0f);
            }
            store(id, std::move(buf));
        };
        genIceStep("ink_step_ice_0", 0x5BE0CD19u, 2350.0f);
        genIceStep("ink_step_ice_1", 0x983E5152u, 2640.0f);

        // ink_land_ice (~0.23s): firm marble impact + crystalline chime chord + crisp frost fracture
        const size_t n = (size_t)(kSr * 0.23f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0xA54FF53Au, rR = 0x510E527Fu;
        Svf hpL, hpR;
        const float fHp = svfFreq(3700.0f);
        float pSub = 0.0f, fSub = 172.0f;
        const float fSubMul = std::pow(82.0f / 172.0f, 1.0f / (0.12f * kSr));
        float p1L = 0.0f, p1R = 0.0f, p2L = 0.0f, p2R = 0.0f, p3 = 0.0f;
        float eSub = 0.50f, e1 = 0.30f, e2 = 0.24f, e3 = 0.16f, eCr = 0.92f;
        const float mSub = std::exp(-24.0f * kInvSr), m1 = std::exp(-16.0f * kInvSr);
        const float m2 = std::exp(-22.0f * kInvSr), m3 = std::exp(-30.0f * kInvSr), mCr = std::exp(-26.0f * kInvSr);
        for (size_t i = 0; i < n; ++i) {
            float u = (float)i / (float)n;
            float atk = std::min(1.0f, (float)i / (0.0016f * kSr));
            float fade = applyTailFade(u);
            float gran = 0.72f + 0.28f * fastSin(u * 19.0f);
            float crL = hpL.StepHp(nextNoise(rL), fHp, 0.68f) * eCr * gran;
            float crR = hpR.StepHp(nextNoise(rR), fHp * 1.06f, 0.68f) * eCr * gran;
            float thud = fastSin(pSub) * eSub;
            float chL = fastSin(p1L) * e1 + fastSin(p2L) * e2 + fastSin(p3) * e3;
            float chR = fastSin(p1R) * e1 + fastSin(p2R) * e2 + fastSin(p3) * e3;
            pSub += fSub * kInvSr; if (fSub > 82.0f) fSub *= fSubMul;
            p1L += 1568.0f * kInvSr; p1R += 1575.5f * kInvSr;
            p2L += 2349.3f * kInvSr; p2R += 2339.0f * kInvSr;
            p3 += 3520.0f * kInvSr;
            eSub *= mSub; e1 *= m1; e2 *= m2; e3 *= m3; eCr *= mCr;
            float sL = softClip((thud + chL + crL * 0.48f) * atk * fade);
            float sR = softClip((thud + chR + crR * 0.48f) * atk * fade);
            dst[i * 2 + 0] = clamp16(sL * 25000.0f);
            dst[i * 2 + 1] = clamp16(sR * 25000.0f);
        }
        store("ink_land_ice", std::move(buf));
    }

    // 19e. Underwater Shrine: ink_step_underwater_0, ink_step_underwater_1, ink_land_underwater
    {
        auto genUwStep = [&](const char* id, uint32_t seed, float thudHz, float b0, float b1, float pan) {
            const size_t n = (size_t)(kSr * 0.13f);
            auto buf = makeBuf(n);
            int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
            uint32_t rL = seed, rR = seed ^ 0x428A2F98u;
            const float aLp = fastAlpha(240.0f);
            float lp1L = 0.0f, lp2L = 0.0f, lp1R = 0.0f, lp2R = 0.0f;
            float pThud = 0.0f, fThud = thudHz, pBub = 0.0f;
            const float fMul = std::pow(0.58f, 1.0f / (float)n);
            float eThud = 0.56f, eNs = 1.45f;
            const float mThud = std::exp(-24.0f * kInvSr), mNs = std::exp(-30.0f * kInvSr);
            const size_t bOff = (size_t)(0.022f * kSr), bLen = (size_t)(0.068f * kSr);
            for (size_t i = 0; i < n; ++i) {
                float u = (float)i / (float)n;
                float atk = std::min(1.0f, (float)i / (0.005f * kSr));
                float fade = applyTailFade(u);
                lp1L += aLp * (nextNoise(rL) - lp1L); lp2L += aLp * (lp1L - lp2L);
                lp1R += aLp * (nextNoise(rR) - lp1R); lp2R += aLp * (lp1R - lp2R);
                float thud = fastSin(pThud) * eThud;
                float bub = 0.0f;
                if (i >= bOff && i < bOff + bLen) {
                    float bu = (float)(i - bOff) / (float)bLen;
                    pBub += (b0 + (b1 - b0) * bu * bu) * kInvSr;
                    float envB = fastSin(bu * 0.5f);
                    bub = fastSin(pBub) * envB * envB * 0.34f;
                }
                pThud += fThud * kInvSr; fThud *= fMul;
                eThud *= mThud; eNs *= mNs;
                float sL = softClip((thud + lp2L * eNs + bub * (1.0f - pan * 0.38f)) * atk * fade);
                float sR = softClip((thud + lp2R * eNs + bub * (1.0f + pan * 0.38f)) * atk * fade);
                dst[i * 2 + 0] = clamp16(sL * 24000.0f);
                dst[i * 2 + 1] = clamp16(sR * 24000.0f);
            }
            store(id, std::move(buf));
        };
        genUwStep("ink_step_underwater_0", 0x71374491u, 112.0f, 350.0f,  940.0f, -0.35f);
        genUwStep("ink_step_underwater_1", 0xB5C0FBCFu, 126.0f, 420.0f, 1120.0f,  0.35f);

        // ink_land_underwater (~0.26s): warm submerged cushion thud + trio of ascending bubble pops
        const size_t n = (size_t)(kSr * 0.26f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0xE9B5DBA5u, rR = 0x3956C25Bu;
        const float aLp = fastAlpha(210.0f);
        float lp1L = 0.0f, lp2L = 0.0f, lp1R = 0.0f, lp2R = 0.0f;
        float pSub = 0.0f, fSub = 96.0f;
        const float fSubMul = std::pow(46.0f / 96.0f, 1.0f / (float)n);
        float eSub = 0.68f, eNs = 1.65f;
        const float mSub = std::exp(-13.5f * kInvSr), mNs = std::exp(-18.0f * kInvSr);
        struct Bub { size_t off; size_t len; float f0; float f1; float pan; float amp; float ph; };
        Bub bubs[3] = {
            { (size_t)(0.025f * kSr), (size_t)(0.068f * kSr), 300.0f,  840.0f, -0.45f, 0.30f, 0.0f },
            { (size_t)(0.068f * kSr), (size_t)(0.062f * kSr), 440.0f, 1180.0f,  0.45f, 0.27f, 0.0f },
            { (size_t)(0.118f * kSr), (size_t)(0.056f * kSr), 580.0f, 1460.0f,  0.00f, 0.22f, 0.0f }
        };
        for (size_t i = 0; i < n; ++i) {
            float u = (float)i / (float)n;
            float atk = std::min(1.0f, (float)i / (0.006f * kSr));
            float fade = applyTailFade(u);
            lp1L += aLp * (nextNoise(rL) - lp1L); lp2L += aLp * (lp1L - lp2L);
            lp1R += aLp * (nextNoise(rR) - lp1R); lp2R += aLp * (lp1R - lp2R);
            float thud = fastSin(pSub) * eSub;
            pSub += fSub * kInvSr; fSub *= fSubMul;
            eSub *= mSub; eNs *= mNs;
            float bL = 0.0f, bR = 0.0f;
            for (int b = 0; b < 3; ++b) {
                if (i >= bubs[b].off && i < bubs[b].off + bubs[b].len) {
                    float bu = (float)(i - bubs[b].off) / (float)bubs[b].len;
                    bubs[b].ph += (bubs[b].f0 + (bubs[b].f1 - bubs[b].f0) * bu * bu) * kInvSr;
                    float eB = fastSin(bu * 0.5f);
                    float s = fastSin(bubs[b].ph) * eB * eB * bubs[b].amp;
                    bL += s * (1.0f - bubs[b].pan * 0.45f);
                    bR += s * (1.0f + bubs[b].pan * 0.45f);
                }
            }
            float sL = softClip((thud + lp2L * eNs + bL) * atk * fade);
            float sR = softClip((thud + lp2R * eNs + bR) * atk * fade);
            dst[i * 2 + 0] = clamp16(sL * 25500.0f);
            dst[i * 2 + 1] = clamp16(sR * 25500.0f);
        }
        store("ink_land_underwater", std::move(buf));
    }

    // 19f. Dry Stone + Wall Slide: ink_step_stone_0, ink_step_stone_1, ink_land_stone, ink_wall_slide
    {
        auto genStoneStep = [&](const char* id, uint32_t seed, float bodyHz, float gritHz, float clickHz) {
            const size_t n = (size_t)(kSr * 0.085f);
            auto buf = makeBuf(n);
            int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
            uint32_t rL = seed, rR = seed ^ 0x59F111F1u;
            Svf grL, grR, ckL, ckR;
            const float fGr = svfFreq(gritHz), fCk = svfFreq(clickHz);
            float pBody = 0.0f, eBody = 0.38f, eGr = 0.85f, eCk = 0.65f;
            const float mBody = std::exp(-56.0f * kInvSr), mGr = std::exp(-48.0f * kInvSr), mCk = std::exp(-115.0f * kInvSr);
            for (size_t i = 0; i < n; ++i) {
                float u = (float)i / (float)n;
                float atk = std::min(1.0f, (float)i / (0.002f * kSr));
                float fade = applyTailFade(u);
                float nL = nextNoise(rL), nR = nextNoise(rR);
                float gL = grL.StepBp(nL, fGr, 0.65f) * eGr + ckL.StepBp(nL, fCk, 0.55f) * eCk * 0.42f;
                float gR = grR.StepBp(nR, fGr * 1.04f, 0.65f) * eGr + ckR.StepBp(nR, fCk * 1.04f, 0.55f) * eCk * 0.42f;
                float body = fastSin(pBody) * eBody;
                pBody += bodyHz * kInvSr;
                eBody *= mBody; eGr *= mGr; eCk *= mCk;
                float sL = softClip((body + gL * 0.92f) * 1.48f * atk * fade);
                float sR = softClip((body * 0.96f + gR * 0.92f) * 1.48f * atk * fade);
                dst[i * 2 + 0] = clamp16(sL * 23500.0f);
                dst[i * 2 + 1] = clamp16(sR * 23500.0f);
            }
            store(id, std::move(buf));
        };
        genStoneStep("ink_step_stone_0", 0x923F82A4u, 175.0f, 580.0f, 1950.0f);
        genStoneStep("ink_step_stone_1", 0xAB1C5ED5u, 198.0f, 650.0f, 2200.0f);

        // ink_land_stone (~0.18s): solid dry flagstone landing
        {
            const size_t n = (size_t)(kSr * 0.18f);
            auto buf = makeBuf(n);
            int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
            uint32_t rL = 0xD807AA98u, rR = 0x12835B01u;
            Svf grL, grR;
            const float fGr = svfFreq(780.0f);
            float pSub = 0.0f, fSub = 144.0f;
            const float fSubMul = std::pow(52.0f / 144.0f, 1.0f / (float)n);
            float eSub = 0.68f, eGr = 0.95f;
            const float mSub = std::exp(-21.0f * kInvSr), mGr = std::exp(-36.0f * kInvSr);
            for (size_t i = 0; i < n; ++i) {
                float u = (float)i / (float)n;
                float atk = std::min(1.0f, (float)i / (0.002f * kSr));
                float fade = applyTailFade(u);
                float gL = grL.StepBp(nextNoise(rL), fGr, 0.72f) * eGr;
                float gR = grR.StepBp(nextNoise(rR), fGr * 1.05f, 0.72f) * eGr;
                float thud = fastSin(pSub) * eSub;
                pSub += fSub * kInvSr; fSub *= fSubMul;
                eSub *= mSub; eGr *= mGr;
                float sL = softClip((thud + gL * 0.68f) * atk * fade);
                float sR = softClip((thud + gR * 0.68f) * atk * fade);
                dst[i * 2 + 0] = clamp16(sL * 26000.0f);
                dst[i * 2 + 1] = clamp16(sR * 26000.0f);
            }
            store("ink_land_stone", std::move(buf));
        }

        // ink_wall_slide (~0.22s): gritty soft stone/charcoal friction scrape with smooth fade edges
        {
            const size_t n = (size_t)(kSr * 0.22f);
            auto buf = makeBuf(n);
            int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
            uint32_t rL = 0x243185BEu, rR = 0x550C7DC3u;
            Svf b1L, b1R, b2L, b2R;
            const float f1 = svfFreq(980.0f), f2 = svfFreq(2450.0f);
            for (size_t i = 0; i < n; ++i) {
                float u = (float)i / (float)n;
                float envIn = (u < 0.14f) ? (0.5f - 0.5f * std::cos(kPi * (u / 0.14f))) : 1.0f;
                float envOut = (u > 0.76f) ? (0.5f + 0.5f * std::cos(kPi * ((u - 0.76f) / 0.24f))) : 1.0f;
                float grain = 0.74f + 0.16f * fastSin(u * 5.0f) + 0.10f * fastSin(u * 9.0f + 0.23f);
                float env = envIn * envOut * grain;
                float nL = nextNoise(rL), nR = nextNoise(rR);
                float scL = b1L.StepBp(nL, f1, 0.55f) * 0.58f + b2L.StepBp(nL, f2, 0.62f) * 0.42f;
                float scR = b1R.StepBp(nR, f1 * 1.04f, 0.55f) * 0.58f + b2R.StepBp(nR, f2 * 1.05f, 0.62f) * 0.42f;
                dst[i * 2 + 0] = clamp16(softClip(scL * env * 1.15f) * 20500.0f);
                dst[i * 2 + 1] = clamp16(softClip(scR * env * 1.15f) * 20500.0f);
            }
            store("ink_wall_slide", std::move(buf));
        }
    }

    // --- 20. HIGH-CRAFT LAYERED COMBAT & MECHANISM SFX (6 SFX) ---

    // 20a. "ink_pogo_metal" (~0.28s): high-Q metallic sword-on-gear "DING!" + bright spark burst
    {
        const size_t n = (size_t)(kSr * 0.28f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x72BE5D74u, rR = 0x80DEB1FEu;
        Svf spL, spR;
        const float fSp = svfFreq(5200.0f);
        float p0 = 0.0f, p1L = 0.0f, p1R = 0.0f, p2L = 0.0f, p2R = 0.0f, p3L = 0.0f, p3R = 0.0f, p4 = 0.0f;
        float e0 = 0.28f, e1 = 0.42f, e2 = 0.30f, e3 = 0.20f, e4 = 0.12f, eSp = 1.05f;
        const float m0 = std::exp(-24.0f * kInvSr), m1 = std::exp(-11.0f * kInvSr);
        const float m2 = std::exp(-15.5f * kInvSr), m3 = std::exp(-22.0f * kInvSr);
        const float m4 = std::exp(-32.0f * kInvSr), mSp = std::exp(-92.0f * kInvSr);
        const size_t sk2 = (size_t)(0.008f * kSr), sk3 = (size_t)(0.017f * kSr);
        for (size_t i = 0; i < n; ++i) {
            float u = (float)i / (float)n;
            float atk = std::min(1.0f, (float)i / (0.0009f * kSr));
            float fade = applyTailFade(u);
            float sparkEnv = eSp;
            if (i >= sk2 && i < sk2 + 240) sparkEnv += 0.42f * (1.0f - (float)(i - sk2) / 240.0f);
            if (i >= sk3 && i < sk3 + 220) sparkEnv += 0.30f * (1.0f - (float)(i - sk3) / 220.0f);
            float sBurstL = spL.StepHp(nextNoise(rL), fSp, 0.55f) * sparkEnv * 0.48f;
            float sBurstR = spR.StepHp(nextNoise(rR), fSp * 1.04f, 0.55f) * sparkEnv * 0.48f;
            float body = fastSin(p0) * e0;
            float dingL = fastSin(p1L) * e1 + fastSin(p2L) * e2 + fastSin(p3L) * e3 + fastSin(p4) * e4;
            float dingR = fastSin(p1R) * e1 + fastSin(p2R) * e2 + fastSin(p3R) * e3 + fastSin(p4) * e4;
            p0 += 880.0f * kInvSr;
            p1L += 1760.0f * kInvSr; p1R += 1767.5f * kInvSr;
            p2L += 2848.0f * kInvSr; p2R += 2837.0f * kInvSr;
            p3L += 4495.0f * kInvSr; p3R += 4508.0f * kInvSr;
            p4 += 6310.0f * kInvSr;
            e0 *= m0; e1 *= m1; e2 *= m2; e3 *= m3; e4 *= m4; eSp *= mSp;
            dst[i * 2 + 0] = clamp16(softClip((body + dingL + sBurstL) * atk * fade) * 26500.0f);
            dst[i * 2 + 1] = clamp16(softClip((body + dingR + sBurstR) * atk * fade) * 26500.0f);
        }
        store("ink_pogo_metal", std::move(buf));
    }

    // 20b. "ink_parry_perfect" (~0.62s): Sekiro / Nine Sols signature parry!
    //      0..18ms punchy sub-bass vacuum drop -> soaring bright katana steel harmonic chord + shimmering tail!
    {
        const size_t n = (size_t)(kSr * 0.62f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x9BDC06A7u, rR = 0xC19BF174u;
        Svf clkL, clkR, airL, airR;
        const float fClk = svfFreq(4600.0f), fAir = svfFreq(6200.0f);
        float pSub = 0.0f, fSub = 152.0f;
        const float fSubMul = std::pow(34.0f / 152.0f, 1.0f / (0.048f * kSr));
        float eSub = 0.85f, eClk = 1.05f;
        const float mSub = std::exp(-34.0f * kInvSr), mClk = std::exp(-130.0f * kInvSr);
        // Soaring chord (D5, A5, E6, A6 + steel inharmonic overtones 2642Hz & 3970Hz)
        float pD5L = 0.0f, pD5R = 0.0f, pA5L = 0.0f, pA5R = 0.0f, pE6L = 0.0f, pE6R = 0.0f;
        float pA6 = 0.0f, pS1L = 0.0f, pS1R = 0.0f, pS2 = 0.0f, pShim = 0.0f;
        float eD5 = 0.36f, eA5 = 0.32f, eE6 = 0.24f, eA6 = 0.16f, eS1 = 0.26f, eS2 = 0.16f, eAir = 0.35f;
        const float mD5 = std::exp(-4.4f * kInvSr), mA5 = std::exp(-5.0f * kInvSr);
        const float mE6 = std::exp(-6.2f * kInvSr), mA6 = std::exp(-7.8f * kInvSr);
        const float mS1 = std::exp(-13.0f * kInvSr), mS2 = std::exp(-19.0f * kInvSr), mAir = std::exp(-6.5f * kInvSr);
        const size_t kBloomStart = (size_t)(0.018f * kSr);
        for (size_t i = 0; i < n; ++i) {
            float t = (float)i * kInvSr;
            float u = (float)i / (float)n;
            float fade = applyTailFade(u);
            float nL = nextNoise(rL), nR = nextNoise(rR);
            // Phase 1 (0..18ms): punchy sub-bass vacuum drop + crisp transient strike
            float vacDip = (t > 0.011f && t < 0.018f) ? (1.0f - 0.62f * fastSin(((t - 0.011f) / 0.007f) * 0.5f)) : 1.0f;
            float subAtk = std::min(1.0f, t * 800.0f);
            float sub = fastSin(pSub) * eSub * subAtk * vacDip;
            float cL = clkL.StepBp(nL, fClk, 0.45f) * eClk * 0.55f;
            float cR = clkR.StepBp(nR, fClk * 1.04f, 0.45f) * eClk * 0.55f;
            pSub += fSub * kInvSr; if (fSub > 34.0f) fSub *= fSubMul;
            eSub *= mSub; eClk *= mClk;

            // Phase 2 (18ms..620ms): soaring katana harmonic bloom + shimmering overtone tail
            float bloomL = 0.0f, bloomR = 0.0f;
            if (i >= kBloomStart) {
                float bt = (float)(i - kBloomStart) * kInvSr;
                float bAtk = std::min(1.0f, bt * 260.0f);
                float shim = 0.86f + 0.14f * fastSin(pShim);
                pShim += 7.5f * kInvSr;
                float spL = airL.StepHp(nL, fAir, 0.65f) * eAir * 0.30f;
                float spR = airR.StepHp(nR, fAir * 1.05f, 0.65f) * eAir * 0.30f;
                bloomL = ((fastSin(pD5L) * eD5 + fastSin(pA5L) * eA5 + fastSin(pE6L) * eE6 +
                           fastSin(pA6) * eA6 + fastSin(pS1L) * eS1 + fastSin(pS2) * eS2) * shim + spL) * bAtk;
                bloomR = ((fastSin(pD5R) * eD5 + fastSin(pA5R) * eA5 + fastSin(pE6R) * eE6 +
                           fastSin(pA6) * eA6 + fastSin(pS1R) * eS1 + fastSin(pS2) * eS2) * shim + spR) * bAtk;
                pD5L += 587.33f * kInvSr; pD5R += 589.10f * kInvSr;
                pA5L += 880.00f * kInvSr; pA5R += 877.60f * kInvSr;
                pE6L += 1318.51f * kInvSr; pE6R += 1322.20f * kInvSr;
                pA6  += 1760.00f * kInvSr;
                pS1L += 2642.00f * kInvSr; pS1R += 2651.50f * kInvSr;
                pS2  += 3972.00f * kInvSr;
                eD5 *= mD5; eA5 *= mA5; eE6 *= mE6; eA6 *= mA6; eS1 *= mS1; eS2 *= mS2; eAir *= mAir;
            }
            float onset = (i < 36u) ? ((float)i / 36.0f) : 1.0f;
            dst[i * 2 + 0] = clamp16(softClip((sub + cL + bloomL) * onset * fade) * 28500.0f);
            dst[i * 2 + 1] = clamp16(softClip((sub + cR + bloomR) * onset * fade) * 28500.0f);
        }
        store("ink_parry_perfect", std::move(buf));
    }

    // 20c. "ink_bell_resonance" (~1.85s): antique bronze temple bell (hum + prime + minor-3rd + 5th + octave partials, shimmering stereo decay!)
    {
        const size_t n = (size_t)(kSr * 1.85f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0xE49B69C1u, rR = 0xEFBE4786u;
        Svf malL, malR;
        const float fMal = svfFreq(820.0f);
        // Classic bronze bell ratios relative to 220Hz prime (A3): hum 0.5, prime 1.0, minor-3rd 1.189, fifth 1.498, nominal 2.0, upper 2.51, 3.01, 4.18
        struct BellPartial { float fL; float fR; float amp; float mul; float pL; float pR; };
        BellPartial bp[8] = {
            { 110.00f, 110.35f, 0.34f, std::exp(-1.25f * kInvSr), 0.0f, 0.0f }, // deep hum
            { 220.00f, 220.90f, 0.36f, std::exp(-1.55f * kInvSr), 0.0f, 0.0f }, // prime fundamental
            { 261.63f, 260.45f, 0.24f, std::exp(-1.95f * kInvSr), 0.0f, 0.0f }, // classic minor-third tierce
            { 329.63f, 331.10f, 0.20f, std::exp(-2.35f * kInvSr), 0.0f, 0.0f }, // fifth quint
            { 440.00f, 438.40f, 0.22f, std::exp(-2.85f * kInvSr), 0.0f, 0.0f }, // nominal octave
            { 552.20f, 554.60f, 0.14f, std::exp(-4.10f * kInvSr), 0.0f, 0.0f }, // superquint
            { 662.20f, 659.80f, 0.11f, std::exp(-5.40f * kInvSr), 0.0f, 0.0f }, // twelfth
            { 919.60f, 923.40f, 0.08f, std::exp(-7.80f * kInvSr), 0.0f, 0.0f }  // bronze brilliance
        };
        float eMal = 0.85f;
        const float mMal = std::exp(-72.0f * kInvSr);
        for (size_t i = 0; i < n; ++i) {
            float u = (float)i / (float)n;
            float atk = std::min(1.0f, (float)i / (0.0035f * kSr));
            float fade = (u > 0.86f) ? (0.5f + 0.5f * std::cos(kPi * ((u - 0.86f) / 0.14f))) : 1.0f;
            float strikeL = malL.StepBp(nextNoise(rL), fMal, 0.52f) * eMal * 0.42f;
            float strikeR = malR.StepBp(nextNoise(rR), fMal * 1.04f, 0.52f) * eMal * 0.42f;
            eMal *= mMal;
            float sumL = 0.0f, sumR = 0.0f;
            for (int p = 0; p < 8; ++p) {
                sumL += fastSin(bp[p].pL) * bp[p].amp;
                sumR += fastSin(bp[p].pR) * bp[p].amp;
                bp[p].pL += bp[p].fL * kInvSr;
                bp[p].pR += bp[p].fR * kInvSr;
                bp[p].amp *= bp[p].mul;
            }
            float onset = (i < 44u) ? ((float)i / 44.0f) : 1.0f;
            dst[i * 2 + 0] = clamp16(softClip((sumL * atk + strikeL) * onset * fade) * 26000.0f);
            dst[i * 2 + 1] = clamp16(softClip((sumR * atk + strikeR) * onset * fade) * 26000.0f);
        }
        store("ink_bell_resonance", std::move(buf));
    }

    // 20d. "ink_boost_ring" (~0.42s): airy pressurized wind-gale sweep + shimmering pentatonic jade chime arpeggio
    {
        const size_t n = (size_t)(kSr * 0.42f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x0FC19DC6u, rR = 0x240CA1CCu;
        Svf windL, windR;
        float pPunch = 0.0f, fPunch = 115.0f;
        const float fPunchMul = std::pow(240.0f / 115.0f, 1.0f / (0.14f * kSr));
        float ePunch = 0.42f;
        const float mPunch = std::exp(-16.0f * kInvSr);
        struct Chime { size_t off; float fL; float fR; float amp; float mul; float pan; float pL; float pR; };
        Chime ch[4] = {
            { (size_t)(0.000f * kSr),  587.33f,  589.1f, 0.24f, std::exp(-7.5f * kInvSr), -0.40f, 0.0f, 0.0f }, // D5
            { (size_t)(0.030f * kSr),  659.25f,  657.2f, 0.23f, std::exp(-7.8f * kInvSr),  0.35f, 0.0f, 0.0f }, // E5
            { (size_t)(0.062f * kSr),  880.00f,  882.8f, 0.24f, std::exp(-8.2f * kInvSr), -0.25f, 0.0f, 0.0f }, // A5
            { (size_t)(0.095f * kSr), 1174.66f, 1171.2f, 0.26f, std::exp(-8.5f * kInvSr),  0.30f, 0.0f, 0.0f }  // D6
        };
        for (size_t i = 0; i < n; ++i) {
            float u = (float)i / (float)n;
            float fade = applyTailFade(u);
            // Pressurized gale sweep peaking at u = 0.25
            float galeEnv = std::sin(kPi * std::min(1.0f, u * 1.12f)) * std::exp(-u * 2.1f);
            float sweepHz = 440.0f + 3100.0f * std::sin(kPi * std::min(1.0f, u * 1.35f));
            float fSw = svfFreq(sweepHz);
            float wL = windL.StepBp(nextNoise(rL), fSw, 0.48f) * galeEnv * 0.92f;
            float wR = windR.StepBp(nextNoise(rR), fSw * 1.04f, 0.48f) * galeEnv * 0.92f;
            float punch = fastSin(pPunch) * ePunch * std::min(1.0f, (float)i / (0.004f * kSr));
            pPunch += fPunch * kInvSr; if (fPunch < 240.0f) fPunch *= fPunchMul;
            ePunch *= mPunch;
            float cL = 0.0f, cR = 0.0f;
            for (int c = 0; c < 4; ++c) {
                if (i >= ch[c].off) {
                    float cAtk = std::min(1.0f, (float)(i - ch[c].off) / (0.0025f * kSr));
                    float vL = (fastSin(ch[c].pL) * 0.78f + fastSin(ch[c].pL * 2.0f) * 0.22f) * ch[c].amp * cAtk;
                    float vR = (fastSin(ch[c].pR) * 0.78f + fastSin(ch[c].pR * 2.0f) * 0.22f) * ch[c].amp * cAtk;
                    cL += vL * (1.0f - ch[c].pan * 0.38f);
                    cR += vR * (1.0f + ch[c].pan * 0.38f);
                    ch[c].pL += ch[c].fL * kInvSr;
                    ch[c].pR += ch[c].fR * kInvSr;
                    ch[c].amp *= ch[c].mul;
                }
            }
            dst[i * 2 + 0] = clamp16(softClip((punch + wL + cL) * fade) * 26000.0f);
            dst[i * 2 + 1] = clamp16(softClip((punch + wR + cR) * fade) * 26000.0f);
        }
        store("ink_boost_ring", std::move(buf));
    }

    // 20e. "ink_prism_split" (~0.38s): crystal glass harmonic twin-chord refraction ping!
    {
        const size_t n = (size_t)(kSr * 0.38f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x2DE92C6Fu, rR = 0x4A7484AAu;
        Svf spL, spR;
        const float fSp = svfFreq(6400.0f);
        // Twin refracted crystal chords: Left ray at 0ms (A5, E6, B6), Right refracted ray at 24ms (B5, F#6, D7)
        struct RayTone { size_t off; float f; float amp; float mul; float gL; float gR; float ph; };
        RayTone rt[6] = {
            { 0,                     880.00f, 0.30f, std::exp(-7.5f * kInvSr),  1.00f, 0.42f, 0.0f },
            { 0,                    1318.51f, 0.25f, std::exp(-9.0f * kInvSr),  1.00f, 0.38f, 0.0f },
            { 0,                    1975.53f, 0.18f, std::exp(-12.0f * kInvSr), 1.00f, 0.35f, 0.0f },
            { (size_t)(0.024f * kSr),  987.77f, 0.28f, std::exp(-7.8f * kInvSr),  0.40f, 1.00f, 0.0f },
            { (size_t)(0.024f * kSr), 1479.98f, 0.24f, std::exp(-9.5f * kInvSr),  0.36f, 1.00f, 0.0f },
            { (size_t)(0.024f * kSr), 2349.32f, 0.17f, std::exp(-12.5f * kInvSr), 0.32f, 1.00f, 0.0f }
        };
        float eSp = 0.62f;
        const float mSp = std::exp(-78.0f * kInvSr);
        for (size_t i = 0; i < n; ++i) {
            float u = (float)i / (float)n;
            float fade = applyTailFade(u);
            float sL = spL.StepHp(nextNoise(rL), fSp, 0.58f) * eSp * 0.38f;
            float sR = spR.StepHp(nextNoise(rR), fSp * 1.05f, 0.58f) * eSp * 0.38f;
            eSp *= mSp;
            for (int r = 0; r < 6; ++r) {
                if (i >= rt[r].off) {
                    float rAtk = std::min(1.0f, (float)(i - rt[r].off) / (0.0014f * kSr));
                    float v = (fastSin(rt[r].ph) * 0.86f + fastSin(rt[r].ph * 2.756f) * 0.14f) * rt[r].amp * rAtk;
                    sL += v * rt[r].gL;
                    sR += v * rt[r].gR;
                    rt[r].ph += rt[r].f * kInvSr;
                    rt[r].amp *= rt[r].mul;
                }
            }
            float onset = (i < 36u) ? ((float)i / 36.0f) : 1.0f;
            dst[i * 2 + 0] = clamp16(softClip(sL * onset * fade) * 25500.0f);
            dst[i * 2 + 1] = clamp16(softClip(sR * onset * fade) * 25500.0f);
        }
        store("ink_prism_split", std::move(buf));
    }

    // 20f. "ink_boss_crack" (~0.72s): dramatic stone/armor fracture crunch + rising electric energy hiss (Boss Phase 2!)
    {
        const size_t n = (size_t)(kSr * 0.72f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x5CB0A9DCu, rR = 0x76F988DAu;
        Svf crkL, crkR, elcL, elcR;
        const float fCrk = svfFreq(1650.0f);
        float pSub = 0.0f, fSub = 118.0f;
        const float fSubMul = std::pow(36.0f / 118.0f, 1.0f / (0.24f * kSr));
        float eSub = 0.74f, ePlate = 0.30f;
        const float mSub = std::exp(-9.0f * kInvSr), mPlate = std::exp(-14.0f * kInvSr);
        float pPlate = 0.0f, pBuzz = 0.0f;
        // 4 staggered jagged armor/stone fracture bursts
        const size_t burstOff[4] = { 0, (size_t)(0.036f * kSr), (size_t)(0.082f * kSr), (size_t)(0.138f * kSr) };
        const float burstAmp[4] = { 1.05f, 0.88f, 0.76f, 0.62f };
        const size_t surgeOff = (size_t)(0.110f * kSr);
        for (size_t i = 0; i < n; ++i) {
            float t = (float)i * kInvSr;
            float u = (float)i / (float)n;
            float fade = (u > 0.84f) ? (0.5f + 0.5f * std::cos(kPi * ((u - 0.84f) / 0.16f))) : 1.0f;
            float nL = nextNoise(rL), nR = nextNoise(rR);

            float crkEnv = 0.0f;
            for (int b = 0; b < 4; ++b) {
                if (i >= burstOff[b]) {
                    float dtB = (float)(i - burstOff[b]) * kInvSr;
                    if (dtB < 0.085f) crkEnv += burstAmp[b] * std::exp(-dtB * 48.0f);
                }
            }
            float fL = crkL.StepBp(nL, fCrk, 0.52f) * crkEnv * 0.72f;
            float fR = crkR.StepBp(nR, fCrk * 1.06f, 0.52f) * crkEnv * 0.72f;
            float sub = fastSin(pSub) * eSub * std::min(1.0f, t * 500.0f);
            float plate = (fastSin(pPlate) * 0.65f + fastSin(pPlate * 2.38f) * 0.35f) * ePlate;
            pSub += fSub * kInvSr; if (fSub > 36.0f) fSub *= fSubMul;
            pPlate += 465.0f * kInvSr;
            eSub *= mSub; ePlate *= mPlate;

            // Rising electric energy hiss & surge (110ms..720ms)
            float eL = 0.0f, eR = 0.0f;
            if (i >= surgeOff) {
                float su = (float)(i - surgeOff) / (float)(n - surgeOff);
                float sEnv = std::sin(kPi * std::min(1.0f, su * 1.08f)) * (0.35f + 0.65f * su);
                float fEl = svfFreq(900.0f + 4200.0f * su * su);
                float buzzFreq = 110.0f + 290.0f * su * su;
                pBuzz += buzzFreq * kInvSr;
                if (pBuzz >= 1.0f) pBuzz -= 1.0f;
                float saw = (pBuzz * 2.0f - 1.0f) * 0.24f;
                float crackle = 0.78f + 0.22f * fastSin(su * 29.0f);
                eL = (elcL.StepBp(nL + saw, fEl, 0.34f) * 0.92f) * sEnv * crackle;
                eR = (elcR.StepBp(nR + saw, fEl * 1.03f, 0.34f) * 0.92f) * sEnv * crackle;
            }
            float onset = (i < 36u) ? ((float)i / 36.0f) : 1.0f;
            dst[i * 2 + 0] = clamp16(softClip((sub + plate + fL + eL) * onset * fade) * 27000.0f);
            dst[i * 2 + 1] = clamp16(softClip((sub + plate * 0.94f + fR + eR) * onset * fade) * 27000.0f);
        }
        store("ink_boss_crack", std::move(buf));
    }

    // 20g. "ink_hit_heavy" (~0.24s): standard sword hit on enemies, turrets & armored props
    //      0..45ms punchy sub-bass thump (148->44Hz) + 0..22ms wet blade-cleave (2800->950Hz) + 12..140ms fibrous slash-crunch
    {
        const size_t n = (size_t)(kSr * 0.24f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x9E3779B9u, rR = 0x7F4A7C15u;
        Svf clvL, clvR, clkL, clkR, cr1L, cr1R, cr2L, cr2R;
        const float fClk = svfFreq(4800.0f);
        const float fCr1 = svfFreq(1420.0f), fCr2 = svfFreq(3150.0f);
        float pSub = 0.0f, fSub = 148.0f;
        const float fSubMul = std::pow(44.0f / 148.0f, 1.0f / (0.045f * kSr));
        float pBite = 0.0f, fBite = 365.0f;
        const float fBiteMul = std::pow(195.0f / 365.0f, 1.0f / (0.080f * kSr));
        float eSub = 0.96f, eClk = 0.95f, eBite = 0.36f;
        const float mSub = std::exp(-20.0f * kInvSr), mClk = std::exp(-260.0f * kInvSr), mBite = std::exp(-28.0f * kInvSr);
        const size_t cleaveLen = (size_t)(0.022f * kSr);
        const size_t crunchOff = (size_t)(0.012f * kSr);
        const size_t crunchEnd = (size_t)(0.165f * kSr);
        float fCleave = 2800.0f;
        const float fCleaveMul = std::pow(950.0f / 2800.0f, 1.0f / (float)cleaveLen);
        float eCleave = 1.08f, eCrunch = 0.88f;
        const float mCleave = std::exp(-72.0f * kInvSr), mCrunch = std::exp(-22.0f * kInvSr);
        for (size_t i = 0; i < n; ++i) {
            float u = (float)i / (float)n;
            float onset = (i < 24u) ? ((float)i * (1.0f / 24.0f)) : 1.0f; // 0.54ms click-free snap
            float fade = applyTailFade(u);
            float nL = nextNoise(rL), nR = nextNoise(rR);

            // Warm saturated sub-bass punch
            float rawSub = fastSin(pSub) * eSub;
            float sub = (rawSub * 1.28f) / (1.0f + 0.38f * std::fabs(rawSub));
            float bite = fastSin(pBite) * eBite;
            pSub += fSub * kInvSr; if (fSub > 44.0f) fSub *= fSubMul;
            pBite += fBite * kInvSr; if (fBite > 195.0f) fBite *= fBiteMul;
            eSub *= mSub; eBite *= mBite;

            // Razor-sharp wet blade-cleave transient (0..22ms core + tight decay)
            float fClv = svfFreq(fCleave);
            if (i < cleaveLen) fCleave *= fCleaveMul;
            float cL = clvL.StepBp(nL, fClv, 0.44f) * eCleave * 0.72f + clkL.StepHp(nL, fClk, 0.55f) * eClk * 0.42f;
            float cR = clvR.StepBp(nR, fClv * 1.04f, 0.44f) * eCleave * 0.72f + clkR.StepHp(nR, fClk * 1.04f, 0.55f) * eClk * 0.42f;
            eCleave *= mCleave; eClk *= mClk;

            // Crisp fibrous slash-crunch harmonic decay (12..165ms)
            float fL = 0.0f, fR = 0.0f;
            if (i >= crunchOff && i < crunchEnd) {
                float cu = (float)(i - crunchOff) / (float)(crunchEnd - crunchOff);
                float cAtk = std::min(1.0f, cu * 18.0f);
                float grain = 0.74f + 0.16f * fastSin(cu * 7.0f) + 0.10f * fastSin(cu * 15.0f + 0.31f);
                fL = (cr1L.StepBp(nL, fCr1, 0.48f) * 0.62f + cr2L.StepBp(nL, fCr2, 0.52f) * 0.46f) * eCrunch * cAtk * grain;
                fR = (cr1R.StepBp(nR, fCr1 * 1.05f, 0.48f) * 0.62f + cr2R.StepBp(nR, fCr2 * 1.04f, 0.52f) * 0.46f) * eCrunch * cAtk * grain;
                eCrunch *= mCrunch;
            }

            float sL = softClip((sub + bite + cL + fL) * 1.16f * onset * fade);
            float sR = softClip((sub + bite * 0.95f + cR + fR) * 1.16f * onset * fade);
            dst[i * 2 + 0] = clamp16(sL * 29200.0f);
            dst[i * 2 + 1] = clamp16(sR * 29200.0f);
        }
        store("ink_hit_heavy", std::move(buf));
    }

    // 20h. "ink_hit_boss" (~0.34s): meaty Boss armor/body sword strike
    //      Deep chest-thumping sub (132->36Hz) + dual steel-rending crunch (1180Hz & 2140Hz) + 180ms stereo metallic shimmer tail
    {
        const size_t n = (size_t)(kSr * 0.34f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0xA24BAED4u, rR = 0x5B2E91C7u;
        Svf midL, midR, hiL, hiR, airL, airR;
        const float fMid = svfFreq(1850.0f), fHi = svfFreq(4100.0f), fAir = svfFreq(5600.0f);
        float pSub = 0.0f, fSub = 132.0f, pLow = 0.0f;
        const float fSubMul = std::pow(36.0f / 132.0f, 1.0f / (0.065f * kSr));
        float pPlate = 0.0f, pM1L = 0.0f, pM1R = 0.0f, pM2L = 0.0f, pM2R = 0.0f;
        float pSh1L = 0.0f, pSh1R = 0.0f, pSh2 = 0.0f;
        float eSub = 1.02f, eLow = 0.36f, eMid = 1.05f, eHi = 0.88f, ePlate = 0.38f;
        float eM1 = 0.34f, eM2 = 0.25f, eSh1 = 0.19f, eSh2 = 0.12f, eAir = 0.42f;
        const float mSub = std::exp(-12.5f * kInvSr), mLow = std::exp(-10.5f * kInvSr);
        const float mMid = std::exp(-44.0f * kInvSr), mHi = std::exp(-92.0f * kInvSr), mPlate = std::exp(-22.0f * kInvSr);
        const float mM1 = std::exp(-14.5f * kInvSr), mM2 = std::exp(-18.5f * kInvSr);
        const float mSh1 = std::exp(-13.5f * kInvSr), mSh2 = std::exp(-18.0f * kInvSr), mAir = std::exp(-16.0f * kInvSr);
        const size_t rend2Off = (size_t)(0.014f * kSr);
        const size_t shimOff = (size_t)(0.016f * kSr);
        for (size_t i = 0; i < n; ++i) {
            float u = (float)i / (float)n;
            float onset = (i < 24u) ? ((float)i * (1.0f / 24.0f)) : 1.0f;
            float fade = applyTailFade(u);
            float nL = nextNoise(rL), nR = nextNoise(rR);

            // Deep chest-thumping saturated sub-impact
            float rawSub = fastSin(pSub) * eSub + fastSin(pLow) * eLow;
            float sub = (rawSub * 1.24f) / (1.0f + 0.35f * std::fabs(rawSub));
            pSub += fSub * kInvSr; pLow += (fSub * 0.5f) * kInvSr;
            if (fSub > 36.0f) fSub *= fSubMul;
            eSub *= mSub; eLow *= mLow;

            // Aggressive dual-layered steel-rending crunch
            float rendBoost = (i >= rend2Off && i < rend2Off + 480u)
                ? (0.58f * (1.0f - (float)(i - rend2Off) * (1.0f / 480.0f))) : 0.0f;
            float biteL = midL.StepBp(nL, fMid, 0.42f) * (eMid + rendBoost) * 0.66f +
                          hiL.StepBp(nL, fHi, 0.48f) * (eHi + rendBoost * 0.8f) * 0.46f;
            float biteR = midR.StepBp(nR, fMid * 1.04f, 0.42f) * (eMid + rendBoost) * 0.66f +
                          hiR.StepBp(nR, fHi * 1.05f, 0.48f) * (eHi + rendBoost * 0.8f) * 0.46f;
            float plate = fastSin(pPlate) * ePlate;
            float steelL = fastSin(pM1L) * eM1 + fastSin(pM2L) * eM2;
            float steelR = fastSin(pM1R) * eM1 + fastSin(pM2R) * eM2;
            pPlate += 412.0f * kInvSr;
            pM1L += 1180.0f * kInvSr; pM1R += 1187.5f * kInvSr;
            pM2L += 2140.0f * kInvSr; pM2R += 2129.0f * kInvSr;
            eMid *= mMid; eHi *= mHi; ePlate *= mPlate; eM1 *= mM1; eM2 *= mM2;

            // Stereo metallic shimmer tail (~180ms ringing overtones + fine spark)
            float shL = 0.0f, shR = 0.0f;
            if (i >= shimOff) {
                float sAtk = std::min(1.0f, (float)(i - shimOff) * (1.0f / 260.0f));
                shL = (fastSin(pSh1L) * eSh1 + fastSin(pSh2) * eSh2 + airL.StepHp(nL, fAir, 0.60f) * eAir * 0.34f) * sAtk;
                shR = (fastSin(pSh1R) * eSh1 + fastSin(pSh2) * eSh2 + airR.StepHp(nR, fAir * 1.04f, 0.60f) * eAir * 0.34f) * sAtk;
                pSh1L += 3240.0f * kInvSr; pSh1R += 3251.5f * kInvSr;
                pSh2 += 4860.0f * kInvSr;
                eSh1 *= mSh1; eSh2 *= mSh2; eAir *= mAir;
            }

            float sL = softClip((sub + plate + biteL + steelL + shL) * 1.15f * onset * fade);
            float sR = softClip((sub + plate * 0.94f + biteR + steelR + shR) * 1.15f * onset * fade);
            dst[i * 2 + 0] = clamp16(sL * 29400.0f);
            dst[i * 2 + 1] = clamp16(sR * 29400.0f);
        }
        store("ink_hit_boss", std::move(buf));
    }

    // 20i. "ink_hit_crit" (~0.44s): critical counter-hit / parry-riposte / Phase-2 shatter / Boss finisher
    //      0..14ms micro sub-drop & vacuum transient -> 14..440ms explosive low boom + katana chord (587/1175/2350/3520Hz) + wide stereo spark sizzle!
    {
        const size_t n = (size_t)(kSr * 0.44f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0xD1B54A32u, rR = 0x4F1BBCDCu;
        Svf clkL, clkR, spkL, spkR;
        const float fClk = svfFreq(4900.0f), fSpk = svfFreq(5400.0f);
        // Phase 1 (0..14ms) micro sub-drop & vacuum snap
        float pPre = 0.0f, fPre = 168.0f;
        const float fPreMul = std::pow(38.0f / 168.0f, 1.0f / (0.014f * kSr));
        float ePre = 0.84f, eClk = 1.05f;
        const float mPre = std::exp(-55.0f * kInvSr), mClk = std::exp(-185.0f * kInvSr);
        // Phase 2 (14..440ms) explosive boom + blazing katana overtone chord
        float pBoom = 0.0f, fBoom = 122.0f;
        const float fBoomMul = std::pow(34.0f / 122.0f, 1.0f / (0.075f * kSr));
        float p1L = 0.0f, p1R = 0.0f, p2L = 0.0f, p2R = 0.0f, p3L = 0.0f, p3R = 0.0f, p4L = 0.0f, p4R = 0.0f, pShim = 0.0f;
        float eBoom = 0.96f, e1 = 0.34f, e2 = 0.30f, e3 = 0.22f, e4 = 0.16f, eSpk = 0.72f;
        const float mBoom = std::exp(-9.5f * kInvSr);
        const float m1 = std::exp(-6.2f * kInvSr), m2 = std::exp(-7.6f * kInvSr);
        const float m3 = std::exp(-10.5f * kInvSr), m4 = std::exp(-14.2f * kInvSr), mSpk = std::exp(-11.5f * kInvSr);
        const size_t kExplodeAt = (size_t)(0.014f * kSr);
        const size_t kVacStart = (size_t)(0.0095f * kSr);
        const size_t skA = (size_t)(0.020f * kSr), skB = (size_t)(0.042f * kSr);
        for (size_t i = 0; i < n; ++i) {
            float u = (float)i / (float)n;
            float onset = (i < 22u) ? ((float)i * (1.0f / 22.0f)) : 1.0f;
            float fade = applyTailFade(u);
            float nL = nextNoise(rL), nR = nextNoise(rR);

            // Phase 1: sharp transient + micro sub-drop dipping cleanly into vacuum right before 14ms
            float vacGain = 1.0f;
            if (i >= kVacStart && i < kExplodeAt) {
                float vu = (float)(i - kVacStart) / (float)(kExplodeAt - kVacStart);
                vacGain = 1.0f - 0.72f * fastSin(vu * 0.5f);
            }
            float pre = fastSin(pPre) * ePre * vacGain;
            float cL = clkL.StepBp(nL, fClk, 0.45f) * eClk * 0.58f * vacGain;
            float cR = clkR.StepBp(nR, fClk * 1.05f, 0.45f) * eClk * 0.58f * vacGain;
            pPre += fPre * kInvSr; if (fPre > 38.0f) fPre *= fPreMul;
            ePre *= mPre; eClk *= mClk;

            // Phase 2: explosive harmonic strike (14..440ms)
            float exL = 0.0f, exR = 0.0f;
            if (i >= kExplodeAt) {
                float exAtk = std::min(1.0f, (float)(i - kExplodeAt) * (1.0f / 66.0f));
                float rawBoom = fastSin(pBoom) * eBoom;
                float boom = (rawBoom * 1.24f) / (1.0f + 0.36f * std::fabs(rawBoom));
                float shim = 0.86f + 0.14f * fastSin(pShim);
                pShim += 8.6f * kInvSr;
                float spkEnv = eSpk;
                if (i >= skA && i < skA + 280u) spkEnv += 0.35f * (1.0f - (float)(i - skA) * (1.0f / 280.0f));
                if (i >= skB && i < skB + 260u) spkEnv += 0.25f * (1.0f - (float)(i - skB) * (1.0f / 260.0f));
                float sL = spkL.StepHp(nL, fSpk, 0.56f) * spkEnv * 0.42f;
                float sR = spkR.StepHp(nR, fSpk * 1.06f, 0.56f) * spkEnv * 0.42f;
                float chL = (fastSin(p1L) * e1 + fastSin(p2L) * e2 + fastSin(p3L) * e3 + fastSin(p4L) * e4) * shim;
                float chR = (fastSin(p1R) * e1 + fastSin(p2R) * e2 + fastSin(p3R) * e3 + fastSin(p4R) * e4) * shim;
                exL = (boom + chL + sL) * exAtk;
                exR = (boom + chR + sR) * exAtk;
                pBoom += fBoom * kInvSr; if (fBoom > 34.0f) fBoom *= fBoomMul;
                p1L += 587.33f * kInvSr;  p1R += 589.60f * kInvSr;
                p2L += 1174.66f * kInvSr; p2R += 1170.80f * kInvSr;
                p3L += 2349.32f * kInvSr; p3R += 2356.50f * kInvSr;
                p4L += 3520.00f * kInvSr; p4R += 3509.00f * kInvSr;
                eBoom *= mBoom; e1 *= m1; e2 *= m2; e3 *= m3; e4 *= m4; eSpk *= mSpk;
            }

            float outL = softClip((pre + cL + exL) * 1.18f * onset * fade);
            float outR = softClip((pre + cR + exR) * 1.18f * onset * fade);
            dst[i * 2 + 0] = clamp16(outL * 29500.0f);
            dst[i * 2 + 1] = clamp16(outR * 29500.0f);
        }
        store("ink_hit_crit", std::move(buf));
    }

    // 20j. "ink_dash_snap" (~0.17s): crisp cyber-ink dash onset accent
    //      4ms metallic sheath-click + tight pressurized air-whip sweep (3800->620Hz) + 190->85Hz whoosh thump
    {
        const size_t n = (size_t)(kSr * 0.17f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x3C79AC49u, rR = 0x8F2D6E51u;
        Svf whipL, whipR, tickL, tickR;
        const float fTick = svfFreq(5500.0f);
        float pSh1L = 0.0f, pSh1R = 0.0f, pSh2 = 0.0f;
        float eSh = 0.56f, eTick = 1.10f;
        const float mSh = std::exp(-240.0f * kInvSr), mTick = std::exp(-360.0f * kInvSr);
        float fWhip = 3800.0f;
        const float fWhipMul = std::pow(620.0f / 3800.0f, 1.0f / (0.135f * kSr));
        float eWhip = 1.12f;
        const float mWhip = std::exp(-22.5f * kInvSr);
        float pThump = 0.0f, fThump = 190.0f;
        const float fThumpMul = std::pow(85.0f / 190.0f, 1.0f / (0.055f * kSr));
        float eThump = 0.62f;
        const float mThump = std::exp(-30.0f * kInvSr);
        for (size_t i = 0; i < n; ++i) {
            float u = (float)i / (float)n;
            float onset = (i < 16u) ? ((float)i * (1.0f / 16.0f)) : 1.0f; // ultra-snappy 0.36ms frame-1 bite
            float fade = applyTailFade(u);
            float nL = nextNoise(rL), nR = nextNoise(rR);

            // Ultra-fast 4ms metallic sheath-click
            float shL = (fastSin(pSh1L) * 0.62f + fastSin(pSh2) * 0.38f) * eSh +
                        tickL.StepHp(nL, fTick, 0.45f) * eTick * 0.52f;
            float shR = (fastSin(pSh1R) * 0.62f + fastSin(pSh2) * 0.38f) * eSh +
                        tickR.StepHp(nR, fTick * 1.04f, 0.45f) * eTick * 0.52f;
            pSh1L += 4200.0f * kInvSr; pSh1R += 4224.0f * kInvSr; pSh2 += 6420.0f * kInvSr;
            eSh *= mSh; eTick *= mTick;

            // Pressurized air-whip sweep (3800->620Hz) + subtle whoosh thump (190->85Hz)
            float fW = svfFreq(fWhip);
            if (fWhip > 620.0f) fWhip *= fWhipMul;
            float wL = whipL.StepBp(nL, fW, 0.44f) * eWhip * 0.88f;
            float wR = whipR.StepBp(nR, fW * 1.04f, 0.44f) * eWhip * 0.88f;
            float thump = fastSin(pThump) * eThump;
            pThump += fThump * kInvSr; if (fThump > 85.0f) fThump *= fThumpMul;
            eWhip *= mWhip; eThump *= mThump;

            float sL = softClip((shL + wL + thump) * 1.18f * onset * fade);
            float sR = softClip((shR + wR + thump * 0.96f) * 1.18f * onset * fade);
            dst[i * 2 + 0] = clamp16(sL * 29000.0f);
            dst[i * 2 + 1] = clamp16(sR * 29000.0f);
        }
        store("ink_dash_snap", std::move(buf));
    }

    // 20k. "ink_cut_grass" (~0.14s): ultra-crisp silky katana blade slicing bamboo leaves
    //      Quick bright air-snip (5600->2800Hz) + soft leafy rustle scatter (2400..5200Hz organic stereo flutter)
    {
        const size_t n = (size_t)(kSr * 0.14f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x62A9D431u, rR = 0xB84E27F3u;
        Svf snipL, snipR, leafL, leafR, airL, airR;
        const float fLeaf = svfFreq(3350.0f), fAir = svfFreq(4700.0f);
        float fSnip = 5600.0f;
        const float fSnipMul = std::pow(2800.0f / 5600.0f, 1.0f / (0.026f * kSr));
        float eSnip = 0.92f, eLeaf = 0.86f;
        const float mSnip = std::exp(-105.0f * kInvSr), mLeaf = std::exp(-24.0f * kInvSr);
        const size_t f1Off = (size_t)(0.014f * kSr), f2Off = (size_t)(0.040f * kSr), f3Off = (size_t)(0.068f * kSr);
        for (size_t i = 0; i < n; ++i) {
            float u = (float)i / (float)n;
            float onset = (i < 22u) ? ((float)i * (1.0f / 22.0f)) : 1.0f;
            float fade = applyTailFade(u);
            float nL = nextNoise(rL), nR = nextNoise(rR);

            // Silky bright blade air-snip
            float fS = svfFreq(fSnip);
            if (fSnip > 2800.0f) fSnip *= fSnipMul;
            float snL = snipL.StepBp(nL, fS, 0.40f) * eSnip * 0.64f;
            float snR = snipR.StepBp(nR, fS * 1.04f, 0.40f) * eSnip * 0.64f;
            eSnip *= mSnip;

            // Organic staggered bamboo-leaf flutter rustle (2400..5200Hz)
            float flL = 0.52f, flR = 0.52f;
            if (i >= f1Off && i < f1Off + 900u) {
                float p = fastSin((float)(i - f1Off) * (0.5f / 900.0f));
                flL += p * 0.62f; flR += p * 0.28f;
            }
            if (i >= f2Off && i < f2Off + 950u) {
                float p = fastSin((float)(i - f2Off) * (0.5f / 950.0f));
                flL += p * 0.25f; flR += p * 0.64f;
            }
            if (i >= f3Off && i < f3Off + 850u) {
                float p = fastSin((float)(i - f3Off) * (0.5f / 850.0f));
                flL += p * 0.46f; flR += p * 0.36f;
            }
            float lL = (leafL.StepBp(nL, fLeaf, 0.54f) * 0.66f + airL.StepHp(nL, fAir, 0.65f) * 0.34f) * eLeaf * flL;
            float lR = (leafR.StepBp(nR, fLeaf * 1.05f, 0.54f) * 0.66f + airR.StepHp(nR, fAir * 1.04f, 0.65f) * 0.34f) * eLeaf * flR;
            eLeaf *= mLeaf;

            float sL = softClip((snL + lL) * 0.96f * onset * fade);
            float sR = softClip((snR + lR) * 0.96f * onset * fade);
            dst[i * 2 + 0] = clamp16(sL * 23000.0f);
            dst[i * 2 + 1] = clamp16(sR * 23000.0f);
        }
        store("ink_cut_grass", std::move(buf));
    }

    // 20l. "ink_wipe_respawn" (~0.24s): swift dry-brush calligraphy sweep across Xuan paper
    //      Crisp woody onset + sleek sweeping bandpass swoosh (420 -> 1650 -> 320Hz) with dry-bristle texture
    {
        const size_t n = (size_t)(kSr * 0.24f);
        auto buf = makeBuf(n);
        int16_t* dst = reinterpret_cast<int16_t*>(buf->pcm.data());
        uint32_t rL = 0x4E81C3A7u, rR = 0x7A3C18E4u;
        Svf brL, brR, scL, scR;
        const float fSc = svfFreq(1850.0f);
        float pWood = 0.0f, fWood = 315.0f;
        const float fWoodMul = std::pow(180.0f / 315.0f, 1.0f / (0.028f * kSr));
        float eWood = 0.48f, eSc = 0.72f;
        const float mWood = std::exp(-78.0f * kInvSr), mSc = std::exp(-115.0f * kInvSr);
        for (size_t i = 0; i < n; ++i) {
            float u = (float)i / (float)n;
            float onset = (i < 44u) ? ((float)i * (1.0f / 44.0f)) : 1.0f;
            float envIn = (u < 0.14f) ? (0.5f - 0.5f * std::cos(kPi * (u / 0.14f))) : 1.0f;
            float envOut = (u > 0.68f) ? (0.5f + 0.5f * std::cos(kPi * ((u - 0.68f) / 0.32f))) : 1.0f;
            float nL = nextNoise(rL), nR = nextNoise(rR);

            // Arch sweep: 420Hz -> 1650Hz (at u=0.42) -> 320Hz
            float arch = (u < 0.42f)
                ? fastSin((u / 0.42f) * 0.25f)
                : fastSin(0.25f + ((u - 0.42f) / 0.58f) * 0.25f);
            float baseLo = (u < 0.42f) ? 420.0f : 320.0f;
            float sweepHz = baseLo + (1650.0f - baseLo) * arch * arch;
            float fSw = svfFreq(sweepHz);
            float grain = 0.80f + 0.12f * fastSin(u * 6.0f) + 0.08f * fastSin(u * 13.0f + 0.19f);
            float swEnv = envIn * envOut * grain;
            // Subtle stereo brush sweep moving smoothly left -> right across the 0.24s wipe
            float panL = 1.10f - 0.24f * u;
            float panR = 0.86f + 0.24f * u;
            float wL = brL.StepBp(nL, fSw, 0.42f) * swEnv * 1.18f * panL;
            float wR = brR.StepBp(nR, fSw * 1.04f, 0.42f) * swEnv * 1.18f * panR;

            float wood = fastSin(pWood) * eWood;
            float tapL = scL.StepBp(nL, fSc, 0.50f) * eSc * 0.42f;
            float tapR = scR.StepBp(nR, fSc * 1.04f, 0.50f) * eSc * 0.42f;
            pWood += fWood * kInvSr; if (fWood > 180.0f) fWood *= fWoodMul;
            eWood *= mWood; eSc *= mSc;

            float sL = softClip((wL + wood + tapL) * onset);
            float sR = softClip((wR + wood * 0.96f + tapR) * onset);
            dst[i * 2 + 0] = clamp16(sL * 25500.0f);
            dst[i * 2 + 1] = clamp16(sR * 25500.0f);
        }
        store("ink_wipe_respawn", std::move(buf));
    }

    // Join all parallel BGM workers and register buffers cleanly under a single lock
    thLegacyBgm.join();
    thZen.join();
    thCyber.join();
    thDrumBoss.join();
    {
        std::lock_guard<std::mutex> lk(g_soundsMutex);
        m_sounds["ink_bgm_guqin"]       = std::move(bufLegacyGuqin);
        m_sounds["ink_bgm_storm"]       = std::move(bufLegacyStorm);
        m_sounds["ink_bgm_drums"]       = std::move(bufLegacyDrums);
        m_sounds["ink_bgm_zen"]         = std::move(bufZen);
        m_sounds["ink_bgm_cyber_layer"] = std::move(bufCyber);
        m_sounds["ink_bgm_drum_boss"]   = std::move(bufDrumBoss);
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
        g_bgmPosFrac = 0.0;
        g_bgmOverlayPosFrac = 0.0;
        g_bgmOverlayGainTarget.store(0.0f);
        g_bgmOverlayGainCur = 0.0f;
    }
    {
        std::lock_guard<std::mutex> lk(g_soundsMutex);
        m_sounds.clear();
    }
    m_lastPlayMs.clear();
    m_currentMusic.clear();
    m_customMusicFiles.clear();
    m_playingCustomMusic = false;
    g_envLowPassTarget.store(0.0f, std::memory_order_relaxed);
    g_envReverbTarget.store(0.0f, std::memory_order_relaxed);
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

void AudioSystem::SetListenerPosition(float worldX, float worldY, float audibleRadius) {
    m_listenerX = worldX;
    m_listenerY = worldY;
    m_audibleRadius = std::max(64.0f, audibleRadius);
}

void AudioSystem::PlaySoundEffect(const std::string& name, float gain) {
    PlaySoundEffectPan(name, gain, 0.0f);
}

void AudioSystem::PlaySoundEffectPan(const std::string& name, float gain, float pan) {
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

    const float clampedPan = std::max(-1.0f, std::min(1.0f, pan));
    float panL = 1.0f;
    float panR = 1.0f;
    if (std::fabs(clampedPan) > 0.001f) {
        constexpr float kQuarterPi = 0.785398163397f;
        constexpr float kSqrt2 = 1.41421356237f;
        const float theta = (clampedPan + 1.0f) * kQuarterPi;
        panL = std::max(0.0f, std::min(1.4142f, std::cos(theta) * kSqrt2));
        panR = std::max(0.0f, std::min(1.4142f, std::sin(theta) * kSqrt2));
    }

    ActiveVoice vc;
    vc.owner = buf;
    vc.samples = reinterpret_cast<const int16_t*>(buf->pcm.data());
    vc.totalFrames = buf->pcm.size() / (sizeof(int16_t) * kMixChannels);
    vc.posFrames = 0;
    vc.volume = std::max(0.05f, std::min(1.2f, gain));
    vc.panL = panL;
    vc.panR = panR;
    vc.loop = false;

    std::lock_guard<std::mutex> lk(g_mixMutex);
    if (g_sfxVoices.size() >= 24) {
        g_sfxVoices.erase(g_sfxVoices.begin());
    }
    g_sfxVoices.push_back(std::move(vc));
}

void AudioSystem::PlaySoundEffectSpatial(const std::string& name, float worldX, float worldY, float gain) {
    const float dx = worldX - m_listenerX;
    const float dy = worldY - m_listenerY;
    const float dist = std::hypot(dx, dy);
    const float radius = std::max(64.0f, m_audibleRadius);
    const float atten = std::max(0.22f, std::min(1.0f, 1.0f - (dist / radius) * 0.72f));
    const float pan = std::max(-0.88f, std::min(0.88f, dx / (radius * 0.75f)));
    PlaySoundEffectPan(name, gain * atten, pan);
}

void AudioSystem::SetEnvironmentFilter(float lowPassAmount, float reverbAmount) {
    g_envLowPassTarget.store(std::max(0.0f, std::min(1.0f, lowPassAmount)), std::memory_order_relaxed);
    g_envReverbTarget.store(std::max(0.0f, std::min(1.0f, reverbAmount)), std::memory_order_relaxed);
}

float AudioSystem::GetLowPassAmount() const {
    return g_envLowPassTarget.load(std::memory_order_relaxed);
}

float AudioSystem::GetReverbAmount() const {
    return g_envReverbTarget.load(std::memory_order_relaxed);
}

void AudioSystem::RefreshCustomMusicTracks() {
    if (m_customMusicDir.empty()) {
        m_customMusicDir = WinPlatform::GetUserDataDir() + "/music";
    }
    WinPlatform::EnsureDirectoryTree(m_customMusicDir);
    m_customMusicFiles.clear();

    // Evict cached custom music buffers so newly added/edited tracks hot-reload immediately
    {
        std::lock_guard<std::mutex> lk(g_soundsMutex);
        for (auto it = m_sounds.begin(); it != m_sounds.end();) {
            if (it->first.compare(0, 15, "__custom_music:") == 0) {
                it = m_sounds.erase(it);
            } else {
                ++it;
            }
        }
    }

    auto hasAudioExt = [](const std::string& fn) -> bool {
        if (fn.size() < 5) return false;
        std::string ext = fn.substr(fn.size() - 4);
        for (char& ch : ext) {
            if (ch >= 'A' && ch <= 'Z') ch = (char)(ch - 'A' + 'a');
        }
        return (ext == ".ogg" || ext == ".wav");
    };

    std::string pattern = m_customMusicDir + "/*";
    WIN32_FIND_DATAA fd{};
    HANDLE hFind = FindFirstFileA(pattern.c_str(), &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) continue;
            std::string fn(fd.cFileName);
            if (hasAudioExt(fn)) {
                m_customMusicFiles.push_back(std::move(fn));
            }
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);
    }
    std::sort(m_customMusicFiles.begin(), m_customMusicFiles.end());
}

const std::vector<std::string>& AudioSystem::GetCustomMusicFiles() const {
    return m_customMusicFiles;
}

bool AudioSystem::IsPlayingCustomMusic() const {
    return m_playingCustomMusic && g_bgmPlaying.load(std::memory_order_relaxed);
}

bool AudioSystem::LoadCustomMusicBuffer(const std::string& name, std::shared_ptr<SoundBuffer>& outBuf) {
    outBuf.reset();
    if (name.empty()) return false;
    if (name.find("..") != std::string::npos || name.find('/') != std::string::npos || name.find('\\') != std::string::npos) {
        return false;
    }
    if (m_customMusicDir.empty()) {
        m_customMusicDir = WinPlatform::GetUserDataDir() + "/music";
    }
    const std::string cacheKey = "__custom_music:" + name;
    {
        std::lock_guard<std::mutex> lk(g_soundsMutex);
        auto it = m_sounds.find(cacheKey);
        if (it != m_sounds.end() && it->second && !it->second->pcm.empty()) {
            outBuf = it->second;
            return true;
        }
    }

    auto fileExists = [](const std::string& p) -> bool {
        DWORD attr = GetFileAttributesA(p.c_str());
        return (attr != INVALID_FILE_ATTRIBUTES) && ((attr & FILE_ATTRIBUTE_DIRECTORY) == 0);
    };
    auto endsWithCI = [](const std::string& s, const char* suf) -> bool {
        size_t sl = std::strlen(suf);
        if (s.size() < sl) return false;
        for (size_t i = 0; i < sl; ++i) {
            char a = s[s.size() - sl + i];
            char b = suf[i];
            if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
            if (a != b) return false;
        }
        return true;
    };

    auto buf = std::make_shared<SoundBuffer>();
    bool decoded = false;
    if (endsWithCI(name, ".ogg")) {
        std::string p = m_customMusicDir + "/" + name;
        if (fileExists(p)) decoded = DecodeOggVorbis(p, *buf);
    } else if (endsWithCI(name, ".wav")) {
        std::string p = m_customMusicDir + "/" + name;
        if (fileExists(p)) decoded = DecodeWav(p, *buf);
    } else {
        std::string oggPath = m_customMusicDir + "/" + name + ".ogg";
        std::string wavPath = m_customMusicDir + "/" + name + ".wav";
        if (fileExists(oggPath)) {
            decoded = DecodeOggVorbis(oggPath, *buf);
        }
        if (!decoded && fileExists(wavPath)) {
            buf = std::make_shared<SoundBuffer>();
            decoded = DecodeWav(wavPath, *buf);
        }
    }

    if (!decoded || buf->pcm.empty()) return false;
    {
        std::lock_guard<std::mutex> lk(g_soundsMutex);
        m_sounds[cacheKey] = buf;
    }
    outBuf = std::move(buf);
    return true;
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
    g_bgmOverlayPosFrac = 0.0;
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
    std::shared_ptr<SoundBuffer> buf;
    if (LoadCustomMusicBuffer(name, buf)) {
        m_playingCustomMusic = true;
        StartLoopingMusicBuffer(buf);
        return;
    }
    m_playingCustomMusic = false;
    if (!LoadSound(name)) {
        StopMusic();
        return;
    }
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
    std::shared_ptr<SoundBuffer> buf;
    if (LoadCustomMusicBuffer(name, buf)) {
        m_playingCustomMusic = true;
        StartLoopingMusicBuffer(buf);
        return;
    }
    m_playingCustomMusic = false;
    if (!LoadSound(name)) {
        StopMusic();
        return;
    }
    {
        std::lock_guard<std::mutex> lk(g_soundsMutex);
        auto it = m_sounds.find(name);
        if (it != m_sounds.end()) buf = it->second;
    }
    StartLoopingMusicBuffer(buf);
}

void AudioSystem::StopMusic() {
    m_playingCustomMusic = false;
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
        g_bgmPosFrac = 0.0;
        g_bgmOverlayPosFrac = 0.0;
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
    std::shared_ptr<SoundBuffer> buf;
    if (!LoadCustomMusicBuffer(name, buf)) {
        if (!LoadSound(name)) {
            StopMusicOverlay();
            return;
        }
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
        if (g_bgmPlaying.load(std::memory_order_relaxed) && g_bgmVoice.totalFrames > 0 && g_bgmOverlayVoice.totalFrames > 0) {
            g_bgmOverlayPosFrac = std::fmod(g_bgmPosFrac, (double)g_bgmOverlayVoice.totalFrames);
            if (g_bgmOverlayPosFrac < 0.0) g_bgmOverlayPosFrac = 0.0;
            g_bgmOverlayVoice.posFrames = (size_t)g_bgmOverlayPosFrac % g_bgmOverlayVoice.totalFrames;
        } else {
            g_bgmOverlayPosFrac = 0.0;
            g_bgmOverlayVoice.posFrames = 0;
        }
        g_bgmOverlayVoice.volume = 1.0f;
        g_bgmOverlayVoice.loop = true;
        g_currentOverlayMusicId = name;
        g_bgmOverlayGainTarget.store(clamped, std::memory_order_relaxed);
        g_bgmOverlayGainCur = 0.0f; // smooth click-free bloom to initialGain
    }
}

void AudioSystem::StopMusicOverlay() {
    std::shared_ptr<SoundBuffer> oldOv;
    {
        std::lock_guard<std::mutex> lk(g_mixMutex);
        oldOv = std::move(g_bgmOverlayVoice.owner);
        g_bgmOverlayVoice = ActiveVoice{};
        g_currentOverlayMusicId.clear();
        g_bgmOverlayPosFrac = 0.0;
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

bool AudioSystem::GetMusicBeatInfo(float bpm, int& outBeatIndex, float& outBeatPhase, float& outDownbeatPulse) const {
    outBeatIndex = 0;
    outBeatPhase = 0.0f;
    outDownbeatPulse = 0.0f;
    if (bpm <= 0.0f || !IsMusicPlaying() || !g_mixerRunning.load(std::memory_order_relaxed)) {
        return false;
    }
    float curSec = 0.0f;
    float totalSec = 0.0f;
    if (!GetMusicPlaybackTime(curSec, totalSec) || totalSec <= 0.001f) {
        return false;
    }
    const double beatDur = 60.0 / (double)bpm;
    const double exactBeats = (double)curSec / beatDur;
    const double floorBeats = std::floor(exactBeats);
    const int beatIdx = (int)floorBeats;
    const float phase = std::max(0.0f, std::min(0.999999f, (float)(exactBeats - floorBeats)));
    constexpr float kDecayRate = 6.0f;
    constexpr float kTailFloor = 0.002478752f; // exp(-6.0f)
    const float rawEnv = std::exp(-phase * kDecayRate);
    const float beatEnv = std::max(0.0f, (rawEnv - kTailFloor) / (1.0f - kTailFloor));
    const int beatInBar = ((beatIdx % 4) + 4) % 4;
    const float barWeight = (beatInBar == 0) ? 1.0f : ((beatInBar == 2) ? 0.85f : 0.72f);
    outBeatIndex = beatIdx;
    outBeatPhase = phase;
    outDownbeatPulse = std::max(0.0f, std::min(1.0f, beatEnv * barWeight));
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
        { "music_bonusworld_05",  "Bonus 5/6: ZX Dark",  "奖励 5/6 · 暗夜",  0 },
        { "ink_bgm_zen",          "Ink: Zen Pavilion",   "水墨 · 禅意古筝",  0 },
        { "ink_bgm_cyber_layer",  "Ink: Cyber Surge",    "水墨 · 赛博战意",  0 },
        { "ink_bgm_drum_boss",    "Ink: Drum Demon 120", "水墨 · 鼓魔战鼓",  0 }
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
        { "ink_dash", "Ink Dash", "水墨冲刺", 0 },
        { "ink_dash_snap", "Dash Snap", "瞬闪鞘鸣", 0 },
        { "ink_slash", "Ink Slash", "水墨剑斩", 0 },
        { "ink_hit_heavy", "Heavy Slash Hit", "重斩击中", 0 },
        { "ink_hit_boss", "Boss Armor Hit", "首领斩击", 0 },
        { "ink_hit_crit", "Critical Cleave", "会心断钢", 0 },
        { "ink_pogo_metal", "Steel Pogo", "精钢下劈", 0 },
        { "ink_parry_perfect", "Perfect Parry", "完美弹反", 0 },
        { "ink_step_wood_0", "Step Wood", "木桥脚步", 0 },
        { "ink_step_wet_0", "Step Wet", "雨石脚步", 0 },
        { "ink_step_metal_0", "Step Metal", "锻铁脚步", 0 },
        { "ink_step_ice_0", "Step Ice", "冰玉脚步", 0 },
        { "ink_step_underwater_0", "Step Sunken", "水下脚步", 0 },
        { "ink_step_stone_0", "Step Stone", "青石脚步", 0 },
        { "ink_land_wood", "Land Wood", "木桥落地", 0 },
        { "ink_land_wet", "Land Wet", "雨石落地", 0 },
        { "ink_land_metal", "Land Metal", "锻铁落地", 0 },
        { "ink_land_ice", "Land Ice", "冰玉落地", 0 },
        { "ink_land_underwater", "Land Sunken", "水下落地", 0 },
        { "ink_land_stone", "Land Stone", "青石落地", 0 },
        { "ink_wall_slide", "Wall Slide", "壁面摩擦", 0 },
        { "ink_wipe_respawn", "Ink Respawn", "墨迹重绘", 0 },
        // 1: MECH (18 + 4 Ink)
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
        { "ink_bell_resonance", "Temple Bell", "青铜古钟", 1 },
        { "ink_boost_ring", "Wind Boost", "青玉风环", 1 },
        { "ink_prism_split", "Prism Split", "折光晶棱", 1 },
        { "ink_boss_crack", "Boss Crack", "首领破甲", 1 },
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
        { "ink_water_splash", "Ink Splash", "墨池水花", 3 },
        { "ink_cut_grass", "Cut Bamboo", "剑斩翠竹", 3 },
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
