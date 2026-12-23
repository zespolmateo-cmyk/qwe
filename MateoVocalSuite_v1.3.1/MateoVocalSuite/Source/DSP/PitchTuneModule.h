#pragma once
#include "DspUtils.h"
#include <atomic>
#include <vector>
#include <cmath>
#include <algorithm>

namespace mateo::dsp {

struct PitchTuneParams {
    bool enabled = true;
    int key = 7;              // G
    int scale = 1;            // Dur
    bool noteLock = false;
    uint16_t customNoteMask = 0x0FFF;
    int mode = 1;             // 0: Przejrzysty, 1: Naturalny, 2: Nowoczesny, 3: Twarde strojenie
    float pitchPct = 100.0f;  // 0..200% (100% = 0 st, 0% = -12 st, 200% = +12 st)
    float formantPct = 50.0f; // 0..100% (50% = neutral)
    bool preserveVibrato = true;
    bool sibilanceProtect = true;
    float speed = 65.0f;      // 0..100%
    float depth = 80.0f;      // 0..100%
    float expression = 85.0f; // 0..100%
    float transition = 75.0f; // 0..100%
    float mix = 100.0f;       // 0..100%
    bool hqMode = true;
};

class PitchTuneModule {
public:
    void prepare(double sampleRate) {
        sr = std::max(8000.0, sampleRate);
        decim = std::max(1, static_cast<int>(std::lround(sr / 48000.0)));   // analiza zawsze przy ok. 48 kHz
        srA = sr / decim;
        analysisRing.assign(2048, 0.0f);
        analysisWork.assign(2048, 0.0f);
        yinDiff.assign(1024, 0.0f);
        size = 1; while (size < static_cast<int>(sr * 0.08) + 256) size <<= 1;
        bufL.assign(static_cast<size_t>(size), 0.0f);
        bufR.assign(static_cast<size_t>(size), 0.0f);
        xfLen = std::max(16, static_cast<int>(sr * 0.005));
        buildSinc();
        antiAlias.setLowPass(sr, static_cast<float>(srA * 0.18), 0.7071f);
        mixSmoother.prepare(sr, 12.0f);
        formantLowL.reset(); formantLowR.reset(); formantTiltL.reset(); formantTiltR.reset();
        updateFormantFilters(0.0f);
        lastFormantBias = 0.0f;
        centre = 0;
        reset();
        detectedMidi.store(67.0f); detectedCents.store(0.0f); detectedFreqHz.store(392.0f);
        targetMidi.store(67); voiced.store(false); sibilant.store(false);
    }

    int getLatencySamples(bool hqMode) const noexcept {
        return static_cast<int>(sr * (hqMode ? 0.018 : 0.011));
    }

    void reset() {
        std::fill(analysisRing.begin(), analysisRing.end(), 0.0f);
        std::fill(bufL.begin(), bufL.end(), 0.0f);
        std::fill(bufR.begin(), bufR.end(), 0.0f);
        writeAnalysisIdx = 0; write = 0; hopCounter = 0; decimCount = 0;
        currentRatio = targetRatio = 1.0f;
        d = static_cast<double>(centre); xfPos = -1; dryFade = 0.0f;
        hasPitchLock = false; period = 0.0f; unvoicedHops = 0;
        sibEnv = fullEnv = prevMono = 0.0f;
        antiAlias.reset();
        formantTiltL.reset(); formantTiltR.reset(); formantLowL.reset(); formantLowR.reset();
        mixSmoother.reset(1.0f);
    }

