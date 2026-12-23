#pragma once
#include "DspUtils.h"
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>

namespace mateo::dsp {

struct ReverbParams {
    bool enabled = true;
    float sizePct = 58.0f;       // 0..100%
    float decaySec = 2.1f;       // 0.3..8.0 s
    float preDelayMs = 24.0f;    // 0..140 ms
    float dampingPct = 42.0f;    // 0..100%
    float widthPct = 90.0f;      // 0..100%
    float lowCutHz = 180.0f;     // 40..600 Hz
    float duckingPct = 25.0f;    // 0..100%
    float mix = 22.0f;           // 0..100%
};

class ReverbModule {
public:
    void prepare(double sampleRate) {
        sr = std::max(8000.0, sampleRate);
        const double k = sr / 44100.0;
        preDelayBuf.assign(static_cast<size_t>(sr * 0.18) + 32, 0.0f);
        static constexpr std::array<int, kCombs> kCombBase = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
        static constexpr std::array<int, kAps> kApBase = {556, 441, 341, 225};
        for (size_t i = 0; i < kCombs; ++i) {
            combL[i].init(kCombBase[i] * k, 1.35);
            combR[i].init((kCombBase[i] + 23) * k, 1.35);
        }
        for (size_t i = 0; i < kAps; ++i) {
            apL[i].init(static_cast<int>(kApBase[i] * k));
            apR[i].init(static_cast<int>((kApBase[i] + 23) * k));
        }
        mixSmoother.prepare(sr, 15.0f);
        duckUp = coeffAt(0.94f, sr); duckDown = coeffAt(0.9990f, sr);
        reset();
    }

    void reset() {
        std::fill(preDelayBuf.begin(), preDelayBuf.end(), 0.0f);
        for (auto& c : combL) c.reset();
        for (auto& c : combR) c.reset();
        for (auto& a : apL) a.reset();
        for (auto& a : apR) a.reset();
        hpf.reset(); lastLowCut = -1.0f;
        preWrite = 0; duckEnv = 0.0f; lastSize = -1.0f; lastDecay = lastDamp = -1.0f;
        mixSmoother.reset(0.0f);
        idle = true;
    }

    void process(float* left, float* right, int numSamples, const ReverbParams& p) noexcept {
        if (numSamples <= 0 || preDelayBuf.empty()) return;
        if (!p.enabled && mixSmoother.current < 1.0e-4f) { if (!idle) reset(); return; }
        idle = false;

        if (std::abs(p.lowCutHz - lastLowCut) > 1.0f) { hpf.setHighPass(sr, p.lowCutHz, 0.707f); lastLowCut = p.lowCutHz; }
        const bool sizeMoved = std::abs(p.sizePct - lastSize) > 0.01f;
        if (sizeMoved || std::abs(p.decaySec - lastDecay) > 0.001f || std::abs(p.dampingPct - lastDamp) > 0.01f) {
            // wielkosc pomieszczenia zmienia dlugosc odbic, czas wybrzmiewania liczony jest dokladnie (RT60)
            const double sz = 0.65 + 0.70 * clampf(p.sizePct * 0.01f, 0.0f, 1.0f);
            const double rt = clampf(p.decaySec, 0.2f, 12.0f), hfRatio = 1.0 - 0.85 * clampf(p.dampingPct * 0.01f, 0.0f, 1.0f);
            double g2 = 0.0;
            for (size_t i = 0; i < kCombs; ++i) {
                g2 += combL[i].set(sz, rt, hfRatio, sr, lastSize < 0.0f);
                combR[i].set(sz, rt, hfRatio, sr, lastSize < 0.0f);
            }
            level = static_cast<float>(0.50 * std::sqrt(std::max(0.02, 1.0 - g2 / kCombs)));
            lastSize = p.sizePct; lastDecay = p.decaySec; lastDamp = p.dampingPct;
        }

        const int preSize = static_cast<int>(preDelayBuf.size());
        const int preSamples = std::clamp(static_cast<int>(p.preDelayMs * 0.001f * sr), 0, preSize - 4);
        const float width = clampf(p.widthPct * 0.01f, 0.0f, 1.0f);
        const float duckAmt = clampf(p.duckingPct * 0.01f, 0.0f, 1.0f);
        const float targetMix = p.enabled ? clampf(p.mix * 0.01f, 0.0f, 1.0f) : 0.0f;

        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(left[i]);
            const float inR = right ? sanitize(right[i]) : inL;
            const float det = std::max(std::abs(inL), std::abs(inR));
            const float dk = det > duckEnv ? duckUp : duckDown;
            duckEnv = dk * duckEnv + (1.0f - dk) * det;
            const float duckGain = 1.0f - clampf(duckEnv * 4.0f, 0.0f, 0.80f) * duckAmt;

            preDelayBuf[static_cast<size_t>(preWrite)] = hpf.process(0.5f * (inL + inR)) * level;
            const float preIn = preDelayBuf[static_cast<size_t>((preWrite - preSamples + preSize) % preSize)];
            preWrite = (preWrite + 1) % preSize;

            float sumL = 0.0f, sumR = 0.0f;
            for (auto& c : combL) sumL += c.process(preIn);
            for (auto& c : combR) sumR += c.process(preIn);
            for (auto& a : apL) sumL = a.process(sumL);
            for (auto& a : apR) sumR = a.process(sumR);

            const float mid = 0.5f * (sumL + sumR), side = 0.5f * (sumL - sumR) * width;
            const float g = mixSmoother.next(targetMix) * duckGain;
            left[i] = sanitize(inL + (mid + side) * g);
            if (right) right[i] = sanitize(inR + (mid - side) * g);
        }
    }

private:
    static constexpr size_t kCombs = 8, kAps = 4;

