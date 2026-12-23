#pragma once
#include "DspUtils.h"
#include <vector>

namespace mateo::dsp {

// Szczyt miedzyprobkowy: 8-krotne nadprobkowanie filtrem 16-punktowym (sinc z oknem Hanna)
class TruePeakDetector {
public:
    static constexpr int kTaps = 16, kPhases = 8;
    static constexpr int kDelay = kTaps / 2;   // wynik dotyczy odcinka x[n-8]..x[n-7]

    TruePeakDetector() {
        for (int p = 0; p < kPhases; ++p) {
            double sum = 0.0;
            for (int k = 0; k < kTaps; ++k) {
                const double u = static_cast<double>(p) / kPhases - static_cast<double>(k - (kTaps / 2 - 1));
                const double pu = 3.14159265358979323846 * u;
                const double s = std::abs(u) < 1.0e-9 ? 1.0 : std::sin(pu) / pu;
                const double w = 0.5 + 0.5 * std::cos(pu / (kTaps / 2 + 0.5));
                coeff[p][k] = static_cast<float>(s * w);
                sum += s * w;
            }
            for (int k = 0; k < kTaps; ++k) coeff[p][k] = static_cast<float>(coeff[p][k] / sum);
        }
        reset();
    }
    void reset() noexcept { hist.fill(0.0f); pos = 0; }

    float push(float x) noexcept {
        hist[static_cast<size_t>(pos)] = hist[static_cast<size_t>(pos + kTaps)] = x;
        pos = (pos + 1) % kTaps;
        const float* h = hist.data() + pos;    // od najstarszej do najnowszej
        float pk = std::abs(h[kTaps / 2]);
        for (int p = 0; p < kPhases; ++p) {
            float s = 0.0f;
            for (int k = 0; k < kTaps; ++k) s += h[k] * coeff[p][k];
            pk = std::max(pk, std::abs(s));
        }
        return pk;
    }
private:
    float coeff[kPhases][kTaps]{};
    std::array<float, 2 * kTaps> hist{};
    int pos = 0;
};

// Limiter True Peak z wyprzedzeniem. Zawsze opoznia o getLatency() probek, takze gdy jest wylaczony.
class TruePeakLimiter {
public:
    static int latencyFor(double sr) noexcept { return lookaheadFor(sr) + TruePeakDetector::kDelay; }

    void prepare(double sampleRate) {
        sr = sampleRate;
        n = lookaheadFor(sr);
        m = n + 2;
        dl.assign(static_cast<size_t>(n + TruePeakDetector::kDelay + 1), 0.0f);
        dr = dl;
        env.assign(static_cast<size_t>(n), 1.0f);
        dqV.assign(static_cast<size_t>(m + 1), 1.0f);
        dqT.assign(static_cast<size_t>(m + 1), 0);
        rel = std::exp(-1.0f / (static_cast<float>(sr) * 0.085f));
        reset();
    }
    void reset() {
        std::fill(dl.begin(), dl.end(), 0.0f); std::fill(dr.begin(), dr.end(), 0.0f);
        std::fill(env.begin(), env.end(), 1.0f);
        det[0].reset(); det[1].reset();
        w = ei = head = count = 0; t = 0; e = 1.0f; sum = n;
    }
    int getLatency() const noexcept { return n + TruePeakDetector::kDelay; }

    // zwraca najwieksza redukcje w dB
    float process(float* l, float* r, int num, float ceilingLin, bool on) noexcept {
        const float c = ceilingLin * 0.9772f;   // 0,2 dB zapasu
        sum = 0.0; for (float v : env) sum += v;
        float lowest = 1.0f;
        const int size = static_cast<int>(dl.size());
        for (int i = 0; i < num; ++i) {
            const float xl = l[i], xr = r ? r[i] : xl;
            const float tp = std::max(det[0].push(xl), r ? det[1].push(xr) : 0.0f);
            const float g = (on && tp > c) ? c / tp : 1.0f;

            // najmniejsza wartosc w oknie m probek
            while (count > 0 && dqV[idx(count - 1)] >= g) --count;
            dqV[idx(count)] = g; dqT[idx(count)] = t; ++count;
            if (t - dqT[idx(0)] >= m) { head = (head + 1) % (m + 1); --count; }
            ++t;
            const float mn = dqV[idx(0)];
            e = mn < e ? mn : mn + (e - mn) * rel;
            sum += e - env[static_cast<size_t>(ei)];
            env[static_cast<size_t>(ei)] = e;
            ei = (ei + 1) % n;
            const float gain = std::min(1.0f, static_cast<float>(sum / n));
            lowest = std::min(lowest, gain);

            dl[static_cast<size_t>(w)] = xl; dr[static_cast<size_t>(w)] = xr;
            w = (w + 1) % size;                 // najstarsza = sprzed getLatency() probek
            l[i] = dl[static_cast<size_t>(w)] * gain;
            if (r) r[i] = dr[static_cast<size_t>(w)] * gain;
        }
        return std::max(0.0f, -linToDb(lowest));
    }
private:
    static int lookaheadFor(double sr) noexcept { return std::max(16, static_cast<int>(sr * 0.0015)); }
    size_t idx(int k) const noexcept { return static_cast<size_t>((head + k) % (m + 1)); }
    double sr = 48000.0, sum = 0.0;
    int n = 72, m = 74, w = 0, ei = 0, head = 0, count = 0;
    long long t = 0;
    float e = 1.0f, rel = 0.999f;
    std::vector<float> dl, dr, env, dqV;
    std::vector<long long> dqT;
    TruePeakDetector det[2];
};

} // namespace mateo::dsp