    // Strojenie jednym glosem: odczyt z linii opozniajacej z inna predkoscia, a gdy odjedzie za daleko,
    // plynny przeskok o cale okresy fali. Droga sucha ma dokladnie zglaszane opoznienie.
    void process(float* left, float* right, int numSamples, const PitchTuneParams& p) noexcept {
        if (numSamples <= 0 || bufL.empty()) return;

        const int wantCentre = getLatencySamples(p.hqMode);
        if (centre != wantCentre) {
            if (centre == 0) { centre = wantCentre; d = centre; }
            else { dryOld = centre; dryFade = 1.0f; centre = wantCentre; }
        }
        const float dryStep = 1.0f / (static_cast<float>(sr) * 0.010f);

        const int winSize = 1536;
        const int hopSize = p.hqMode ? 128 : 192;
        const int maxLag = std::min(static_cast<int>(srA / 70.0), static_cast<int>(yinDiff.size()) - 2);
        const int minLag = std::max(8, static_cast<int>(srA / 1050.0));
        const uint16_t activeMask = p.noteLock
            ? (p.customNoteMask != 0 ? p.customNoteMask : static_cast<uint16_t>(0x0FFF))
            : ScaleTable::getMaskForScale(p.key, p.scale);

        float modeSpeedMul = 1.0f, modeDepthMul = 1.0f, modeTransMs = 25.0f;
        switch (p.mode) {
            case 0: modeSpeedMul = 0.45f; modeDepthMul = 0.70f; modeTransMs = 60.0f; break; // Przejrzysty
            case 1: modeSpeedMul = 0.90f; modeDepthMul = 0.90f; modeTransMs = 30.0f; break; // Naturalny
            case 2: modeSpeedMul = 1.45f; modeDepthMul = 1.00f; modeTransMs = 14.0f; break; // Nowoczesny
            case 3: modeSpeedMul = 4.00f; modeDepthMul = 1.00f; modeTransMs = 1.5f;  break; // Twarde strojenie
            default: break;
        }

        const float manualSemitones = (clampf(p.pitchPct, 0.0f, 200.0f) - 100.0f) * 0.12f; // +/-12 st
        const float manualRatio = std::pow(2.0f, manualSemitones / 12.0f);
        const float formantBias = (clampf(p.formantPct, 0.0f, 100.0f) - 50.0f) / 50.0f;   // -1..+1
        if (std::abs(formantBias - lastFormantBias) > 0.005f) {
            updateFormantFilters(formantBias);
            lastFormantBias = formantBias;
        }

        const float targetMix = p.enabled ? clampf(p.mix * 0.01f, 0.0f, 1.0f) : 0.0f;
        const float attackRate = clampf((p.speed * 0.01f) * modeSpeedMul, 0.04f, 4.0f);
        const float transCoeff = 1.0f - std::exp(-1.0f / std::max(8.0f, static_cast<float>(sr) * 0.001f * (modeTransMs + (100.0f - p.transition) * 0.55f) / std::max(0.25f, attackRate)));
        const float sibCoeff = 1.0f - coeffAt(0.98f, sr);
        const float kFull = 1.0f - coeffAt(1.0f - 0.015f, sr), kSib = 1.0f - coeffAt(1.0f - 0.025f, sr);
        const float hfScale = static_cast<float>(sr / 48000.0);
        const float depthAmt = clampf((p.depth * 0.01f) * modeDepthMul, 0.0f, 1.0f);
        const float exprAmt = clampf(p.expression * 0.01f, 0.0f, 1.0f);

        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(left[i]);
            const float inR = right ? sanitize(right[i]) : inL;
            const float mono = 0.5f * (inL + inR);
            bufL[static_cast<size_t>(write)] = inL;
            bufR[static_cast<size_t>(write)] = inR;

            // wykrywanie sybilantow
            const float hf = (mono - prevMono) * hfScale;
            prevMono = mono;
            fullEnv += kFull * (mono * mono - fullEnv);
            sibEnv += kSib * (hf * hf - sibEnv);
            const bool isSib = p.sibilanceProtect && (sibEnv > 0.62f * std::max(fullEnv, 1.0e-7f)) && (fullEnv > 1.0e-5f);
            if ((i & 31) == 0) sibilant.store(isSib, std::memory_order_relaxed);

            // probka do analizy wysokosci
            const float aa = decim > 1 ? antiAlias.process(mono) : mono;
            if (++decimCount >= decim) {
                decimCount = 0;
                analysisRing[static_cast<size_t>(writeAnalysisIdx)] = aa;
                writeAnalysisIdx = (writeAnalysisIdx + 1) & 2047;
                if (++hopCounter >= hopSize) {
                    hopCounter = 0;
                    analyse(p, winSize, minLag, maxLag, activeMask, isSib, depthAmt, exprAmt, manualSemitones, manualRatio);
                }
            }

            if (isSib) currentRatio += sibCoeff * (manualRatio - currentRatio);
            else       currentRatio += transCoeff * (targetRatio - currentRatio);
            if (std::abs(currentRatio - 1.0f) < 1.0e-6f) currentRatio = 1.0f;

            const float mix = mixSmoother.next(targetMix);

            // droga sucha: dokladnie zglaszane opoznienie
            float dryL = at(bufL, centre), dryR = at(bufR, centre);
            if (dryFade > 0.0f) {
                dryL += dryFade * (at(bufL, dryOld) - dryL);
                dryR += dryFade * (at(bufR, dryOld) - dryR);
                dryFade = std::max(0.0f, dryFade - dryStep);
            }

            float outL = dryL, outR = dryR;
            if (mix > 0.0005f) {
                d += 1.0 - static_cast<double>(currentRatio);
                d = std::clamp(d, kMinDelay, static_cast<double>(size - 64));
                float wetL, wetR;
                readPair(d, right != nullptr, wetL, wetR);
                if (xfPos >= 0) {
                    d2 += 1.0 - static_cast<double>(currentRatio);
                    d2 = std::clamp(d2, kMinDelay, static_cast<double>(size - 64));
                    float nl, nr;
                    readPair(d2, right != nullptr, nl, nr);
                    const float u = (static_cast<float>(xfPos) + 0.5f) / static_cast<float>(xfLenNow);
                    const float g2 = 0.5f - 0.5f * std::cos(kPi * u), g1 = 1.0f - g2;
                    const float norm = 1.0f / std::sqrt(std::max(0.25f, g1 * g1 + g2 * g2 + 2.0f * xfCorr * g1 * g2));
                    wetL = (wetL * g1 + nl * g2) * norm;
                    wetR = (wetR * g1 + nr * g2) * norm;
                    if (++xfPos >= xfLenNow) { xfPos = -1; d = d2; }
                } else maybeJump();

                if (std::abs(formantBias) > 0.01f) {
                    wetL = formantTiltL.process(formantLowL.process(wetL));
                    wetR = formantTiltR.process(formantLowR.process(wetR));
                }
                outL = dryL + (wetL - dryL) * mix;
                outR = dryR + (wetR - dryR) * mix;
            } else { d = centre; xfPos = -1; }

            write = (write + 1) & (size - 1);
            left[i] = sanitize(outL);
            if (right) right[i] = sanitize(outR);
        }
    }

