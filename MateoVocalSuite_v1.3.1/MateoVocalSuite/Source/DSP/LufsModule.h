#pragma once
#include "DspUtils.h"
#include "TruePeak.h"
#include <atomic>
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>

namespace mateo::dsp {

struct LufsParams {
    bool enabled = true;
    int platformIdx = 1;       // 0..16
    int autoMode = 2;          // 0: Ręczny, 1: Skan stały, 2: Auto na żywo, 3: Normalizuj
    float targetLufs = -14.0f; // -30..-6 LUFS
    float ceilingTpDb = -1.0f; // -6..0 dBTP
    float autoStrength = 85.0f;// 0..100%
    float autoSpeed = 40.0f;   // 0..100%
    float lraTargetLu = 8.0f;  // 2..20 LU
    bool limiterTpOn = true;
    bool autoLearn = true;
    float outputTrimDb = 0.0f; // wzmocnienie wyjsciowe, dodawane PRZED limiterem
    bool restart = false;      // odtwarzanie ruszylo od nowa
};

struct LufsMeterState {
    double sr = 48000.0;
    Biquad preL, preR, rlbL, rlbR;
    int blockSize = 4800; // 100 ms
    int blockSampleCount = 0;
    double accumEnergy = 0.0;

    // Ring of last 30 blocks (3.0 s) of 100 ms mean-square K-weighted energy
    std::array<double, 30> ring100ms{};
    int ringIdx = 0;
    int ringCount = 0;

    // Pelna historia w histogramie co 0,05 LU: dziala tak samo po minucie i po kilku godzinach
    static constexpr int kBins = 1700;                 // -70 .. +15 LUFS
    struct Histogram {
        std::vector<uint32_t> count = std::vector<uint32_t>(static_cast<size_t>(kBins), 0u);
        std::vector<double> energy = std::vector<double>(static_cast<size_t>(kBins), 0.0);
        void clear() { std::fill(count.begin(), count.end(), 0u); std::fill(energy.begin(), energy.end(), 0.0); }
        static int bin(float lufs) noexcept { return std::clamp(static_cast<int>((lufs + 70.0f) * 20.0f), 0, kBins - 1); }
        void add(float lufs, double e) noexcept { const auto b = static_cast<size_t>(bin(lufs)); ++count[b]; energy[b] += e; }
        double meanFrom(int first, uint64_t& n) const noexcept {
            double s = 0.0; n = 0;
            for (int i = std::max(0, first); i < kBins; ++i) { s += energy[static_cast<size_t>(i)]; n += count[static_cast<size_t>(i)]; }
            return n > 0 ? s / static_cast<double>(n) : 0.0;
        }
    };
    Histogram histInt, histShort;
    float activeSeconds = 0.0f;

    TruePeakDetector tpL, tpR;
    float tpHoldLin = 0.0f, tpDecay = 0.9997f;

    std::atomic<float> momentary{ -70.0f };
    std::atomic<float> shortTerm{ -70.0f };
    std::atomic<float> integrated{ -70.0f };
    std::atomic<float> lra{ 0.0f };
    std::atomic<float> truePeakDb{ -70.0f };

    void prepare(double sampleRate) {
        sr = std::max(8000.0, sampleRate);
        blockSize = std::max(64, static_cast<int>(std::lround(sr * 0.10)));
        configureKWeighting();
        tpDecay = coeffAt(0.9997f, sr);
        reset();
    }

    void reset() {
        preL.reset(); preR.reset();
        rlbL.reset(); rlbR.reset();
        ring100ms.fill(0.0);
        ringIdx = 0;
        ringCount = 0;
        blockSampleCount = 0;
        accumEnergy = 0.0;
        histInt.clear();
        histShort.clear();
        activeSeconds = 0.0f;
        tpL.reset();
        tpR.reset();
        tpHoldLin = 0.0f;
        momentary.store(-70.0f, std::memory_order_relaxed);
        shortTerm.store(-70.0f, std::memory_order_relaxed);
        integrated.store(-70.0f, std::memory_order_relaxed);
        lra.store(0.0f, std::memory_order_relaxed);
        truePeakDb.store(-70.0f, std::memory_order_relaxed);
    }