    struct Comb {
        std::vector<float> buf;
        int w = 0;
        double base = 1000.0;
        float len = 1000.0f, target = 1000.0f, store = 0.0f, fb = 0.5f, pole = 0.0f;
        void init(double baseLen, double maxMul) { base = baseLen; buf.assign(static_cast<size_t>(baseLen * maxMul) + 8, 0.0f); reset(); }
        void reset() { std::fill(buf.begin(), buf.end(), 0.0f); w = 0; store = 0.0f; }
        double set(double mul, double rt, double hfRatio, double sampleRate, bool snap) noexcept {
            target = static_cast<float>(std::clamp(std::round(base * mul), 16.0, static_cast<double>(buf.size() - 4)));
            if (snap) len = target;
            const double g = std::pow(10.0, -3.0 * target / (sampleRate * rt));
            const double r = std::pow(10.0, -3.0 * target / (sampleRate * rt) * (1.0 / hfRatio - 1.0));
            fb = static_cast<float>(g);
            pole = static_cast<float>((1.0 - r) / (1.0 + r));
            return g * g;
        }
        float process(float in) noexcept {
            const int size = static_cast<int>(buf.size());
            float out;
            if (len == target) {
                int r = w - static_cast<int>(len); if (r < 0) r += size;
                out = buf[static_cast<size_t>(r)];
            } else {
                len += std::clamp(target - len, -0.02f, 0.02f);
                float rp = static_cast<float>(w) - len; if (rp < 0.0f) rp += static_cast<float>(size);
                const int i0 = std::min(size - 1, static_cast<int>(rp)), i1 = (i0 + 1) % size;
                const float f = rp - static_cast<float>(i0);
                out = buf[static_cast<size_t>(i0)] + f * (buf[static_cast<size_t>(i1)] - buf[static_cast<size_t>(i0)]);
            }
            store = out + pole * (store - out);
            buf[static_cast<size_t>(w)] = sanitize(in + store * fb);
            if (++w >= size) w = 0;
            return out;
        }
    };

    struct Allpass {
        std::vector<float> buf;
        int idx = 0;
        void init(int len) { buf.assign(static_cast<size_t>(std::max(16, len)), 0.0f); idx = 0; }
        void reset() { std::fill(buf.begin(), buf.end(), 0.0f); idx = 0; }
        float process(float in) noexcept {
            const float b = buf[static_cast<size_t>(idx)], v = in + b * 0.5f;
            buf[static_cast<size_t>(idx)] = sanitize(v);
            if (++idx >= static_cast<int>(buf.size())) idx = 0;
            return b - 0.5f * v;
        }
    };

    double sr = 48000.0;
    std::vector<float> preDelayBuf;
    int preWrite = 0;
    std::array<Comb, kCombs> combL{}, combR{};
    std::array<Allpass, kAps> apL{}, apR{};
    Biquad hpf;
    float lastLowCut = -1.0f, lastSize = -1.0f, lastDecay = -1.0f, lastDamp = -1.0f;
    float level = 0.1f, duckEnv = 0.0f, duckUp = 0.94f, duckDown = 0.999f;
    bool idle = true;
    OnePoleSmoother mixSmoother;
};

} // namespace mateo::dsp