    float getDetectedMidi() const noexcept { return detectedMidi.load(std::memory_order_relaxed); }
    float getDetectedCents() const noexcept { return detectedCents.load(std::memory_order_relaxed); }
    float getDetectedFreqHz() const noexcept { return detectedFreqHz.load(std::memory_order_relaxed); }
    int getTargetMidi() const noexcept { return targetMidi.load(std::memory_order_relaxed); }
    bool isVoiced() const noexcept { return voiced.load(std::memory_order_relaxed); }
    bool isSibilant() const noexcept { return sibilant.load(std::memory_order_relaxed); }

private:
    float detectPitchYin(int winSize, int minLag, int maxLag, float threshold) noexcept {
        const int rSize = static_cast<int>(analysisRing.size());
        const int maxUseful = std::min(winSize, rSize);
        const int start = (writeAnalysisIdx - maxUseful + rSize) % rSize;
        for (int i = 0; i < maxUseful; ++i) {
            analysisWork[i] = analysisRing[(start + i) % rSize];
        }

        const int half = std::min(maxUseful / 2, static_cast<int>(yinDiff.size()));
        const int effMaxLag = std::min(maxLag, half - 2);
        if (effMaxLag <= minLag + 2) return 0.0f;

        // Compute YIN difference function
        yinDiff[0] = 1.0f;
        float runningSum = 0.0f;
        for (int tau = 1; tau <= effMaxLag; ++tau) {
            float sum = 0.0f;
            for (int j = 0; j < half; j += 2) { // stride 2 keeps CPU ultra-low
                const float d = analysisWork[j] - analysisWork[j + tau];
                sum += d * d;
            }
            runningSum += sum;
            yinDiff[tau] = (runningSum > 1.0e-9f) ? (sum * static_cast<float>(tau) / runningSum) : 1.0f;
        }

        // Find first local minimum below threshold
        int bestTau = -1;
        for (int tau = minLag; tau < effMaxLag; ++tau) {
            if (yinDiff[tau] < threshold) {
                while (tau + 1 < effMaxLag && yinDiff[tau + 1] < yinDiff[tau]) {
                    ++tau;
                }
                bestTau = tau;
                break;
            }
        }
        if (bestTau < 0) return 0.0f;

        // Parabolic interpolation around bestTau
        const float y0 = yinDiff[bestTau - 1];
        const float y1 = yinDiff[bestTau];
        const float y2 = yinDiff[bestTau + 1];
        const float denom = 2.0f * (2.0f * y1 - y2 - y0);
        const float delta = (std::abs(denom) > 1.0e-6f) ? clampf((y2 - y0) / denom, -0.5f, 0.5f) : 0.0f;
        const float refinedTau = static_cast<float>(bestTau) + delta;
        return (refinedTau > 1.0f) ? static_cast<float>(srA) / refinedTau : 0.0f;
    }

