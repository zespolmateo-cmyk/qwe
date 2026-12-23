// Test dzwieku Mateo Vocal Suite. Kazdy blad konczy program kodem 1 (takze w wersji Release).
#include <cstdio>
#include <vector>
#include <cmath>
#include "../Source/DSP/PitchTuneModule.h"
#include "../Source/DSP/ToneModule.h"
#include "../Source/DSP/DynamicsModule.h"
#include "../Source/DSP/EqModule.h"
#include "../Source/DSP/DoublerModule.h"
#include "../Source/DSP/DelayModule.h"
#include "../Source/DSP/ReverbModule.h"
#include "../Source/DSP/LufsModule.h"

using namespace mateo::dsp;
using V = std::vector<float>;
static int failures = 0;
static double SR = 48000.0;
static const double PI = 3.14159265358979323846;

static void check(const char* name, bool ok, double value) {
    std::printf("%s %-58s %.3f\n", ok ? "[OK]  " : "[BLAD]", name, value);
    if (!ok) ++failures;
}
template <class M, class P> static void run(M& m, V& l, V& r, const P& p, size_t block = 256) {
    for (size_t i = 0; i < l.size(); i += block) m.process(&l[i], &r[i], static_cast<int>(std::min(block, l.size() - i)), p);
}
static double truePeakDb(const V& x, size_t from) {
    double pk = 0.0;
    for (size_t i = from + 32; i + 32 < x.size(); ++i)
        for (int f = 0; f < 8; ++f) {
            double s = 0.0;
            for (int k = -24; k <= 24; ++k) {
                const double u = f / 8.0 - k, sc = std::abs(u) < 1e-9 ? 1.0 : std::sin(PI * u) / (PI * u);
                s += x[static_cast<size_t>(static_cast<long>(i) + k)] * sc * (0.5 + 0.5 * std::cos(PI * u / 25.0));
            }
            pk = std::max(pk, std::abs(s));
        }
    return 20.0 * std::log10(pk + 1e-9);
}
static double freqOf(const V& x, size_t a, size_t b) {
    double first = -1, last = 0; int c = 0;
    for (size_t i = a + 1; i < b; ++i) if (x[i - 1] < 0 && x[i] >= 0) {
        const double p = static_cast<double>(i) - 1 + x[i - 1] / (x[i - 1] - x[i]);
        if (first < 0) first = p; else { ++c; last = p; }
    }
    return c * SR / (last - first);
}
static double rmsDb(const V& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += double(x[i]) * x[i]; return 10 * std::log10(s / double(b - a) + 1e-12); }
static V vowel(double f, double sec, double amp = 0.2) {
    V l(static_cast<size_t>(SR * sec));
    for (size_t i = 0; i < l.size(); ++i) { const double t = 2 * PI * f * double(i) / SR; l[i] = float(amp * (std::sin(t) + 0.5 * std::sin(2 * t) + 0.25 * std::sin(3 * t))); }
    return l;
}
static size_t peakAt(const V& x) { size_t a = 0; for (size_t i = 0; i < x.size(); ++i) if (std::abs(x[i]) > std::abs(x[a])) a = i; return a; }

