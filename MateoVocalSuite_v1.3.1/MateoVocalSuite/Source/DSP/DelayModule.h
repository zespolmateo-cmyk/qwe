#pragma once
#include "DspUtils.h"
#include <atomic>
#include <vector>
#include <cmath>
#include <algorithm>

namespace mateo::dsp {

struct DelayParams {
    bool enabled = false;
    float timeMs = 375.0f;
    bool syncBpm = false;
    int syncDiv = 2;
    double hostBpm = 120.0;
    float feedbackPct = 34.0f;
    bool pingPong = true;
    float lowCutHz = 220.0f;
    float highCutHz = 5200.0f;
    float duckingPct = 35.0f;
    float mix = 24.0f;
};

class DelayModule {
public:
    static inline float computeEffectiveMs(const DelayParams& p) noexcept {
        float effMs = clampf(p.timeMs, 40.0f, 1500.0f);
        if (p.syncBpm && p.hostBpm >= 40.0) {
            static constexpr float kMult[6] = {0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f};
            const int idx = std::clamp(p.syncDiv, 0, 5);
            effMs = clampf(static_cast<float>(60000.0 / p.hostBpm) * kMult[idx], 40.0f, 1900.0f);
        }
        return effMs;
    }

    void prepare(double sampleRate) {
        sr = std::max(8000.0, sampleRate);
        const int size = static_cast<int>(sr * 2.2) + 64;
        bufL.assign(static_cast<size_t>(size), 0.0f);
        bufR.assign(static_cast<size_t>(size), 0.0f);
        delaySmoother.prepare(sr, 45.0f);
        mixSmoother.prepare(sr, 15.0f);
        reset();
    }

    void reset() {
        std::fill(bufL.begin(), bufL.end(), 0.0f);
        std::fill(bufR.begin(), bufR.end(), 0.0f);
        writeIdx = 0;
        duckEnv = 0.0f;
        hpL.reset(); hpR.reset();
        lpL.reset(); lpR.reset();
        lastHp = lastLp = -1.0f;
        delaySmoother.reset(static_cast<float>(sr * 0.375));
        mixSmoother.reset(0.0f);
        idle = true;
        effectiveDelayMs.store(375.0f, std::memory_order_relaxed);
    }

    void process(float* left, float* right, int numSamples, const DelayParams& p) noexcept {
        const float effMs = computeEffectiveMs(p);
        effectiveDelayMs.store(effMs, std::memory_order_relaxed);
        if (numSamples <= 0 || bufL.empty()) return;
        if (!p.enabled && mixSmoother.current < 1.0e-4f) { if (!idle) { reset(); effectiveDelayMs.store(effMs, std::memory_order_relaxed); } return; }
        if (idle) { delaySmoother.reset(effMs * 0.001f * static_cast<float>(sr)); idle = false; }

        if (std::abs(p.lowCutHz - lastHp) > 1.0f || std::abs(p.highCutHz - lastLp) > 2.0f) {
            hpL.setHighPass(sr, p.lowCutHz, 0.707f);
            hpR.setHighPass(sr, p.lowCutHz, 0.707f);
            lpL.setLowPass(sr, p.highCutHz, 0.707f);
            lpR.setLowPass(sr, p.highCutHz, 0.707f);
            lastHp = p.lowCutHz;
            lastLp = p.highCutHz;
        }

        const int size = static_cast<int>(bufL.size());
        const float targetDelaySamples = clampf(effMs * 0.001f * static_cast<float>(sr), 16.0f, static_cast<float>(size - 16));
        const float fb = clampf(p.feedbackPct * 0.01f, 0.0f, 0.92f);
        const float duckAmt = clampf(p.duckingPct * 0.01f, 0.0f, 1.0f);
        const float targetMix = p.enabled ? clampf(p.mix * 0.01f, 0.0f, 1.0f) : 0.0f;
        const float duckUp = coeffAt(0.94f, sr), duckDown = coeffAt(0.9992f, sr);

        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(left[i]);
            const float inR = right ? sanitize(right[i]) : inL;
            const float det = std::max(std::abs(inL), std::abs(inR));

            duckEnv = (det > duckEnv) ? (duckUp * duckEnv + (1.0f - duckUp) * det)
                                      : (duckDown * duckEnv + (1.0f - duckDown) * det);
            const float duckGain = 1.0f - clampf(duckEnv * 4.2f, 0.0f, 0.85f) * duckAmt;

            const float dSamples = delaySmoother.next(targetDelaySamples);
            const float tapL = readLinear(bufL, size, dSamples);
            const float tapR = readLinear(bufR, size, dSamples);

            const float fbL = lpL.process(hpL.process(softTanh(tapL * 1.1f) / 1.1f));
            const float fbR = lpR.process(hpR.process(softTanh(tapR * 1.1f) / 1.1f));

            if (p.pingPong) {
                const float monoIn = 0.5f * (inL + inR);
                bufL[static_cast<size_t>(writeIdx)] = sanitize(monoIn + fbR * fb);
                bufR[static_cast<size_t>(writeIdx)] = sanitize(fbL * fb);
            } else {
                bufL[static_cast<size_t>(writeIdx)] = sanitize(inL + fbL * fb);
                bufR[static_cast<size_t>(writeIdx)] = sanitize(inR + fbR * fb);
            }

            writeIdx = (writeIdx + 1) % size;
            const float mix = mixSmoother.next(targetMix);
            left[i] = sanitize(inL + tapL * mix * duckGain);
            if (right) right[i] = sanitize(inR + tapR * mix * duckGain);
        }
    }

    float getEffectiveDelayMs() const noexcept { return effectiveDelayMs.load(std::memory_order_relaxed); }

private:
    float readLinear(const std::vector<float>& b, int size, float d) const noexcept {
        float rp = static_cast<float>(writeIdx) - d;
        while (rp < 0.0f) rp += static_cast<float>(size);
        const int i0 = static_cast<int>(rp) % size;
        const int i1 = (i0 + 1) % size;
        const float f = rp - std::floor(rp);
        return b[static_cast<size_t>(i0)] + f * (b[static_cast<size_t>(i1)] - b[static_cast<size_t>(i0)]);
    }

    double sr = 48000.0;
    std::vector<float> bufL, bufR;
    int writeIdx = 0;
    bool idle = true;
    float duckEnv = 0.0f;
    Biquad hpL, hpR, lpL, lpR;
    float lastHp = -1.0f, lastLp = -1.0f;
    OnePoleSmoother delaySmoother, mixSmoother;
    std::atomic<float> effectiveDelayMs{375.0f};
};

} // namespace mateo::dsp