    static int findNearestAllowedMidi(float midi, uint16_t mask) noexcept {
        const int base = static_cast<int>(std::round(midi));
        int bestNote = base;
        float bestDist = 999.0f;
        for (int offset = -12; offset <= 12; ++offset) {
            const int candidate = base + offset;
            const int pc = ((candidate % 12) + 12) % 12;
            if ((mask & (1u << pc)) != 0) {
                const float dist = std::abs(midi - static_cast<float>(candidate));
                if (dist < bestDist) {
                    bestDist = dist;
                    bestNote = candidate;
                }
            }
        }
        return bestNote;
    }

    void analyse(const PitchTuneParams& p, int winSize, int minLag, int maxLag, uint16_t mask, bool isSib,
                 float depthAmt, float exprAmt, float manualSemitones, float manualRatio) noexcept {
        float freq = 0.0f;
        if (std::sqrt(std::max(fullEnv, 0.0f)) > 0.004f)
            freq = detectPitchYin(winSize, minLag, maxLag, p.hqMode ? 0.16f : 0.22f);
        if (freq < 65.0f || freq > 1100.0f) {
            voiced.store(false, std::memory_order_relaxed);
            targetRatio = manualRatio;
            if (++unvoicedHops > 3) { hasPitchLock = false; period = 0.0f; }
            return;
        }
        unvoicedHops = 0;
        period = static_cast<float>(sr) / freq;
        const float midi = freqToMidi(freq);
        const int quantized = findNearestAllowedMidi(midi, mask);
        const float cents = (midi - static_cast<float>(quantized)) * 100.0f;

        // wolny trend = zamierzona nuta, odchylka od niego = wibrato
        if (!hasPitchLock) { slowPitchMidi = midi; hasPitchLock = true; }
        else slowPitchMidi += 0.08f * (midi - slowPitchMidi);
        const float vibratoDev = midi - slowPitchMidi;
        float desiredMidi = static_cast<float>(quantized);
        if (p.preserveVibrato && std::abs(vibratoDev) < 0.75f && p.mode != 3)
            desiredMidi += vibratoDev * (0.45f + 0.45f * exprAmt);
        else if (exprAmt > 0.05f && p.mode != 3)
            desiredMidi += (midi - static_cast<float>(quantized)) * (0.18f * exprAmt);

        const float shiftSemi = (isSib ? 0.0f : (desiredMidi - midi) * depthAmt) + manualSemitones;
        targetRatio = std::pow(2.0f, clampf(shiftSemi, -12.5f, 12.5f) / 12.0f);
        detectedMidi.store(midi, std::memory_order_relaxed);
        detectedCents.store(clampf(cents, -50.0f, 50.0f), std::memory_order_relaxed);
        detectedFreqHz.store(freq, std::memory_order_relaxed);
        targetMidi.store(quantized, std::memory_order_relaxed);
        voiced.store(true, std::memory_order_relaxed);
    }

