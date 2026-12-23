#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <array>
#include <complex>

namespace mateo::dsp {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

inline float sanitize(float x) noexcept {
    if (!std::isfinite(x)) return 0.0f;
    if (std::abs(x) < 1.0e-24f) return 0.0f;
    return std::clamp(x, -16.0f, 16.0f);
}

inline float dbToLin(float db) noexcept {
    return std::pow(10.0f, db * 0.05f);
}

inline float linToDb(float lin) noexcept {
    return 20.0f * std::log10(std::max(std::abs(lin), 1.0e-6f));
}

inline float clampf(float x, float lo, float hi) noexcept {
    return std::clamp(x, lo, hi);
}

// Wspolczynnik wygladzania podany dla 48 kHz, przeliczony na biezaca czestotliwosc probkowania
inline float coeffAt(float coeff48k, double sr) noexcept {
    return std::pow(coeff48k, static_cast<float>(48000.0 / sr));
}

inline float softTanh(float x) noexcept {
    return std::tanh(std::clamp(x, -8.0f, 8.0f));
}

inline float midiToFreq(float midiNote) noexcept {
    return 440.0f * std::pow(2.0f, (midiNote - 69.0f) / 12.0f);
}

inline float freqToMidi(float freqHz) noexcept {
    if (freqHz <= 1.0f) return 0.0f;
    return 69.0f + 12.0f * std::log2(freqHz / 440.0f);
}

struct OnePoleSmoother {
    float current = 0.0f;
    float alpha = 0.05f;

    void prepare(double sampleRate, float timeMs) noexcept {
        if (sampleRate <= 0.0 || timeMs <= 0.05f) {
            alpha = 1.0f;
            return;
        }
        const float coeff = std::exp(-1.0f / (static_cast<float>(sampleRate) * (timeMs * 0.001f)));
        alpha = 1.0f - coeff;
    }

    void reset(float value) noexcept { current = value; }

    float next(float target) noexcept {
        const float moved = current + alpha * (target - current);
        current = (moved == current) ? target : moved;   // dojdz dokladnie do celu
        if (std::abs(current) < 1.0e-20f && target == 0.0f) current = 0.0f;
        return current;
    }
};

struct Biquad {
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;

    void reset() noexcept { z1 = 0.0f; z2 = 0.0f; }

    void setRaw(float nb0, float nb1, float nb2, float na1, float na2) noexcept {
        b0 = nb0; b1 = nb1; b2 = nb2; a1 = na1; a2 = na2;
    }

    void setLowPass(double sr, float freqHz, float q = 0.7071f) noexcept {
        const float f = clampf(freqHz, 20.0f, static_cast<float>(sr) * 0.45f);
        const float w0 = kTwoPi * f / static_cast<float>(sr);
        const float cw = std::cos(w0);
        const float sw = std::sin(w0);
        const float alpha = sw / (2.0f * std::max(0.1f, q));
        const float invA0 = 1.0f / (1.0f + alpha);
        b0 = (1.0f - cw) * 0.5f * invA0;
        b1 = (1.0f - cw) * invA0;
        b2 = b0;
        a1 = -2.0f * cw * invA0;
        a2 = (1.0f - alpha) * invA0;
    }

    void setHighPass(double sr, float freqHz, float q = 0.7071f) noexcept {
        const float f = clampf(freqHz, 15.0f, static_cast<float>(sr) * 0.45f);
        const float w0 = kTwoPi * f / static_cast<float>(sr);
        const float cw = std::cos(w0);
        const float sw = std::sin(w0);
        const float alpha = sw / (2.0f * std::max(0.1f, q));
        const float invA0 = 1.0f / (1.0f + alpha);
        b0 = (1.0f + cw) * 0.5f * invA0;
        b1 = -(1.0f + cw) * invA0;
        b2 = b0;
        a1 = -2.0f * cw * invA0;
        a2 = (1.0f - alpha) * invA0;
    }

