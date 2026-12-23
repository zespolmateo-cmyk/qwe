#pragma once
#include "DspUtils.h"
#include <atomic>
#include <cmath>
#include <algorithm>
#include <array>

namespace mateo::dsp {

struct EqParams {
    bool enabled = true;
    float hpfHz = 85.0f;
    float lowFreq = 160.0f;
    float lowGain = 0.5f;
    float mid1Freq = 420.0f;
    float mid1Gain = -1.5f;
    float mid1Q = 1.4f;
    float mid2Freq = 2800.0f;
    float mid2Gain = 2.0f;
    float mid2Q = 1.1f;
    float airFreq = 9500.0f;
    float airGain = 2.5f;
    float lpfHz = 18500.0f;
};

class EqModule {
public:
    void prepare(double sampleRate) {
        sr = std::max(8000.0, sampleRate);
        reset();
    }

    void reset() {
        for (auto& b : bandsL) b.reset();
        for (auto& b : bandsR) b.reset();
        specRing.fill(0.0f);
        specWriteIdx.store(0, std::memory_order_relaxed);
        forceUpdate = true;
    }

    void updateCoefficients(const EqParams& p) noexcept {
        bandsL[0].setHighPass(sr, p.hpfHz, 0.707f);
        bandsL[1].setLowShelf(sr, p.lowFreq, p.lowGain, 0.85f);
        bandsL[2].setPeak(sr, p.mid1Freq, p.mid1Q, p.mid1Gain);
        bandsL[3].setPeak(sr, p.mid2Freq, p.mid2Q, p.mid2Gain);
        bandsL[4].setHighShelf(sr, p.airFreq, p.airGain, 0.85f);
        bandsL[5].setLowPass(sr, p.lpfHz, 0.707f);
        for (size_t i = 0; i < bandsL.size(); ++i) {
            bandsR[i].b0 = bandsL[i].b0;
            bandsR[i].b1 = bandsL[i].b1;
            bandsR[i].b2 = bandsL[i].b2;
            bandsR[i].a1 = bandsL[i].a1;
            bandsR[i].a2 = bandsL[i].a2;
        }
        lastParams = p;
        forceUpdate = false;
    }

    void process(float* left, float* right, int numSamples, const EqParams& p) noexcept {
        if (numSamples <= 0) return;

        int wIdx = specWriteIdx.load(std::memory_order_relaxed);
        if (!p.enabled) {
            for (int i = 0; i < numSamples; ++i) {
                const float l = sanitize(left[i]);
                const float r = right ? sanitize(right[i]) : l;
                specRing[static_cast<size_t>(wIdx)] = 0.5f * (l + r);
                wIdx = (wIdx + 1) & 511;
            }
            specWriteIdx.store(wIdx, std::memory_order_release);
            return;
        }

        if (forceUpdate || paramsChanged(p)) {
            updateCoefficients(p);
        }

        for (int i = 0; i < numSamples; ++i) {
            float l = sanitize(left[i]);
            float r = right ? sanitize(right[i]) : l;
            for (size_t b = 0; b < bandsL.size(); ++b) {
                l = bandsL[b].process(l);
                r = bandsR[b].process(r);
            }
            l = sanitize(l);
            r = sanitize(r);
            left[i] = l;
            if (right) right[i] = r;
            specRing[static_cast<size_t>(wIdx)] = 0.5f * (l + r);
            wIdx = (wIdx + 1) & 511;
        }
        specWriteIdx.store(wIdx, std::memory_order_release);
    }

    void copySpectrumWindow(std::array<float, 512>& out) const noexcept {
        const int wIdx = specWriteIdx.load(std::memory_order_acquire);
        for (int i = 0; i < 512; ++i) {
            out[static_cast<size_t>(i)] = specRing[static_cast<size_t>((wIdx + i) & 511)];
        }
    }

    double getSampleRate() const noexcept { return sr; }

    float getMagnitudeDb(float freqHz, const EqParams& p) const noexcept {
        std::array<Biquad, 6> tmp;
        tmp[0].setHighPass(sr, p.hpfHz, 0.707f);
        tmp[1].setLowShelf(sr, p.lowFreq, p.lowGain, 0.85f);
        tmp[2].setPeak(sr, p.mid1Freq, p.mid1Q, p.mid1Gain);
        tmp[3].setPeak(sr, p.mid2Freq, p.mid2Q, p.mid2Gain);
        tmp[4].setHighShelf(sr, p.airFreq, p.airGain, 0.85f);
        tmp[5].setLowPass(sr, p.lpfHz, 0.707f);
        float mag = 1.0f;
        for (const auto& b : tmp) mag *= b.magnitudeAt(freqHz, sr);
        return linToDb(mag);
    }

private:
    bool paramsChanged(const EqParams& p) const noexcept {
        return std::abs(p.hpfHz - lastParams.hpfHz) > 0.2f ||
               std::abs(p.lowFreq - lastParams.lowFreq) > 0.2f ||
               std::abs(p.lowGain - lastParams.lowGain) > 0.02f ||
               std::abs(p.mid1Freq - lastParams.mid1Freq) > 0.5f ||
               std::abs(p.mid1Gain - lastParams.mid1Gain) > 0.02f ||
               std::abs(p.mid1Q - lastParams.mid1Q) > 0.01f ||
               std::abs(p.mid2Freq - lastParams.mid2Freq) > 0.5f ||
               std::abs(p.mid2Gain - lastParams.mid2Gain) > 0.02f ||
               std::abs(p.mid2Q - lastParams.mid2Q) > 0.01f ||
               std::abs(p.airFreq - lastParams.airFreq) > 0.5f ||
               std::abs(p.airGain - lastParams.airGain) > 0.02f ||
               std::abs(p.lpfHz - lastParams.lpfHz) > 1.0f;
    }

    double sr = 48000.0;
    std::array<Biquad, 6> bandsL{}, bandsR{};
    std::array<float, 512> specRing{};
    std::atomic<int> specWriteIdx{0};
    EqParams lastParams{};
    bool forceUpdate = true;
};

} // namespace mateo::dsp
