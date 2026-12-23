#pragma once
#include "DspUtils.h"
#include <atomic>
#include <cmath>
#include <algorithm>

namespace mateo::dsp {

struct DynamicsParams {
    bool enabled = true;
    float gateThreshDb = -60.0f;
    float thresholdDb = -18.0f;
    float ratio = 3.5f;
    float attackMs = 8.0f;
    float releaseMs = 110.0f;
    float makeupDb = 2.0f;
    float deEsserPct = 30.0f;
    float mix = 100.0f;
};

class DynamicsModule {
public:
    static inline float computeReductionDb(float inDb, float thresholdDb, float ratio, float kneeWidth = 6.0f) noexcept {
        const float r = std::max(1.0f, ratio);
        const float over = inDb - thresholdDb;
        if (over <= -kneeWidth * 0.5f) return 0.0f;
        if (over >= kneeWidth * 0.5f) return over * (1.0f - 1.0f / r);
        const float x = over + kneeWidth * 0.5f;
        return (x * x) / (2.0f * kneeWidth) * (1.0f - 1.0f / r);
    }

    static inline float computeTransferOutputDb(float inDb, const DynamicsParams& p) noexcept {
        if (!p.enabled) return inDb;
        return inDb - computeReductionDb(inDb, p.thresholdDb, p.ratio, 6.0f);
    }

    void prepare(double sampleRate) {
        sr = std::max(8000.0, sampleRate);
        makeupSmoother.prepare(sr, 15.0f);
        mixSmoother.prepare(sr, 15.0f);
        reset();
    }

    void reset() {
        compEnv = 0.0f;
        gateEnv = 0.0f;
        gateGain = 1.0f;
        deEssEnv = 0.0f;
        deEssBandL.setBandPass(sr, 6800.0f, 1.8f);
        deEssBandR.setBandPass(sr, 6800.0f, 1.8f);
        deEssBandL.reset();
        deEssBandR.reset();
        deEssShelfL.reset();
        deEssShelfR.reset();
        makeupSmoother.reset(1.0f);
        mixSmoother.reset(1.0f);
        grDb.store(0.0f);
        deEssGrDb.store(0.0f);
    }

    void process(float* left, float* right, int numSamples, const DynamicsParams& p) noexcept {
        if (!p.enabled || numSamples <= 0) {
            grDb.store(0.0f, std::memory_order_relaxed);
            deEssGrDb.store(0.0f, std::memory_order_relaxed);
            return;
        }

        const float atkCoeff = std::exp(-1.0f / std::max(1.0f, static_cast<float>(sr) * (clampf(p.attackMs, 0.5f, 100.0f) * 0.001f)));
        const float relCoeff = std::exp(-1.0f / std::max(1.0f, static_cast<float>(sr) * (clampf(p.releaseMs, 15.0f, 800.0f) * 0.001f)));
        const float gateAtk = std::exp(-1.0f / std::max(1.0f, static_cast<float>(sr) * 0.003f));
        const float gateRel = std::exp(-1.0f / std::max(1.0f, static_cast<float>(sr) * 0.140f));

        const float makeupLinTarget = dbToLin(clampf(p.makeupDb, -12.0f, 24.0f));
        const float targetMix = clampf(p.mix * 0.01f, 0.0f, 1.0f);
        const float deEssStrength = clampf(p.deEsserPct * 0.01f, 0.0f, 1.0f);

        const float deUp = coeffAt(0.85f, sr), deDown = coeffAt(0.996f, sr), gateK = 1.0f - coeffAt(0.98f, sr);

        float maxGr = 0.0f;
        float maxDeEss = 0.0f;

        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(left[i]);
            const float inR = right ? sanitize(right[i]) : inL;
            const float det = std::max(std::abs(inL), std::abs(inR));

            gateEnv = (det > gateEnv) ? (gateAtk * gateEnv + (1.0f - gateAtk) * det)
                                      : (gateRel * gateEnv + (1.0f - gateRel) * det);
            const float gateDb = linToDb(gateEnv);
            float targetGateGain = 1.0f;
            if (p.gateThreshDb > -69.5f && gateDb < p.gateThreshDb) {
                const float delta = clampf(gateDb - p.gateThreshDb, -36.0f, 0.0f);
                targetGateGain = dbToLin(delta * 0.75f);
            }
            gateGain += gateK * (targetGateGain - gateGain);

            compEnv = (det > compEnv) ? (atkCoeff * compEnv + (1.0f - atkCoeff) * det)
                                      : (relCoeff * compEnv + (1.0f - relCoeff) * det);
            const float inDb = linToDb(compEnv);
            const float reductionDb = computeReductionDb(inDb, p.thresholdDb, p.ratio, 6.0f);
            maxGr = std::max(maxGr, reductionDb);

            const float compGain = dbToLin(-reductionDb) * makeupSmoother.next(makeupLinTarget) * gateGain;
            float wetL = inL * compGain;
            float wetR = inR * compGain;

            if (deEssStrength > 0.01f) {
                const float sibL = deEssBandL.process(wetL);
                const float sibR = deEssBandR.process(wetR);
                const float sibPeak = std::max(std::abs(sibL), std::abs(sibR));
                deEssEnv = (sibPeak > deEssEnv) ? (deUp * deEssEnv + (1.0f - deUp) * sibPeak)
                                                : (deDown * deEssEnv + (1.0f - deDown) * sibPeak);
                const float sibDb = linToDb(deEssEnv);
                const float deThresh = -22.0f - deEssStrength * 14.0f;
                const float deOver = std::max(0.0f, sibDb - deThresh);
                const float deCutDb = clampf(deOver * deEssStrength * 1.1f, 0.0f, 12.0f);
                maxDeEss = std::max(maxDeEss, deCutDb);
                if ((i & 7) == 0) {
                    deEssShelfL.setHighShelf(sr, 5200.0f, -deCutDb, 0.8f);
                    deEssShelfR.setHighShelf(sr, 5200.0f, -deCutDb, 0.8f);
                }
                wetL = deEssShelfL.process(wetL);
                wetR = deEssShelfR.process(wetR);
            }

            const float mix = mixSmoother.next(targetMix);
            left[i] = sanitize(inL * (1.0f - mix) + wetL * mix);
            if (right) right[i] = sanitize(inR * (1.0f - mix) + wetR * mix);
        }

        grDb.store(maxGr, std::memory_order_relaxed);
        deEssGrDb.store(maxDeEss, std::memory_order_relaxed);
    }

    float getGainReductionDb() const noexcept { return grDb.load(std::memory_order_relaxed); }
    float getDeEsserGrDb() const noexcept { return deEssGrDb.load(std::memory_order_relaxed); }

private:
    double sr = 48000.0;
    float compEnv = 0.0f;
    float gateEnv = 0.0f;
    float gateGain = 1.0f;
    float deEssEnv = 0.0f;
    Biquad deEssBandL, deEssBandR, deEssShelfL, deEssShelfR;
    OnePoleSmoother makeupSmoother, mixSmoother;
    std::atomic<float> grDb{0.0f};
    std::atomic<float> deEssGrDb{0.0f};
};

} // namespace mateo::dsp