    void configureKWeighting() noexcept {
        // Exact analytical ITU-R BS.1770-4 Stage 1 (pre-filter high shelf)
        {
            constexpr double f0 = 1681.974450955533;
            constexpr double G  = 3.999843853973347;
            constexpr double Q  = 0.7071752369554196;
            const double K  = std::tan(3.14159265358979323846 * f0 / sr);
            const double Vh = std::pow(10.0, G / 20.0);
            const double Vb = std::pow(Vh, 0.4996667741545416);
            const double a0 = 1.0 + K / Q + K * K;
            const double b0 = (Vh + Vb * K / Q + K * K) / a0;
            const double b1 = 2.0 * (K * K - Vh) / a0;
            const double b2 = (Vh - Vb * K / Q + K * K) / a0;
            const double a1 = 2.0 * (K * K - 1.0) / a0;
            const double a2 = (1.0 - K / Q + K * K) / a0;
            preL.setRaw(static_cast<float>(b0), static_cast<float>(b1), static_cast<float>(b2),
                        static_cast<float>(a1), static_cast<float>(a2));
            preR.setRaw(static_cast<float>(b0), static_cast<float>(b1), static_cast<float>(b2),
                        static_cast<float>(a1), static_cast<float>(a2));
        }
        // Exact analytical ITU-R BS.1770-4 Stage 2 (RLB high-pass)
        {
            constexpr double f0 = 38.13547087602444;
            constexpr double Q  = 0.5003270373238773;
            const double K  = std::tan(3.14159265358979323846 * f0 / sr);
            const double a0 = 1.0 + K / Q + K * K;
            const double b0 = 1.0 / a0;
            const double b1 = -2.0 / a0;
            const double b2 = 1.0 / a0;
            const double a1 = 2.0 * (K * K - 1.0) / a0;
            const double a2 = (1.0 - K / Q + K * K) / a0;
            rlbL.setRaw(static_cast<float>(b0), static_cast<float>(b1), static_cast<float>(b2),
                        static_cast<float>(a1), static_cast<float>(a2));
            rlbR.setRaw(static_cast<float>(b0), static_cast<float>(b1), static_cast<float>(b2),
                        static_cast<float>(a1), static_cast<float>(a2));
        }
    }

    static inline float energyToLkfs(double energySum) noexcept {
        if (energySum <= 1.0e-12) return -70.0f;
        return clampf(static_cast<float>(-0.691 + 10.0 * std::log10(energySum)), -70.0f, 12.0f);
    }

    inline float pushSampleAndGetTruePeak(float inL, float inR) noexcept {
        // K-weighted energy (L+R weight 1.0 each per ITU-R BS.1770)
        const float kwL = rlbL.process(preL.process(inL));
        const float kwR = rlbR.process(preR.process(inR));
        accumEnergy += static_cast<double>(kwL * kwL + kwR * kwR);

        const float tp = std::max(tpL.push(inL), tpR.push(inR));
        tpHoldLin = (tp > tpHoldLin) ? tp : (tpHoldLin * tpDecay);

        if (++blockSampleCount >= blockSize) {
            const double meanSq = accumEnergy / static_cast<double>(blockSize);
            accumEnergy = 0.0;
            blockSampleCount = 0;

            ring100ms[static_cast<size_t>(ringIdx)] = meanSq;
            ringIdx = (ringIdx + 1) % 30;
            if (ringCount < 30) ++ringCount;

            // Momentary (400 ms = last 4 blocks)
            const int mCount = std::min(ringCount, 4);
            double mSum = 0.0;
            for (int k = 0; k < mCount; ++k) {
                const int idx = (ringIdx - 1 - k + 30) % 30;
                mSum += ring100ms[static_cast<size_t>(idx)];
            }
            const double mMean = mSum / static_cast<double>(std::max(1, mCount));
            const float mLkfs = energyToLkfs(mMean);
            momentary.store(mLkfs, std::memory_order_relaxed);

            // Short-term (3.0 s = last 30 blocks)
            double sSum = 0.0;
            for (int k = 0; k < ringCount; ++k) {
                const int idx = (ringIdx - 1 - k + 30) % 30;
                sSum += ring100ms[static_cast<size_t>(idx)];
            }
            const double sMean = sSum / static_cast<double>(std::max(1, ringCount));
            const float sLkfs = energyToLkfs(sMean);
            shortTerm.store(sLkfs, std::memory_order_relaxed);

            // Update gated integrated loudness (BS.1770-4 absolute -70, relative -10 LU)
            if (mCount == 4 && mLkfs > -70.0f) {
                histInt.add(mLkfs, mMean);
                activeSeconds += 0.1f;
                updateIntegrated();
            }

            // Update approximate LRA (10th to 95th percentile of gated 3s blocks)
            if (ringCount >= 30 && sLkfs > -70.0f) {
                histShort.add(sLkfs, sMean);
                updateLra();
            }

            truePeakDb.store(clampf(linToDb(tpHoldLin), -70.0f, 12.0f), std::memory_order_relaxed);
        }
        return tp;
    }