int main() {
    // --- STROJENIE
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) {
        SR = sr;
        for (bool on : { true, false }) {
            PitchTuneModule m; m.prepare(sr); PitchTuneParams p; p.enabled = on;
            V l(size_t(sr / 2)); l[size_t(sr / 4)] = 0.5f; V r = l; run(m, l, r, p);
            check(on ? "opoznienie strojenia = zglaszane (probki roznicy)" : "opoznienie przy wylaczonym strojeniu",
                  peakAt(l) == size_t(sr / 4) + size_t(m.getLatencySamples(true)), double(peakAt(l)) - double(size_t(sr / 4)) - m.getLatencySamples(true));
        }
        for (double f : { 82.4, 110.0, 220.0, 660.0 }) {
            PitchTuneModule m; m.prepare(sr); PitchTuneParams p; V l = vowel(f, 1.0), r = l; run(m, l, r, p);
            check("wykrywanie wysokosci (blad w Hz)", m.isVoiced() && std::abs(m.getDetectedFreqHz() - f) < f * 0.006, m.getDetectedFreqHz() - f);
        }
    }
    SR = 48000.0;
    for (int mode : { 1, 3 }) {
        PitchTuneModule m; m.prepare(SR); PitchTuneParams p; p.mode = mode; p.depth = p.speed = 100; p.preserveVibrato = false; p.expression = 0;
        V l = vowel(440 * std::pow(2, 0.35 / 12), 3.0), r = l; run(m, l, r, p);
        const double c = 1200 * std::log2(freqOf(l, 96000, 144000) / 440);
        check(mode == 1 ? "strojenie +35 ct, Naturalny (zostaje ct)" : "strojenie +35 ct, Twarde (zostaje ct)", std::abs(c) < (mode == 1 ? 6 : 2), c);
    }
    for (int mode = 0; mode < 4; ++mode) {   // przejscia miedzy czysto a nieczysto bez trzaskow
        PitchTuneModule m; m.prepare(SR); PitchTuneParams p; p.scale = 0; p.mode = mode; p.depth = 100; p.speed = 100;
        V l(size_t(SR * 6)); double ph = 0, in = 0;
        for (size_t i = 0; i < l.size(); ++i) { ph += 2 * PI * 440 * std::pow(2, 0.4 * std::sin(2 * PI * 0.4 * double(i) / SR) / 12) / SR; l[i] = float(0.3 * std::sin(ph)); }
        for (size_t i = 9601; i < l.size(); ++i) in = std::max(in, double(std::abs(l[i] - l[i - 1])));
        V r = l; run(m, l, r, p); double out = 0;
        for (size_t i = 9601; i < l.size(); ++i) out = std::max(out, double(std::abs(l[i] - l[i - 1])));
        check("strojenie bez trzaskow (najwiekszy skok wzgledem wejscia)", out < in * 1.25, out / in);
        double lo = 1e9, hi = -1e9; for (size_t i = 9600; i + 480 < l.size(); i += 480) { const double a = rmsDb(l, i, i + 480); lo = std::min(lo, a); hi = std::max(hi, a); }
        check("strojenie: rowny poziom dzwieku (wahania dB)", hi - lo < 1.0, hi - lo);
    }
    for (float pct : { 0.0f, 200.0f }) {
        PitchTuneModule m; m.prepare(SR); PitchTuneParams p; p.pitchPct = pct; p.depth = 0; V l = vowel(220, 3), r = l; run(m, l, r, p);
        const double st = 12 * std::log2(freqOf(l, 96000, 144000) / 220); check("reczna zmiana wysokosci o oktawe (polt.)", std::abs(st - (pct < 1 ? -12 : 12)) < 0.1, st);
    }
    // --- LIMITER TRUE PEAK
    for (double f : { 997.0, 5000.0, 11025.0, 12000.0, 15999.0 }) for (float trim : { 0.0f, 12.0f }) {
        LufsModule m; m.prepare(SR); LufsParams p; p.autoMode = 0; p.ceilingTpDb = -1; p.outputTrimDb = trim;
        V l(size_t(SR * 1.5)); for (size_t i = 0; i < l.size(); ++i) l[i] = float((i / 9000 % 2 ? 1.0 : 0.1) * std::sin(2 * PI * f * double(i) / SR + PI / 4));
        V r = l; run(m, l, r, p); const double tp = truePeakDb(l, 4800); check("limiter: prawdziwy szczyt pod sufitem -1 dBTP", tp <= -0.98, tp);
    }
    {   LufsModule m; m.prepare(SR); LufsParams p; p.autoMode = 0; V l(48000); l[20000] = 0.25f; V r = l, in = l; run(m, l, r, p);
        const size_t d = size_t(m.getLatencySamples()); double e = 0; for (size_t i = d; i < l.size(); ++i) e = std::max(e, double(std::abs(l[i] - in[i - d])));
        check("limiter nic nie zmienia ponizej sufitu", e < 1e-6, e); }
    // --- POGLOS
    for (double sr : { 48000.0, 96000.0 }) for (float dec : { 0.5f, 1.0f, 2.1f, 4.0f, 8.0f }) for (float size : { 10.0f, 58.0f, 100.0f }) {
        SR = sr; ReverbModule m; m.prepare(sr); ReverbParams p; p.decaySec = dec; p.sizePct = size; p.mix = 100; p.duckingPct = 0; p.preDelayMs = 0; p.dampingPct = 0;
        V l(size_t(sr * (dec * 1.2 + 0.5))); V r = l; run(m, l, r, p); std::fill(l.begin(), l.end(), 0.0f); l[100] = 1; r = l; run(m, l, r, p);
        double tot = 0; V e(l.size()); for (size_t i = l.size(); i-- > 200;) { tot += double(l[i]) * l[i]; e[i] = float(tot); }
        size_t a = 0, b = 0; for (size_t i = 200; i < l.size(); ++i) { const double q = 10 * std::log10(e[i] / e[200] + 1e-30); if (!a && q < -5) a = i; if (!b && q < -25) { b = i; break; } }
        const double rt = 3.0 * double(b - a) / sr; check("poglos: zmierzony czas / ustawiony", rt / dec > 0.85 && rt / dec < 1.15, rt / dec);
    }
    SR = 48000.0;
    // --- LUFS
    {   LufsModule m; m.prepare(SR); LufsParams p; p.enabled = false; double t = 0;
        auto feed = [&](double sec, double amp) { V l(256), r; for (long k = 0; k < long(sec * SR / 256); ++k) { for (auto& x : l) { x = float(amp * std::sin(t)); t = std::fmod(t + 2 * PI * 997 / SR, 2 * PI); } r = l; m.process(l.data(), r.data(), 256, p); } };
        feed(5, 0.1); check("LUFS: sinus -20 dBFS stereo", std::abs(m.getInIntegrated() + 20) < 0.1, m.getInIntegrated());
        m.reset(); feed(605, 0.05); feed(605, 0.5); check("LUFS calosci po 20 min (10 cicho + 10 glosno, +20 dB)", std::abs(m.getInIntegrated() + 6.02) < 0.3, m.getInIntegrated()); }
    {   LufsModule m; m.prepare(SR); LufsParams p; p.targetLufs = -14; p.autoStrength = 100; p.autoSpeed = 40;
        V l(size_t(SR * 40)); for (size_t i = 0; i < l.size(); ++i) { const double s = double(i) / SR; l[i] = float((std::fmod(s, 16) < 8 ? 0.05 : 0.2) * std::sin(2 * PI * 300 * s)); }
        V r = l; run(m, l, r, p); const double d = rmsDb(l, size_t(SR * 30), size_t(SR * 32)) - rmsDb(l, size_t(SR * 22), size_t(SR * 24));
        check("Auto na zywo: z 12 dB roznicy zostaje", d > 9.0, d); }
    {   LufsModule m; m.prepare(SR); LufsParams p; p.targetLufs = -14; p.autoStrength = 100; V l = vowel(300, 6, 0.05), r = l; run(m, l, r, p); m.measureOut(l.data() + 192000, r.data() + 192000, 96000);
        check("Auto na zywo dochodzi do celu -14 LUFS", std::abs(m.getOutMomentary() + 14) < 0.6, m.getOutMomentary()); }
    // --- CALY TOR
    for (double sr : { 44100.0, 48000.0, 96000.0 }) {
        SR = sr; PitchTuneModule a; ToneModule b; DynamicsModule c; EqModule d; DoublerModule e; DelayModule f; ReverbModule g; LufsModule h;
        a.prepare(sr); b.prepare(sr); c.prepare(sr); d.prepare(sr); e.prepare(sr); f.prepare(sr); g.prepare(sr); h.prepare(sr);
        DoublerParams ep; ep.enabled = true; ep.voices = 4; DelayParams fp; fp.enabled = true; ReverbParams gp; gp.enabled = true;
        V l = vowel(392, 3, 0.4), r = l; bool finite = true;
        run(a, l, r, PitchTuneParams{}, 333); run(b, l, r, ToneParams{}, 64); run(c, l, r, DynamicsParams{}, 1); run(d, l, r, EqParams{}, 512); run(e, l, r, ep); run(f, l, r, fp); run(g, l, r, gp); run(h, l, r, LufsParams{}, 4096);
        double pk = 0; for (size_t i = 0; i < l.size(); ++i) { finite = finite && std::isfinite(l[i]) && std::isfinite(r[i]); pk = std::max(pk, double(std::abs(l[i]))); }
        check("caly tor: wynik poprawny, szczyt", finite && pk > 0.05 && pk < 0.9, pk); check("caly tor: nuta G4", a.getTargetMidi() == 67, a.getTargetMidi());
    }
    std::printf(failures ? "\nBLEDOW: %d\n" : "\nWSZYSTKO OK (%d bledow)\n", failures);
    return failures ? 1 : 0;
}
