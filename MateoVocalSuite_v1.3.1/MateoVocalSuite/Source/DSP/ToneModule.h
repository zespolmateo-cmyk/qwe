#pragma once
#include "DspUtils.h"
#include <atomic>
#include <cmath>
#include <algorithm>

namespace mateo::dsp {

struct ToneParams {
    bool enabled = true;
    int mode = 0;           // 0: Lampa, 1: Taśma, 2: Tranzystor
    float drive = 28.0f;    // 0..100%
    float warmth = 35.0f;   // 0..100%
    float body = 22.0f;     // 0..100%
    float air = 30.0f;      // 0..100%
    float mix = 100.0f;     // 0..100%
    bool hqMode = true;
};

class ToneModule {
public:
    static inline float shapeTransfer(float x, int mode, float drivePct) noexcept {
        const float drv = 1.0f + (clampf(drivePct, 0.0f, 100.0f) * 0.01f) * 4.5f;
        if (mode == 0) {
            const float bias = 0.14f * (drv - 1.0f) * 0.3f;
            return (softTanh(x * drv + bias) - softTanh(bias)) / std::sqrt(drv);
        }
        if (mode == 1) {
            return softTanh(x * drv * 0.95f) / std::pow(drv, 0.58f);
        }
        const float y = x * drv;
        return (y / (1.0f + std::abs(y) * 0.72f)) / std::pow(drv, 0.52f);
    }

    void prepare(double sampleRate) {
        sr = std::max(8000.0, sampleRate);
        driveSmoother.prepare(sr, 15.0f);
        mixSmoother.prepare(sr, 15.0f);
        vuCoeff = 1.0f - std::exp(-1.0f / (static_cast<float>(sr) * 0.18f));
        antiAliasL.setLowPass(sr * 2.0, std::min(19500.0, sr * 0.42), 0.7071f);
        antiAliasR.setLowPass(sr * 2.0, std::min(19500.0, sr * 0.42), 0.7071f);
        reset();
    }

    void reset() {
        bodyL.reset(); bodyR.reset();
        airL.reset(); airR.reset();
        tapeLpL.reset(); tapeLpR.reset();
        antiAliasL.reset(); antiAliasR.reset();
        dcPrevInL = dcPrevInR = dcPrevOutL = dcPrevOutR = 0.0f;
        prevSampleL = prevSampleR = 0.0f;
        lastWarmth = lastBody = lastAir = -999.0f;
        vuPower = 0.0f;
        vuDb.store(-24.0f, std::memory_order_relaxed);
        driveSmoother.reset(28.0f);
        mixSmoother.reset(1.0f);
    }

    void process(float* left, float* right, int numSamples, const ToneParams& p) noexcept {
        if (!p.enabled || numSamples <= 0) {
            vuPower *= 0.90f;
            const float rmsDb = linToDb(std::sqrt(std::max(vuPower, 1.0e-8f)));
            vuDb.store(clampf(rmsDb + 18.0f, -24.0f, 3.0f), std::memory_order_relaxed);
            return;
        }

        if (std::abs(p.body - lastBody) > 0.25f || std::abs(p.warmth - lastWarmth) > 0.25f || std::abs(p.air - lastAir) > 0.25f) {
            const float bodyDb = (p.body * 0.01f) * 4.5f;
            const float airDb = (p.air * 0.01f) * 6.0f;
            const float lpHz = 18500.0f - (p.warmth * 0.01f) * 7500.0f;
            bodyL.setPeak(sr, 190.0f, 0.75f, bodyDb);
            bodyR.setPeak(sr, 190.0f, 0.75f, bodyDb);
            airL.setHighShelf(sr, 10500.0f, airDb, 0.78f);
            airR.setHighShelf(sr, 10500.0f, airDb, 0.78f);
            tapeLpL.setLowPass(sr, lpHz, 0.707f);
            tapeLpR.setLowPass(sr, lpHz, 0.707f);
            lastBody = p.body;
            lastWarmth = p.warmth;
            lastAir = p.air;
        }

        const float targetDrive = clampf(p.drive, 0.0f, 100.0f);
        const float targetMix = clampf(p.mix * 0.01f, 0.0f, 1.0f);
        const float dcCoeff = coeffAt(0.996f, sr);

        for (int i = 0; i < numSamples; ++i) {
            const float inL = sanitize(left[i]);
            const float inR = right ? sanitize(right[i]) : inL;

            const float drvPct = driveSmoother.next(targetDrive);
            const float mix = mixSmoother.next(targetMix);

            float wetL = 0.0f;
            float wetR = 0.0f;
            if (p.hqMode) {
                const float midL = 0.5f * (prevSampleL + inL);
                const float midR = 0.5f * (prevSampleR + inR);
                (void)antiAliasL.process(shapeTransfer(midL, p.mode, drvPct));
                wetL = antiAliasL.process(shapeTransfer(inL, p.mode, drvPct));
                (void)antiAliasR.process(shapeTransfer(midR, p.mode, drvPct));
                wetR = antiAliasR.process(shapeTransfer(inR, p.mode, drvPct));
            } else {
                wetL = shapeTransfer(inL, p.mode, drvPct);
                wetR = shapeTransfer(inR, p.mode, drvPct);
            }
            prevSampleL = inL;
            prevSampleR = inR;

            const float outDcL = wetL - dcPrevInL + dcCoeff * dcPrevOutL;
            dcPrevInL = wetL; dcPrevOutL = sanitize(outDcL);
            const float outDcR = wetR - dcPrevInR + dcCoeff * dcPrevOutR;
            dcPrevInR = wetR; dcPrevOutR = sanitize(outDcR);

            wetL = airL.process(tapeLpL.process(bodyL.process(dcPrevOutL)));
            wetR = airR.process(tapeLpR.process(bodyR.process(dcPrevOutR)));

            const float outL = sanitize(inL * (1.0f - mix) + wetL * mix);
            const float outR = sanitize(inR * (1.0f - mix) + wetR * mix);
            left[i] = outL;
            if (right) right[i] = outR;

            const float monoSq = 0.5f * (outL * outL + outR * outR);
            vuPower += vuCoeff * (monoSq - vuPower);
        }

        const float rmsDb = linToDb(std::sqrt(std::max(vuPower, 1.0e-8f)));
        vuDb.store(clampf(rmsDb + 18.0f, -24.0f, 3.0f), std::memory_order_relaxed);
    }

    float getVuDb() const noexcept { return vuDb.load(std::memory_order_relaxed); }

private:
    double sr = 48000.0;
    Biquad bodyL, bodyR, airL, airR, tapeLpL, tapeLpR;
    Biquad antiAliasL, antiAliasR;
    OnePoleSmoother driveSmoother, mixSmoother;
    float dcPrevInL = 0.0f, dcPrevInR = 0.0f, dcPrevOutL = 0.0f, dcPrevOutR = 0.0f;
    float prevSampleL = 0.0f, prevSampleR = 0.0f;
    float lastWarmth = -999.0f, lastBody = -999.0f, lastAir = -999.0f;
    float vuCoeff = 0.0001f;
    float vuPower = 0.0f;
    std::atomic<float> vuDb{-24.0f};
};

} // namespace mateo::dsp