    void updateIntegrated() noexcept {
        uint64_t n = 0;
        const double absMean = histInt.meanFrom(0, n);
        if (n == 0) return;
        const double relMean = histInt.meanFrom(Histogram::bin(energyToLkfs(absMean) - 10.0f), n);
        if (n > 0) integrated.store(energyToLkfs(relMean), std::memory_order_relaxed);
    }

    void updateLra() noexcept {                        // EBU Tech 3342: bramka -20 LU, percentyle 10 i 95
        uint64_t n = 0;
        const double absMean = histShort.meanFrom(0, n);
        if (n < 4) return;
        const int first = Histogram::bin(energyToLkfs(absMean) - 20.0f);
        (void) histShort.meanFrom(first, n);
        if (n < 4) return;
        const double lo = 0.10 * static_cast<double>(n - 1), hi = 0.95 * static_cast<double>(n - 1);
        double seen = 0.0; int b10 = -1, b95 = -1;
        for (int i = first; i < kBins && b95 < 0; ++i) {
            seen += histShort.count[static_cast<size_t>(i)];
            if (b10 < 0 && seen > lo) b10 = i;
            if (seen > hi) b95 = i;
        }
        lra.store(static_cast<float>(b95 - b10) * 0.05f, std::memory_order_relaxed);
    }
};

class LufsModule {
public:
    void prepare(double sampleRate) {
        sr = std::max(8000.0, sampleRate);
        inMeter.prepare(sr);
        outMeter.prepare(sr);
        mainInMeter.prepare(sr);
        limiter.prepare(sr);
        gainSmoother.prepare(sr, 25.0f);
        silenceLimitSamples = static_cast<int>(sr * 10.0);
        reset();
    }

    void reset() {
        inMeter.reset();
        outMeter.reset();
        mainInMeter.reset();
        limiter.reset();
        currentGainDb = 0.0f;
        lockedScanGainDb = 0.0f;
        manualNormalizedGainDb = 0.0f;
        silenceCounter = 0;
        wasSilent = false;
        gainSmoother.reset(1.0f);
        appliedGainDb.store(0.0f, std::memory_order_relaxed);
        limiterGrDb.store(0.0f, std::memory_order_relaxed);
    }

    void requestResetMeters() noexcept {
        pendingReset.store(true, std::memory_order_release);
    }

    void requestMatchNow() noexcept {
        pendingMatchNow.store(true, std::memory_order_release);
    }