    void setBandPass(double sr, float freqHz, float q = 1.4f) noexcept {
        const float f = clampf(freqHz, 20.0f, static_cast<float>(sr) * 0.45f);
        const float w0 = kTwoPi * f / static_cast<float>(sr);
        const float cw = std::cos(w0);
        const float sw = std::sin(w0);
        const float alpha = sw / (2.0f * std::max(0.1f, q));
        const float invA0 = 1.0f / (1.0f + alpha);
        b0 = alpha * invA0;
        b1 = 0.0f;
        b2 = -alpha * invA0;
        a1 = -2.0f * cw * invA0;
        a2 = (1.0f - alpha) * invA0;
    }

    void setPeak(double sr, float freqHz, float q, float gainDb) noexcept {
        const float f = clampf(freqHz, 20.0f, static_cast<float>(sr) * 0.45f);
        const float A = std::pow(10.0f, clampf(gainDb, -24.0f, 24.0f) * 0.025f);
        const float w0 = kTwoPi * f / static_cast<float>(sr);
        const float cw = std::cos(w0);
        const float sw = std::sin(w0);
        const float alpha = sw / (2.0f * std::max(0.1f, q));
        const float invA0 = 1.0f / (1.0f + alpha / A);
        b0 = (1.0f + alpha * A) * invA0;
        b1 = (-2.0f * cw) * invA0;
        b2 = (1.0f - alpha * A) * invA0;
        a1 = (-2.0f * cw) * invA0;
        a2 = (1.0f - alpha / A) * invA0;
    }

    void setLowShelf(double sr, float freqHz, float gainDb, float slope = 0.9f) noexcept {
        const float f = clampf(freqHz, 20.0f, static_cast<float>(sr) * 0.45f);
        const float A = std::pow(10.0f, clampf(gainDb, -24.0f, 24.0f) * 0.025f);
        const float w0 = kTwoPi * f / static_cast<float>(sr);
        const float cw = std::cos(w0);
        const float sw = std::sin(w0);
        const float alpha = sw * 0.5f * std::sqrt(std::max(0.01f, (A + 1.0f / A) * (1.0f / slope - 1.0f) + 2.0f));
        const float twoSqrtAAlpha = 2.0f * std::sqrt(A) * alpha;
        const float invA0 = 1.0f / ((A + 1.0f) + (A - 1.0f) * cw + twoSqrtAAlpha);
        b0 = A * ((A + 1.0f) - (A - 1.0f) * cw + twoSqrtAAlpha) * invA0;
        b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cw) * invA0;
        b2 = A * ((A + 1.0f) - (A - 1.0f) * cw - twoSqrtAAlpha) * invA0;
        a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cw) * invA0;
        a2 = ((A + 1.0f) + (A - 1.0f) * cw - twoSqrtAAlpha) * invA0;
    }

    void setHighShelf(double sr, float freqHz, float gainDb, float slope = 0.9f) noexcept {
        const float f = clampf(freqHz, 20.0f, static_cast<float>(sr) * 0.45f);
        const float A = std::pow(10.0f, clampf(gainDb, -24.0f, 24.0f) * 0.025f);
        const float w0 = kTwoPi * f / static_cast<float>(sr);
        const float cw = std::cos(w0);
        const float sw = std::sin(w0);
        const float alpha = sw * 0.5f * std::sqrt(std::max(0.01f, (A + 1.0f / A) * (1.0f / slope - 1.0f) + 2.0f));
        const float twoSqrtAAlpha = 2.0f * std::sqrt(A) * alpha;
        const float invA0 = 1.0f / ((A + 1.0f) - (A - 1.0f) * cw + twoSqrtAAlpha);
        b0 = A * ((A + 1.0f) + (A - 1.0f) * cw + twoSqrtAAlpha) * invA0;
        b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cw) * invA0;
        b2 = A * ((A + 1.0f) + (A - 1.0f) * cw - twoSqrtAAlpha) * invA0;
        a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cw) * invA0;
        a2 = ((A + 1.0f) - (A - 1.0f) * cw - twoSqrtAAlpha) * invA0;
    }

    float process(float x) noexcept {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return sanitize(y);
    }

    float magnitudeAt(float freqHz, double sr) const noexcept {
        const float w = kTwoPi * clampf(freqHz, 10.0f, static_cast<float>(sr) * 0.49f) / static_cast<float>(sr);
        const float cw = std::cos(w), sw = std::sin(w);
        const float c2w = std::cos(2.0f * w), s2w = std::sin(2.0f * w);
        const float numRe = b0 + b1 * cw + b2 * c2w;
        const float numIm = -(b1 * sw + b2 * s2w);
        const float denRe = 1.0f + a1 * cw + a2 * c2w;
        const float denIm = -(a1 * sw + a2 * s2w);
        const float numSq = numRe * numRe + numIm * numIm;
        const float denSq = std::max(denRe * denRe + denIm * denIm, 1.0e-12f);
        return std::sqrt(numSq / denSq);
    }
};