    // ---- odczyt z ulamkowym opoznieniem (sinc 16 punktow, 256 faz)
    static constexpr int kTaps = 16, kPhases = 256;
    static constexpr double kMinDelay = 10.0;

    void buildSinc() {
        if (!sinc.empty()) return;
        sinc.resize(static_cast<size_t>((kPhases + 1) * kTaps));
        for (int ph = 0; ph <= kPhases; ++ph) {
            double sum = 0.0;
            for (int k = 0; k < kTaps; ++k) {
                const double u = static_cast<double>(ph) / kPhases - (k - (kTaps / 2 - 1));
                const double pu = 3.14159265358979323846 * u;
                const double v = (std::abs(u) < 1.0e-9 ? 1.0 : std::sin(pu) / pu) * (0.5 + 0.5 * std::cos(pu / (kTaps / 2 + 0.5)));
                sinc[static_cast<size_t>(ph * kTaps + k)] = static_cast<float>(v);
                sum += v;
            }
            for (int k = 0; k < kTaps; ++k) sinc[static_cast<size_t>(ph * kTaps + k)] /= static_cast<float>(sum);
        }
    }
    float at(const std::vector<float>& b, int delay) const noexcept { return b[static_cast<size_t>((write - delay) & (size - 1))]; }

    void readPair(double delay, bool stereo, float& l, float& r) const noexcept {
        const int di = static_cast<int>(std::ceil(delay));
        const float frac = static_cast<float>(di - delay);         // 0..1 do przodu od probki write-di
        const float fp = frac * kPhases;
        const int ph = std::min(kPhases - 1, static_cast<int>(fp));
        const float a = fp - static_cast<float>(ph);
        const float* c0 = sinc.data() + ph * kTaps;
        const float* c1 = c0 + kTaps;
        const int base = write - di - (kTaps / 2 - 1);
        l = r = 0.0f;
        for (int k = 0; k < kTaps; ++k) {
            const float c = c0[k] + a * (c1[k] - c0[k]);
            const size_t ix = static_cast<size_t>((base + k) & (size - 1));
            l += bufL[ix] * c;
            if (stereo) r += bufR[ix] * c;
        }
        if (!stereo) r = l;
    }

    void maybeJump() noexcept {
        const double off = d - centre;
        double target, search;
        float per = period;
        if (per > 0.0f || std::abs(currentRatio - 1.0f) > 0.0015f) {
            if (per <= 0.0f) { per = static_cast<float>(sr) * 0.008f; search = per * 0.5; }
            else search = std::max(2.0, per * 0.08);
            if (std::abs(off) <= 0.55 * per) return;
            const double n = std::max(1.0, std::round(std::abs(off) / per));
            target = d - (off > 0 ? n : -n) * per;
        } else {
            if (std::abs(off) <= sr * 0.0035) return;               // cisza lub szum: wroc blisko srodka
            target = centre; search = sr * 0.0025;
        }
        startJump(target, search, per);
    }