    void process(float* left, float* right, int numSamples, const LufsParams& p) noexcept {
        if (numSamples <= 0) return;

        if (pendingReset.exchange(false, std::memory_order_acq_rel)) {
            inMeter.reset();
            outMeter.reset();
            mainInMeter.reset();
            lockedScanGainDb = 0.0f;
            manualNormalizedGainDb = 0.0f;
            currentGainDb = 0.0f;
            appliedGainDb.store(0.0f, std::memory_order_relaxed);
        }

        const float ceilLin = dbToLin(clampf(p.ceilingTpDb, -6.0f, 0.0f));
        const float autoStr = clampf(p.autoStrength * 0.01f, 0.0f, 1.0f);
        const float spd = clampf(p.autoSpeed * 0.01f, 0.02f, 1.0f);
        const float blockSec = static_cast<float>(numSamples) / static_cast<float>(sr);

        // 1. Measure input K-weighted LUFS + silence tracking for Auto-Learn
        float maxBlockAbs = 0.0f;
        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(left[i]);
            const float inR = right ? sanitize(right[i]) : inL;
            maxBlockAbs = std::max(maxBlockAbs, std::max(std::abs(inL), std::abs(inR)));
            inMeter.pushSampleAndGetTruePeak(inL, inR);
        }

        if (maxBlockAbs < 0.0005f) {
            silenceCounter += numSamples;
            if (silenceCounter >= silenceLimitSamples) wasSilent = true;
        } else {
            if (p.autoLearn && wasSilent) restartLearning();
            silenceCounter = 0;
            wasSilent = false;
        }

        if (p.restart && p.autoLearn) restartLearning();

        const float inInt = inMeter.integrated.load(std::memory_order_relaxed);
        const float inShort = inMeter.shortTerm.load(std::memory_order_relaxed);

        // One-shot "DOPASUJ TERAZ" trigger
        if (pendingMatchNow.exchange(false, std::memory_order_acq_rel)) {
            const float ref = (inInt > -60.0f) ? inInt : inShort;
            if (ref > -60.0f) {
                manualNormalizedGainDb = clampf((p.targetLufs - ref) * autoStr, -18.0f, 18.0f);
                lockedScanGainDb = manualNormalizedGainDb;
                currentGainDb = manualNormalizedGainDb;
            }
        }

        // Compute target gain adjustment in dB (feed-forward on pre-gain measurement -> rock-solid convergence!)
        float targetGainDb = 0.0f;
        if (p.enabled) {
            switch (p.autoMode) {
                case 0: // Ręczny (measure only)
                    targetGainDb = 0.0f;
                    break;
                case 1: // Skan stały: jedna korekta z pomiaru całości
                    if (inInt > -55.0f)
                        lockedScanGainDb += (1.0f - std::exp(-blockSec)) * (clampf((p.targetLufs - inInt) * autoStr, -18.0f, 18.0f) - lockedScanGainDb);
                    targetGainDb = lockedScanGainDb;
                    break;
                case 2: { // Auto na żywo: idzie za głośnością całości, więc cicha zwrotka i głośny refren zostają różne
                    targetGainDb = currentGainDb;
                    if (inInt > -50.0f) {
                        const float want = clampf((p.targetLufs - inInt) * autoStr, -18.0f, 18.0f);
                        const bool learning = inMeter.activeSeconds < 4.0f;
                        if (learning || std::abs(want - currentGainDb) > clampf(p.lraTargetLu * 0.04f, 0.1f, 0.8f)) {
                            const float rate = learning ? 24.0f : (0.05f + 1.1f * spd * spd);   // dB na sekundę
                            targetGainDb = currentGainDb + clampf(want - currentGainDb, -rate * blockSec, rate * blockSec);
                        }
                    }
                    break;
                }
                case 3: // Normalizuj: stała korekta z DOPASUJ TERAZ albo z pierwszych 3 s
                    if (std::abs(manualNormalizedGainDb) < 0.01f && inInt > -55.0f && inMeter.activeSeconds >= 3.0f)
                        manualNormalizedGainDb = clampf((p.targetLufs - inInt) * autoStr, -18.0f, 18.0f);
                    targetGainDb = manualNormalizedGainDb;
                    break;
                default: break;
            }
        }