// Lightweight radix-2 Hann-windowed 512-point FFT magnitude (dBFS) for GUI spectrum overlay
inline void computeSpectrumDb512(const std::array<float, 512>& timeSamples,
                                 std::array<float, 256>& outDb) noexcept {
    constexpr int N = 512;
    std::array<std::complex<float>, N> a{};
    for (int i = 0; i < N; ++i) {
        const float w = 0.5f - 0.5f * std::cos(kTwoPi * static_cast<float>(i) / static_cast<float>(N - 1));
        a[static_cast<size_t>(i)] = { sanitize(timeSamples[static_cast<size_t>(i)]) * w, 0.0f };
    }
    for (int i = 1, j = 0; i < N; ++i) {
        int bit = N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[static_cast<size_t>(i)], a[static_cast<size_t>(j)]);
    }
    for (int len = 2; len <= N; len <<= 1) {
        const float ang = -kTwoPi / static_cast<float>(len);
        const std::complex<float> wlen(std::cos(ang), std::sin(ang));
        for (int i = 0; i < N; i += len) {
            std::complex<float> w(1.0f, 0.0f);
            for (int j = 0; j < len / 2; ++j) {
                const auto u = a[static_cast<size_t>(i + j)];
                const auto v = a[static_cast<size_t>(i + j + len / 2)] * w;
                a[static_cast<size_t>(i + j)] = u + v;
                a[static_cast<size_t>(i + j + len / 2)] = u - v;
                w *= wlen;
            }
        }
    }
    constexpr float kScale = 4.0f / static_cast<float>(N);
    for (int k = 0; k < N / 2; ++k) {
        const float mag = std::abs(a[static_cast<size_t>(k)]) * kScale;
        outDb[static_cast<size_t>(k)] = clampf(linToDb(mag), -90.0f, 6.0f);
    }
}

struct ScaleTable {
    static constexpr int kNumScales = 9;
    static inline uint16_t getMaskForScale(int rootKey, int scaleIdx) noexcept {
        static constexpr int kIntervals[kNumScales][12] = {
            {1,1,1,1,1,1,1,1,1,1,1,1}, // 0: Chromatyczna
            {1,0,1,0,1,1,0,1,0,1,0,1}, // 1: Dur (Ionian)
            {1,0,1,1,0,1,0,1,1,0,1,0}, // 2: Mol naturalny
            {1,0,1,1,0,1,0,1,1,0,0,1}, // 3: Mol harmoniczny
            {1,0,1,1,0,1,0,1,0,1,0,1}, // 4: Mol melodyczny
            {1,0,1,0,1,0,0,1,0,1,0,0}, // 5: Pentatonika durowa
            {1,0,0,1,0,1,0,1,0,0,1,0}, // 6: Pentatonika molowa
            {1,0,1,1,0,1,0,1,0,1,1,0}, // 7: Dorycka
            {1,0,1,0,1,1,0,1,0,1,1,0}, // 8: Miksolidyjska
        };
        const int s = std::clamp(scaleIdx, 0, kNumScales - 1);
        const int r = ((rootKey % 12) + 12) % 12;
        uint16_t mask = 0;
        for (int semi = 0; semi < 12; ++semi) {
            if (kIntervals[s][semi] != 0) {
                const int pc = (r + semi) % 12;
                mask |= static_cast<uint16_t>(1u << pc);
            }
        }
        return mask;
    }

    static inline const char* noteName(int pitchClass) noexcept {
        static constexpr const char* kNames[12] = {
            "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
        };
        return kNames[((pitchClass % 12) + 12) % 12];
    }
};

} // namespace mateo::dsp
