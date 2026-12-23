#pragma once
#include "DspUtils.h"
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>

namespace mateo::dsp {

struct DoublerParams {
    bool enabled = false;
    int voices = 2;          // 2 or 4
    float detuneCents = 12.0f; // 0..40 cents
    float delayMs = 22.0f;     // 4..55 ms
    float widthPct = 85.0f;    // 0..100%
    float humanizePct = 35.0f; // 0..100%
    float lowCutHz = 180.0f;   // 60..600 Hz
    float mix = 32.0f;         // 0..100%
};

class DoublerModule {
public:
    void prepare(double sampleRate) {
        sr = std::max(8000.0, sampleRate);
        const int size = static_cast<int>(sr * 0.12) + 64;
        buf.assign(size, 0.0f);
        mixSmoother.prepare(sr, 15.0f);
        reset();
    }

    void reset() {
        std::fill(buf.begin(), buf.end(), 0.0f);
        writeIdx = 0;
        phases = {0.0f, 0.25f, 0.53f, 0.78f};
        hpfL.setHighPass(sr, 180.0f, 0.707f);
        hpfR.setHighPass(sr, 180.0f, 0.707f);
        hpfL.reset();
        hpfR.reset();
        lastLowCut = 180.0f;
        mixSmoother.reset(0.0f);
        idle = true;
    }

    void process(float* left, float* right, int numSamples, const DoublerParams& p) noexcept {
        if (numSamples <= 0 || buf.empty()) return;
        if (!p.enabled && mixSmoother.current < 1.0e-4f) { if (!idle) reset(); return; }
        idle = false;

        if (std::abs(p.lowCutHz - lastLowCut) > 1.0f) {
            hpfL.setHighPass(sr, p.lowCutHz, 0.707f);
            hpfR.setHighPass(sr, p.lowCutHz, 0.707f);
            lastLowCut = p.lowCutHz;
        }

        const int size = static_cast<int>(buf.size());
        const int numVoices = (p.voices >= 4) ? 4 : 2;
        const float baseDelay = clampf(p.delayMs, 4.0f, 55.0f) * 0.001f * static_cast<float>(sr);
        const float modDepth = (clampf(p.detuneCents, 0.0f, 40.0f) / 18.0f) * 0.0014f * static_cast<float>(sr);
        const float human = clampf(p.humanizePct * 0.01f, 0.0f, 1.0f);
        const float width = clampf(p.widthPct * 0.01f, 0.0f, 1.0f);
        const float targetMix = p.enabled ? clampf(p.mix * 0.01f, 0.0f, 1.0f) : 0.0f;

        static constexpr std::array<float, 4> kRates = {0.43f, 0.59f, 0.73f, 0.91f};
        static constexpr std::array<float, 4> kDelayMult = {0.72f, 1.13f, 0.89f, 1.37f};
        static constexpr std::array<float, 4> kPans = {-0.95f, 0.95f, -0.55f, 0.55f};

        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(left[i]);
            const float inR = right ? sanitize(right[i]) : inL;
            const float mono = 0.5f * (inL + inR);
            buf[writeIdx] = mono;

            float dblL = 0.0f, dblR = 0.0f;
            const float norm = 1.0f / std::sqrt(static_cast<float>(numVoices));

            for (int v = 0; v < numVoices; ++v) {
                const float rate = kRates[v] * (0.6f + 0.8f * human);
                phases[v] += rate / static_cast<float>(sr);
                if (phases[v] >= 1.0f) phases[v] -= 1.0f;

                const float lfo = std::sin(kTwoPi * phases[v]);
                const float d = clampf(baseDelay * kDelayMult[v] + lfo * modDepth * (0.7f + 0.6f * human), 2.0f, static_cast<float>(size - 4));
                const float tap = readLinear(size, d) * norm;

                const float pan = kPans[v] * width;
                const float gL = std::cos((pan + 1.0f) * 0.25f * kPi);
                const float gR = std::sin((pan + 1.0f) * 0.25f * kPi);
                dblL += tap * gL;
                dblR += tap * gR;
            }

            dblL = hpfL.process(dblL);
            dblR = hpfR.process(dblR);

            writeIdx = (writeIdx + 1) % size;
            const float mix = mixSmoother.next(targetMix);
            left[i] = sanitize(inL + dblL * mix * 1.15f);
            if (right) right[i] = sanitize(inR + dblR * mix * 1.15f);
        }
    }

private:
    float readLinear(int size, float delaySamples) const noexcept {
        float rp = static_cast<float>(writeIdx) - delaySamples;
        while (rp < 0.0f) rp += static_cast<float>(size);
        const int i0 = static_cast<int>(rp) % size;
        const int i1 = (i0 + 1) % size;
        const float f = rp - std::floor(rp);
        return buf[i0] + f * (buf[i1] - buf[i0]);
    }

    double sr = 48000.0;
    std::vector<float> buf;
    int writeIdx = 0;
    bool idle = true;
    std::array<float, 4> phases = {0.0f, 0.25f, 0.53f, 0.78f};
    Biquad hpfL, hpfR;
    float lastLowCut = 180.0f;
    OnePoleSmoother mixSmoother;
};

} // namespace mateo::dsp