    void startJump(double target, double search, float per) noexcept {
        const int step = std::max(1, static_cast<int>(sr / 24000.0));
        const int lo = std::max(static_cast<int>(kMinDelay) + 1, static_cast<int>(target - search));
        const int hi = std::min(size / 2, static_cast<int>(target + search) + 1);
        const int cur = static_cast<int>(std::lround(d));
        const int back = static_cast<int>(sr * 0.004);
        double best = -2.0; int bestLag = std::max(lo, static_cast<int>(target));
        auto corr = [&](int lag) {
            const int fwd = std::min({ static_cast<int>(sr * 0.004), cur - 1, lag - 1 });
            double xy = 0.0, xx = 1.0e-9, yy = 1.0e-9;
            for (int k = -back; k < fwd; k += step) {
                const double x = at(bufL, cur - k) + at(bufR, cur - k), y = at(bufL, lag - k) + at(bufR, lag - k);
                xy += x * y; xx += x * x; yy += y * y;
            }
            return xy / std::sqrt(xx * yy);
        };
        const int coarse = std::max(1, step);
        for (int lag = lo; lag <= hi; lag += coarse) if (const double c = corr(lag); c > best) { best = c; bestLag = lag; }
        double frac = 0.0;
        if (bestLag > lo && bestLag < hi) {                          // dokladniej niz jedna probka
            for (int lag = bestLag - coarse + 1; lag < bestLag + coarse; ++lag) if (const double c = corr(lag); c > best) { best = c; bestLag = lag; }
            const double a = corr(bestLag - 1), c = corr(bestLag + 1), den = a - 2.0 * best + c;
            if (den < -1.0e-12) frac = std::clamp(0.5 * (a - c) / den, -0.5, 0.5);
        }
        d2 = bestLag + frac + (d - cur);
        xfCorr = static_cast<float>(std::clamp(best, 0.0, 1.0));
        xfLenNow = per > 0.0f ? std::clamp(static_cast<int>(per * 0.6f), static_cast<int>(sr * 0.0015), xfLen) : xfLen;
        xfPos = 0;
    }

    void updateFormantFilters(float bias) noexcept {
        // bias in [-1, +1] shifts apparent vocal weight/brightness
        formantLowL.setLowShelf(sr, 420.0f, -bias * 6.0f, 0.85f);
        formantLowR.setLowShelf(sr, 420.0f, -bias * 6.0f, 0.85f);
        formantTiltL.setHighShelf(sr, 2600.0f, bias * 6.5f, 0.85f);
        formantTiltR.setHighShelf(sr, 2600.0f, bias * 6.5f, 0.85f);
    }

    double sr = 48000.0, srA = 48000.0;
    int decim = 1, decimCount = 0;
    std::vector<float> analysisRing, analysisWork, yinDiff, sinc;
    std::vector<float> bufL, bufR;
    int size = 1, write = 0, writeAnalysisIdx = 0, hopCounter = 0;
    int centre = 0, dryOld = 0, xfPos = -1, xfLen = 240, xfLenNow = 240, unvoicedHops = 0;
    double d = 0.0, d2 = 0.0;
    float xfCorr = 1.0f, dryFade = 0.0f, period = 0.0f;
    float currentRatio = 1.0f, targetRatio = 1.0f, slowPitchMidi = 67.0f;
    bool hasPitchLock = false;
    float sibEnv = 0.0f, fullEnv = 0.0f, prevMono = 0.0f, lastFormantBias = 0.0f;
    Biquad antiAlias;

    OnePoleSmoother mixSmoother;
    Biquad formantLowL, formantLowR, formantTiltL, formantTiltR;

    std::atomic<float> detectedMidi{67.0f};
    std::atomic<float> detectedCents{0.0f};
    std::atomic<float> detectedFreqHz{392.0f};
    std::atomic<int> targetMidi{67};
    std::atomic<bool> voiced{false};
    std::atomic<bool> sibilant{false};
};

} // namespace mateo::dsp