        if (p.enabled && p.autoMode == 2)
            currentGainDb = targetGainDb;
        else
            currentGainDb += (1.0f - std::exp(-blockSec / 0.02f)) * (targetGainDb - currentGainDb);

        currentGainDb = clampf(currentGainDb, -18.0f, 18.0f);
        const float targetGainLin = dbToLin((p.enabled ? currentGainDb : 0.0f) + p.outputTrimDb);
        for (int i = 0; i < numSamples; ++i) {
            const float g = gainSmoother.next(targetGainLin);
            left[i] = sanitize(left[i] * g);
            if (right) right[i] = sanitize(right[i] * g);
        }
        const float maxLimGrDb = limiter.process(left, right, numSamples, ceilLin, p.enabled && p.limiterTpOn);

        appliedGainDb.store(p.enabled ? currentGainDb : 0.0f, std::memory_order_relaxed);
        limiterGrDb.store(maxLimGrDb, std::memory_order_relaxed);
    }

    int getLatencySamples() const noexcept { return limiter.getLatency(); }

    // Pomiar tego, co naprawde wchodzi do wtyczki i z niej wychodzi
    void measureMainIn(const float* l, const float* r, int n) noexcept { for (int i = 0; i < n; ++i) mainInMeter.pushSampleAndGetTruePeak(sanitize(l[i]), sanitize(r ? r[i] : l[i])); }
    void measureOut(const float* l, const float* r, int n) noexcept { for (int i = 0; i < n; ++i) outMeter.pushSampleAndGetTruePeak(sanitize(l[i]), sanitize(r ? r[i] : l[i])); }

    float getMainInMomentary() const noexcept  { return mainInMeter.momentary.load(std::memory_order_relaxed); }
    float getMainInShortTerm() const noexcept  { return mainInMeter.shortTerm.load(std::memory_order_relaxed); }
    float getMainInIntegrated() const noexcept { return mainInMeter.integrated.load(std::memory_order_relaxed); }

    float getInMomentary() const noexcept  { return inMeter.momentary.load(std::memory_order_relaxed); }
    float getInShortTerm() const noexcept  { return inMeter.shortTerm.load(std::memory_order_relaxed); }
    float getInIntegrated() const noexcept { return inMeter.integrated.load(std::memory_order_relaxed); }
    float getInTruePeak() const noexcept   { return inMeter.truePeakDb.load(std::memory_order_relaxed); }

    float getOutMomentary() const noexcept  { return outMeter.momentary.load(std::memory_order_relaxed); }
    float getOutShortTerm() const noexcept  { return outMeter.shortTerm.load(std::memory_order_relaxed); }
    float getOutIntegrated() const noexcept { return outMeter.integrated.load(std::memory_order_relaxed); }
    float getOutTruePeak() const noexcept   { return outMeter.truePeakDb.load(std::memory_order_relaxed); }
    float getOutLra() const noexcept        { return outMeter.lra.load(std::memory_order_relaxed); }

    float getCorrectionDb() const noexcept { return appliedGainDb.load(std::memory_order_relaxed); }
    float getLimiterGrDb() const noexcept  { return limiterGrDb.load(std::memory_order_relaxed); }

private:
    void restartLearning() noexcept {
        inMeter.reset(); outMeter.reset(); mainInMeter.reset();
        lockedScanGainDb = currentGainDb;      // bez skoku glosnosci
    }

    double sr = 48000.0;
    LufsMeterState inMeter, outMeter, mainInMeter;
    OnePoleSmoother gainSmoother;
    float currentGainDb = 0.0f;
    float lockedScanGainDb = 0.0f;
    float manualNormalizedGainDb = 0.0f;
    TruePeakLimiter limiter;
    int silenceLimitSamples = 480000;
    int silenceCounter = 0;
    bool wasSilent = false;
    std::atomic<bool> pendingReset{false};
    std::atomic<bool> pendingMatchNow{false};
    std::atomic<float> appliedGainDb{0.0f};
    std::atomic<float> limiterGrDb{0.0f};
};

} // namespace mateo::dsp
