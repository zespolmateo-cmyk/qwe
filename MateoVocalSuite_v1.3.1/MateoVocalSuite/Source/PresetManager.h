#pragma once
#include "PluginParameters.h"
#include <array>
#include <vector>
#include <utility>

namespace mateo {

struct FactoryPreset {
    const char* nameUtf8;
    std::vector<std::pair<const char*, float>> values;
};

struct PlatformProfile {
    const char* shortLabelUtf8;
    const char* targetLabelUtf8;
    float targetLufs;
    float ceilingTpDb;
};

class PresetManager {
public:
    static constexpr int kNumStyles = 20;

    static const std::array<const char*, kNumStyles>& getStyleNamesUtf8() {
        static constexpr std::array<const char*, kNumStyles> kStyles = {
            "Disco Polo",
            "Folk / Biesiada",
            "Dance / Eurodance",
            "Techno",
            "House",
            "Rock",
            "Latino / Reggaeton",
            "Pop",
            "R&B / Soul",
            "Hip-Hop / Rap",
            "Trap",
            "Ballada",
            "Blues / Jazz",
            "Country",
            "Reggae",
            "Metal",
            "Indie / Alternatywa",
            "Klub / EDM",
            "Akustyczny / Unplugged",
            "Lektor / Podcast"
        };
        return kStyles;
    }

    static juce::StringArray getStyleChoices() {
        juce::StringArray arr;
        for (const char* s : getStyleNamesUtf8()) arr.add(params::pl(s));
        return arr;
    }

    static const std::vector<PlatformProfile>& getPlatformProfiles() {
        static const std::vector<PlatformProfile> kPlatforms = {
            { "YouTube",        "-14", -14.0f, -1.0f },
            { "Spotify",        "-14", -14.0f, -1.0f },
            { "Spotify Głośny", "-11", -11.0f, -2.0f },
            { "Spotify Cichy",  "-19", -19.0f, -1.0f },
            { "Apple Music",    "-16", -16.0f, -1.0f },
            { "Tidal",          "-14", -14.0f, -1.0f },
            { "Amazon",         "-14", -14.0f, -2.0f },
            { "Deezer",         "-15", -15.0f, -1.0f },
            { "SoundCloud",     "-14", -14.0f, -1.0f },
            { "TikTok",         "-14", -14.0f, -1.0f },
            { "Podcast",        "-16", -16.0f, -1.0f },
            { "EBU R128",       "-23", -23.0f, -1.0f },
            { "Podcast Mono",   "-19", -19.0f, -1.0f },
            { "ATSC A/85",      "-24", -24.0f, -2.0f },
            { "Radio / Klub",   "-9",   -9.0f, -1.0f },
            { "CD Master",      "-11", -11.0f, -0.3f },
            { "Własny",         "±",   -14.0f, -1.0f }
        };
        return kPlatforms;
    }

    static void applyPlatformProfile(juce::AudioProcessorValueTreeState& apvts, int idx) {
        const auto& list = getPlatformProfiles();
        if (idx < 0 || idx >= static_cast<int>(list.size())) return;
        setParam(apvts, params::ID::lufsPlatform, static_cast<float>(idx));
        if (idx < 16) { // keep user target intact for "Własny"
            setParam(apvts, params::ID::lufsTarget, list[static_cast<size_t>(idx)].targetLufs);
            setParam(apvts, params::ID::lufsCeilingTp, list[static_cast<size_t>(idx)].ceilingTpDb);
        }
    }

    // 8×20 = 160 musical style presets applied independently per tab!
    static void applyModuleStylePreset(juce::AudioProcessorValueTreeState& apvts, int moduleIdx, int styleIdx) {
        using namespace params::ID;
        const int s = std::clamp(styleIdx, 0, kNumStyles - 1);

        // Columns match the 20 style names above:
        // 0 DiscoPolo, 1 Folk, 2 Dance, 3 Techno, 4 House, 5 Rock, 6 Latino, 7 Pop, 8 R&B, 9 HipHop,
        // 10 Trap, 11 Ballada, 12 BluesJazz, 13 Country, 14 Reggae, 15 Metal, 16 Indie, 17 EDM, 18 Acoustic, 19 Lektor
        switch (moduleIdx) {
            case 0: { // STROJENIE
                struct T { float on, mode, speed, depth, expr, trans, mix, vib, sib; };
                static constexpr std::array<T, kNumStyles> k = {{
                    {1, 2, 84, 92, 65, 48, 100, 1, 1}, // Disco Polo
                    {1, 0, 42, 68, 92, 82,  88, 1, 1}, // Folk
                    {1, 2, 88, 95, 60, 40, 100, 1, 1}, // Dance
                    {1, 3, 96, 100, 25, 14, 100, 0, 1}, // Techno
                    {1, 2, 82, 90, 62, 46, 100, 1, 1}, // House
                    {1, 0, 45, 65, 90, 80,  82, 1, 1}, // Rock
                    {1, 2, 86, 94, 68, 42, 100, 1, 1}, // Latino
                    {1, 2, 80, 90, 72, 54, 100, 1, 1}, // Pop
                    {1, 1, 65, 80, 85, 75, 100, 1, 1}, // R&B
                    {1, 2, 88, 94, 52, 32, 100, 0, 1}, // Hip-Hop
                    {1, 3, 98, 100, 28, 10, 100, 0, 1}, // Trap
                    {1, 0, 38, 66, 95, 88,  92, 1, 1}, // Ballada
                    {1, 0, 30, 52, 98, 92,  75, 1, 1}, // Blues / Jazz
                    {1, 1, 56, 74, 88, 76,  90, 1, 1}, // Country
                    {1, 1, 60, 78, 86, 74,  92, 1, 1}, // Reggae
                    {1, 0, 48, 62, 88, 78,  78, 1, 1}, // Metal
                    {1, 1, 58, 75, 84, 72,  88, 1, 1}, // Indie
                    {1, 3, 95, 100, 30, 16, 100, 0, 1}, // Klub / EDM
                    {1, 0, 32, 55, 96, 90,  70, 1, 1}, // Akustyczny
                    {0, 0, 20, 40, 100, 95,  0, 1, 1}, // Lektor
                }};
                const auto& r = k[static_cast<size_t>(s)];
                setParam(apvts, tuneEnabled, r.on); setParam(apvts, tuneMode, r.mode);
                setParam(apvts, tuneSpeed, r.speed); setParam(apvts, tuneDepth, r.depth);
                setParam(apvts, tuneExpression, r.expr); setParam(apvts, tuneTransition, r.trans);
                setParam(apvts, tuneMix, r.mix); setParam(apvts, tunePreserveVibrato, r.vib);
                setParam(apvts, tuneSibilanceProtect, r.sib);
                break;
            }
            case 1: { // BARWA
                struct T { float mode, drive, warmth, body, air, mix; };
                static constexpr std::array<T, kNumStyles> k = {{
                    {2, 32, 18, 22, 48, 100}, // Disco Polo
                    {0, 28, 48, 36, 26, 100}, // Folk
                    {2, 34, 15, 20, 52, 100}, // Dance
                    {2, 48, 12, 24, 56, 100}, // Techno
                    {1, 30, 28, 26, 44, 100}, // House
                    {1, 56, 26, 42, 36, 100}, // Rock
                    {0, 26, 30, 28, 46, 100}, // Latino
                    {2, 22, 20, 16, 52, 100}, // Pop
                    {0, 28, 35, 22, 30, 100}, // R&B
                    {2, 38, 18, 32, 42, 100}, // Hip-Hop
                    {2, 42, 14, 28, 48, 100}, // Trap
                    {0, 32, 54, 34, 26, 100}, // Ballada
                    {0, 24, 60, 38, 20, 100}, // Blues / Jazz
                    {1, 34, 40, 32, 34, 100}, // Country
                    {1, 30, 52, 40, 22, 100}, // Reggae
                    {2, 68, 16, 46, 40, 100}, // Metal
                    {1, 36, 38, 28, 32, 100}, // Indie
                    {2, 40, 12, 18, 58, 100}, // Klub / EDM
                    {0, 18, 44, 28, 28, 100}, // Akustyczny
                    {0, 14, 32, 30, 22, 100}, // Lektor
                }};
                const auto& r = k[static_cast<size_t>(s)];
                setParam(apvts, toneEnabled, 1.0f); setParam(apvts, toneMode, r.mode);
                setParam(apvts, toneDrive, r.drive); setParam(apvts, toneWarmth, r.warmth);
                setParam(apvts, toneBody, r.body); setParam(apvts, toneAir, r.air);
                setParam(apvts, toneMix, r.mix);
                break;
            }
            case 2: { // DYNAMIKA
                struct T { float gate, thresh, ratio, atk, rel, makeup, deEss, mix; };
                static constexpr std::array<T, kNumStyles> k = {{
                    {-56, -22, 4.8f, 4.5f,  80, 3.8f, 48, 100}, // Disco Polo
                    {-58, -17, 3.0f, 12.0f, 140, 2.0f, 28, 100}, // Folk
                    {-55, -24, 5.5f, 3.5f,  70, 4.2f, 52, 100}, // Dance
                    {-52, -25, 6.5f, 2.5f,  60, 4.8f, 55, 100}, // Techno
                    {-56, -22, 4.5f, 5.0f,  85, 3.6f, 46, 100}, // House
                    {-50, -21, 5.5f, 4.0f,  75, 4.0f, 36, 100}, // Rock
                    {-56, -21, 4.2f, 5.5f,  92, 3.2f, 45, 100}, // Latino
                    {-58, -22, 4.5f, 5.0f,  85, 3.5f, 45, 100}, // Pop
                    {-60, -18, 3.5f, 8.0f, 110, 2.0f, 30, 100}, // R&B
                    {-52, -24, 5.8f, 3.0f,  68, 4.5f, 50, 100}, // Hip-Hop
                    {-52, -24, 6.0f, 2.5f,  62, 4.6f, 52, 100}, // Trap
                    {-62, -16, 2.8f, 14.0f, 160, 1.5f, 24, 100}, // Ballada
                    {-64, -15, 2.2f, 18.0f, 190, 1.2f, 20, 100}, // Blues / Jazz
                    {-58, -18, 3.2f, 10.0f, 130, 2.2f, 30, 100}, // Country
                    {-60, -19, 3.4f, 11.0f, 135, 2.0f, 28, 100}, // Reggae
                    {-46, -25, 7.0f, 2.0f,  55, 5.2f, 42, 100}, // Metal
                    {-60, -19, 3.6f, 9.0f, 120, 2.4f, 32, 100}, // Indie
                    {-54, -26, 6.5f, 2.5f,  58, 5.0f, 55, 100}, // Klub / EDM
                    {-62, -16, 2.6f, 16.0f, 170, 1.5f, 22, 100}, // Akustyczny
                    {-48, -20, 4.0f, 6.0f, 130, 3.0f, 40, 100}, // Lektor
                }};
                const auto& r = k[static_cast<size_t>(s)];
                setParam(apvts, dynEnabled, 1.0f); setParam(apvts, dynGateThresh, r.gate);
                setParam(apvts, dynThreshold, r.thresh); setParam(apvts, dynRatio, r.ratio);
                setParam(apvts, dynAttack, r.atk); setParam(apvts, dynRelease, r.rel);
                setParam(apvts, dynMakeup, r.makeup); setParam(apvts, dynDeEsser, r.deEss);
                setParam(apvts, dynMix, r.mix);
                break;
            }
            case 3: { // KOREKTOR
                struct T { float hpf, lf, lg, m1f, m1g, m1q, m2f, m2g, m2q, af, ag, lpf; };
                static constexpr std::array<T, kNumStyles> k = {{
                    {110, 180, -0.5f, 380, -2.5f, 1.6f, 3200, 3.2f, 1.1f, 10000, 3.8f, 18500}, // Disco Polo
                    { 85, 165,  1.2f, 440, -1.2f, 1.3f, 2600, 1.8f, 1.1f,  9000, 2.0f, 17500}, // Folk
                    {118, 175, -1.0f, 400, -2.8f, 1.7f, 3400, 3.5f, 1.2f, 10500, 4.2f, 19000}, // Dance
                    {135, 190, -1.5f, 360, -3.2f, 1.8f, 3600, 3.8f, 1.3f, 11000, 4.5f, 18500}, // Techno
                    {115, 170, -0.5f, 420, -2.2f, 1.5f, 3100, 2.8f, 1.1f, 10000, 3.6f, 18500}, // House
                    {120, 165,  0.5f, 390, -2.2f, 1.5f, 2400, 3.5f, 1.0f,  9000, 3.0f, 17000}, // Rock
                    {100, 170,  0.8f, 410, -2.0f, 1.4f, 3000, 2.8f, 1.1f,  9800, 3.5f, 18500}, // Latino
                    {105, 165,  0.0f, 420, -2.4f, 1.5f, 3400, 3.0f, 1.1f, 10000, 4.0f, 19000}, // Pop
                    { 85, 160,  0.5f, 420, -1.5f, 1.4f, 2800, 2.0f, 1.1f,  9500, 2.5f, 18500}, // R&B
                    {112, 160,  1.0f, 380, -2.8f, 1.6f, 3000, 3.2f, 1.1f,  9500, 3.8f, 18000}, // Hip-Hop
                    {120, 175, -0.8f, 360, -3.0f, 1.8f, 3200, 3.5f, 1.2f, 10500, 4.5f, 18500}, // Trap
                    { 75, 155,  1.5f, 430, -1.0f, 1.2f, 2600, 1.2f, 1.0f,  9000, 2.2f, 18000}, // Ballada
                    { 70, 150,  1.8f, 460, -0.8f, 1.1f, 2300, 1.0f, 0.9f,  8500, 1.5f, 16500}, // Blues / Jazz
                    { 92, 165,  0.8f, 420, -1.6f, 1.3f, 2900, 2.4f, 1.1f,  9500, 2.8f, 18000}, // Country
                    { 80, 150,  1.6f, 400, -1.8f, 1.4f, 2500, 1.6f, 1.0f,  8800, 1.8f, 16800}, // Reggae
                    {130, 180, -0.5f, 350, -3.5f, 1.8f, 2200, 4.0f, 1.1f,  8500, 3.2f, 16500}, // Metal
                    { 95, 165,  0.4f, 440, -1.6f, 1.3f, 2800, 2.2f, 1.0f,  9500, 2.8f, 18000}, // Indie
                    {128, 185, -1.2f, 380, -3.2f, 1.7f, 3500, 3.8f, 1.2f, 11000, 4.8f, 19500}, // Klub / EDM
                    { 80, 160,  1.0f, 430, -1.2f, 1.2f, 2700, 1.5f, 1.0f,  9200, 2.2f, 18000}, // Akustyczny
                    { 90, 155,  1.8f, 360, -2.0f, 1.4f, 3200, 1.8f, 1.1f,  9000, 2.0f, 17500}, // Lektor
                }};
                const auto& r = k[static_cast<size_t>(s)];
                setParam(apvts, eqEnabled, 1.0f); setParam(apvts, eqHpfHz, r.hpf);
                setParam(apvts, eqLowFreq, r.lf); setParam(apvts, eqLowGain, r.lg);
                setParam(apvts, eqMid1Freq, r.m1f); setParam(apvts, eqMid1Gain, r.m1g); setParam(apvts, eqMid1Q, r.m1q);
                setParam(apvts, eqMid2Freq, r.m2f); setParam(apvts, eqMid2Gain, r.m2g); setParam(apvts, eqMid2Q, r.m2q);
                setParam(apvts, eqAirFreq, r.af); setParam(apvts, eqAirGain, r.ag);
                setParam(apvts, eqLpfHz, r.lpf);
                break;
            }
            case 4: { // DUBLER
                struct T { float on, voices, detune, delay, width, human, lowCut, mix; };
                static constexpr std::array<T, kNumStyles> k = {{
                    {1, 0, 14, 22, 90, 32, 200, 28}, // Disco Polo
                    {0, 0, 10, 18, 70, 48, 170, 20}, // Folk
                    {1, 1, 16, 26, 95, 38, 220, 34}, // Dance
                    {1, 0, 18, 24, 100, 24, 260, 30}, // Techno
                    {1, 0, 14, 22, 92, 34, 210, 28}, // House
                    {1, 0, 15, 20, 88, 42, 200, 26}, // Rock
                    {1, 0, 12, 22, 85, 36, 190, 22}, // Latino
                    {1, 0, 12, 22, 88, 35, 190, 20}, // Pop
                    {0, 0, 12, 22, 85, 35, 180, 32}, // R&B
                    {0, 0, 10, 18, 80, 30, 200, 18}, // Hip-Hop
                    {1, 0, 15, 20, 92, 28, 230, 24}, // Trap
                    {0, 0,  9, 24, 78, 52, 160, 18}, // Ballada
                    {0, 0,  8, 18, 65, 55, 150, 14}, // Blues / Jazz
                    {0, 0, 10, 19, 75, 45, 175, 16}, // Country
                    {0, 0, 11, 21, 80, 44, 175, 20}, // Reggae
                    {1, 1, 20, 26, 95, 35, 240, 32}, // Metal
                    {1, 0, 14, 28, 90, 50, 190, 26}, // Indie
                    {1, 1, 18, 28, 100, 30, 250, 38}, // Klub / EDM
                    {0, 0,  8, 16, 60, 50, 160, 12}, // Akustyczny
                    {0, 0,  4, 12, 30, 20, 200,  0}, // Lektor
                }};
                const auto& r = k[static_cast<size_t>(s)];
                setParam(apvts, dblEnabled, r.on); setParam(apvts, dblVoices, r.voices);
                setParam(apvts, dblDetune, r.detune); setParam(apvts, dblDelay, r.delay);
                setParam(apvts, dblWidth, r.width); setParam(apvts, dblHumanize, r.human);
                setParam(apvts, dblLowCut, r.lowCut); setParam(apvts, dblMix, r.mix);
                break;
            }
            case 5: { // OPÓŹNIENIE
                struct T { float on, timeMs, sync, div, fb, pp, hp, lp, duck, mix; };
                static constexpr std::array<T, kNumStyles> k = {{
                    {1, 230, 1, 1, 26, 1, 260, 5800, 45, 20}, // Disco Polo
                    {1, 185, 0, 1, 18, 0, 240, 4600, 38, 14}, // Folk
                    {1, 250, 1, 2, 34, 1, 280, 6200, 52, 24}, // Dance
                    {1, 330, 1, 2, 48, 1, 320, 4800, 58, 28}, // Techno
                    {1, 360, 1, 2, 38, 1, 280, 5600, 50, 24}, // House
                    {1, 145, 0, 1, 18, 0, 220, 4800, 35, 18}, // Rock
                    {1, 375, 1, 2, 32, 1, 260, 5500, 48, 22}, // Latino
                    {1, 250, 1, 1, 24, 1, 250, 5600, 50, 16}, // Pop
                    {0, 375, 0, 2, 34, 1, 220, 5200, 35, 24}, // R&B
                    {1, 320, 1, 3, 28, 1, 260, 5000, 55, 18}, // Hip-Hop
                    {1, 375, 1, 2, 34, 1, 280, 5200, 58, 22}, // Trap
                    {1, 480, 0, 3, 28, 1, 200, 4400, 46, 18}, // Ballada
                    {0, 420, 0, 3, 20, 0, 200, 3800, 40, 12}, // Blues / Jazz
                    {1, 125, 0, 1, 16, 0, 240, 4800, 38, 14}, // Country
                    {1, 440, 1, 2, 58, 1, 260, 3800, 42, 32}, // Reggae
                    {1, 160, 0, 1, 16, 0, 280, 4600, 48, 14}, // Metal
                    {1, 390, 1, 2, 42, 1, 230, 4900, 40, 24}, // Indie
                    {1, 375, 1, 2, 44, 1, 300, 6500, 60, 28}, // Klub / EDM
                    {0, 310, 0, 1, 18, 0, 220, 4400, 42, 10}, // Akustyczny
                    {0, 120, 0, 0,  0, 0, 250, 4500,  0,  0}, // Lektor
                }};
                const auto& r = k[static_cast<size_t>(s)];
                setParam(apvts, dlyEnabled, r.on); setParam(apvts, dlyTimeMs, r.timeMs);
                setParam(apvts, dlySync, r.sync); setParam(apvts, dlySyncDiv, r.div);
                setParam(apvts, dlyFeedback, r.fb); setParam(apvts, dlyPingPong, r.pp);
                setParam(apvts, dlyLowCut, r.hp); setParam(apvts, dlyHighCut, r.lp);
                setParam(apvts, dlyDucking, r.duck); setParam(apvts, dlyMix, r.mix);
                break;
            }
            case 6: { // POGŁOS
                struct T { float on, size, decay, pre, damp, width, lc, duck, mix; };
                static constexpr std::array<T, kNumStyles> k = {{
                    {1, 56, 1.85f, 22, 38, 92, 220, 36, 22}, // Disco Polo
                    {1, 62, 2.20f, 18, 48, 84, 190, 26, 24}, // Folk
                    {1, 64, 2.30f, 26, 36, 98, 240, 44, 26}, // Dance
                    {1, 74, 3.20f, 20, 46, 100, 280, 50, 28}, // Techno
                    {1, 62, 2.10f, 24, 38, 96, 230, 42, 24}, // House
                    {1, 42, 1.40f, 18, 42, 82, 200, 30, 16}, // Rock
                    {1, 60, 2.00f, 26, 38, 94, 210, 34, 22}, // Latino
                    {1, 52, 1.70f, 28, 36, 92, 220, 35, 18}, // Pop
                    {1, 58, 2.10f, 24, 42, 90, 180, 25, 22}, // R&B
                    {1, 42, 1.25f, 16, 48, 80, 230, 48, 14}, // Hip-Hop
                    {1, 48, 1.40f, 16, 44, 88, 240, 46, 18}, // Trap
                    {1, 78, 3.40f, 38, 46, 96, 170, 24, 30}, // Ballada
                    {1, 50, 1.65f, 20, 54, 80, 160, 20, 18}, // Blues / Jazz
                    {1, 54, 1.75f, 22, 44, 86, 190, 28, 18}, // Country
                    {1, 68, 2.60f, 28, 52, 94, 220, 34, 26}, // Reggae
                    {1, 40, 1.20f, 14, 46, 78, 240, 42, 12}, // Metal
                    {1, 72, 2.95f, 30, 50, 96, 200, 28, 28}, // Indie
                    {1, 72, 2.85f, 22, 34, 100, 260, 50, 28}, // Klub / EDM
                    {1, 48, 1.55f, 18, 48, 82, 180, 22, 16}, // Akustyczny
                    {0, 28, 0.70f,  8, 65, 45, 220,  0,  0}, // Lektor
                }};
                const auto& r = k[static_cast<size_t>(s)];
                setParam(apvts, revEnabled, r.on); setParam(apvts, revSize, r.size);
                setParam(apvts, revDecay, r.decay); setParam(apvts, revPreDelay, r.pre);
                setParam(apvts, revDamping, r.damp); setParam(apvts, revWidth, r.width);
                setParam(apvts, revLowCut, r.lc); setParam(apvts, revDucking, r.duck);
                setParam(apvts, revMix, r.mix);
                break;
            }
            case 7: { // LUFS / PLATFORMY
                struct T { float plat, autoM, target, ceilTp, str, spd, lra; };
                static constexpr std::array<T, kNumStyles> k = {{
                    {14, 2, -11.0f, -1.0f, 90, 50,  6.0f}, // Disco Polo (Radio/Klub loud)
                    { 1, 2, -14.0f, -1.0f, 80, 35,  9.0f}, // Folk
                    { 2, 2, -11.0f, -1.5f, 90, 55,  6.0f}, // Dance
                    { 2, 2, -10.5f, -1.5f, 92, 60,  5.5f}, // Techno
                    { 1, 2, -13.0f, -1.0f, 88, 48,  6.5f}, // House
                    { 1, 1, -13.0f, -1.0f, 85, 38,  8.5f}, // Rock
                    { 1, 2, -14.0f, -1.0f, 86, 45,  7.0f}, // Latino
                    { 1, 2, -14.0f, -1.0f, 85, 40,  8.0f}, // Pop
                    { 1, 2, -14.0f, -1.0f, 85, 40,  8.0f}, // R&B
                    { 2, 2, -12.0f, -1.0f, 90, 52,  6.5f}, // Hip-Hop
                    { 2, 2, -11.5f, -1.0f, 92, 55,  6.0f}, // Trap
                    { 4, 1, -16.0f, -1.0f, 75, 28, 12.0f}, // Ballada
                    { 4, 1, -16.0f, -1.0f, 70, 22, 14.0f}, // Blues / Jazz
                    { 1, 1, -14.0f, -1.0f, 80, 32,  9.5f}, // Country
                    { 1, 2, -14.0f, -1.0f, 82, 36,  8.5f}, // Reggae
                    { 2, 1, -11.0f, -1.0f, 90, 46,  6.0f}, // Metal
                    { 4, 1, -15.0f, -1.0f, 78, 30, 10.5f}, // Indie
                    {14, 2,  -9.5f, -1.0f, 95, 62,  5.0f}, // Klub / EDM
                    { 4, 1, -16.0f, -1.0f, 72, 25, 13.0f}, // Akustyczny
                    {10, 2, -16.0f, -1.0f, 90, 45,  5.5f}, // Lektor / Podcast
                }};
                const auto& r = k[static_cast<size_t>(s)];
                setParam(apvts, lufsEnabled, 1.0f); setParam(apvts, lufsPlatform, r.plat);
                setParam(apvts, lufsAutoMode, r.autoM); setParam(apvts, lufsTarget, r.target);
                setParam(apvts, lufsCeilingTp, r.ceilTp); setParam(apvts, lufsAutoStrength, r.str);
                setParam(apvts, lufsAutoSpeed, r.spd); setParam(apvts, lufsLraTarget, r.lra);
                setParam(apvts, lufsLimiterTp, 1.0f);
                break;
            }
            default: break;
        }
    }

    static void applyFullStylePreset(juce::AudioProcessorValueTreeState& apvts, int styleIdx) {
        for (int m = 0; m < 8; ++m)
            applyModuleStylePreset(apvts, m, styleIdx);
    }

    static const std::vector<FactoryPreset>& getFactoryPresets() {
        using namespace params::ID;
        static const std::vector<FactoryPreset> kPresets = {
            {
                "Naturalny wokal R&B",
                {
                    {tuneEnabled, 1}, {tuneKey, 7}, {tuneScale, 1}, {tuneMode, 1},
                    {tunePitchPct, 100}, {tuneFormantPct, 50}, {tunePreserveVibrato, 1}, {tuneSibilanceProtect, 1},
                    {tuneSpeed, 65}, {tuneDepth, 80}, {tuneExpression, 85}, {tuneTransition, 75}, {tuneMix, 100},
                    {toneEnabled, 1}, {toneMode, 0}, {toneDrive, 28}, {toneWarmth, 35}, {toneBody, 22}, {toneAir, 30}, {toneMix, 100},
                    {dynEnabled, 1}, {dynGateThresh, -60}, {dynThreshold, -18}, {dynRatio, 3.5f}, {dynAttack, 8}, {dynRelease, 110}, {dynMakeup, 2}, {dynDeEsser, 30}, {dynMix, 100},
                    {eqEnabled, 1}, {eqHpfHz, 85}, {eqLowFreq, 160}, {eqLowGain, 0.5f}, {eqMid1Freq, 420}, {eqMid1Gain, -1.5f}, {eqMid1Q, 1.4f},
                    {eqMid2Freq, 2800}, {eqMid2Gain, 2.0f}, {eqMid2Q, 1.1f}, {eqAirFreq, 9500}, {eqAirGain, 2.5f}, {eqLpfHz, 18500},
                    {dblEnabled, 0}, {dlyEnabled, 0},
                    {revEnabled, 1}, {revSize, 58}, {revDecay, 2.1f}, {revPreDelay, 24}, {revDamping, 42}, {revWidth, 90}, {revLowCut, 180}, {revDucking, 25}, {revMix, 22},
                    {lufsEnabled, 1}, {lufsPlatform, 1}, {lufsAutoMode, 2}, {lufsTarget, -14.0f}, {lufsCeilingTp, -1.0f}, {lufsAutoStrength, 85}, {lufsAutoSpeed, 40}, {lufsLraTarget, 8.0f}, {lufsLimiterTp, 1}, {lufsAutoLearn, 1}
                }
            },
            {
                "Popowy lead",
                {
                    {tuneEnabled, 1}, {tuneMode, 2}, {tuneSpeed, 82}, {tuneDepth, 92}, {tuneExpression, 70}, {tuneTransition, 55}, {tuneMix, 100},
                    {toneEnabled, 1}, {toneMode, 2}, {toneDrive, 22}, {toneWarmth, 20}, {toneBody, 15}, {toneAir, 52},
                    {dynEnabled, 1}, {dynThreshold, -22}, {dynRatio, 4.5f}, {dynAttack, 5}, {dynRelease, 85}, {dynMakeup, 3.5f}, {dynDeEsser, 45},
                    {eqEnabled, 1}, {eqHpfHz, 105}, {eqMid1Gain, -2.5f}, {eqMid2Freq, 3400}, {eqMid2Gain, 3.0f}, {eqAirGain, 4.0f},
                    {dblEnabled, 1}, {dblVoices, 0}, {dblMix, 18},
                    {dlyEnabled, 1}, {dlySync, 1}, {dlySyncDiv, 1}, {dlyFeedback, 24}, {dlyDucking, 50}, {dlyMix, 16},
                    {revEnabled, 1}, {revSize, 52}, {revDecay, 1.7f}, {revPreDelay, 28}, {revDucking, 35}, {revMix, 18},
                    {lufsEnabled, 1}, {lufsPlatform, 1}, {lufsTarget, -14.0f}
                }
            },
            {
                "Nowoczesny rap / trap",
                {
                    {tuneEnabled, 1}, {tuneMode, 3}, {tuneSpeed, 98}, {tuneDepth, 100}, {tuneExpression, 35}, {tuneTransition, 12}, {tuneMix, 100},
                    {toneEnabled, 1}, {toneMode, 2}, {toneDrive, 40}, {toneWarmth, 15}, {toneBody, 30}, {toneAir, 45},
                    {dynEnabled, 1}, {dynThreshold, -24}, {dynRatio, 6.0f}, {dynAttack, 3}, {dynRelease, 65}, {dynMakeup, 4.5f}, {dynDeEsser, 50},
                    {eqEnabled, 1}, {eqHpfHz, 115}, {eqMid1Gain, -3.0f}, {eqMid2Gain, 3.5f}, {eqAirGain, 4.5f},
                    {dblEnabled, 0}, {dlyEnabled, 1}, {dlySync, 1}, {dlySyncDiv, 2}, {dlyFeedback, 32}, {dlyDucking, 55}, {dlyMix, 20},
                    {revEnabled, 1}, {revSize, 45}, {revDecay, 1.3f}, {revPreDelay, 16}, {revDucking, 45}, {revMix, 15},
                    {lufsEnabled, 1}, {lufsPlatform, 2}, {lufsTarget, -11.5f}
                }
            },
            {
                "Ciepła ballada",
                {
                    {tuneEnabled, 1}, {tuneMode, 0}, {tuneSpeed, 38}, {tuneDepth, 68}, {tuneExpression, 95}, {tuneTransition, 88}, {tuneMix, 95},
                    {toneEnabled, 1}, {toneMode, 0}, {toneDrive, 34}, {toneWarmth, 55}, {toneBody, 35}, {toneAir, 25},
                    {dynEnabled, 1}, {dynThreshold, -16}, {dynRatio, 2.8f}, {dynAttack, 14}, {dynRelease, 160}, {dynMakeup, 1.5f}, {dynDeEsser, 25},
                    {eqEnabled, 1}, {eqHpfHz, 75}, {eqLowGain, 1.5f}, {eqMid1Gain, -1.0f}, {eqMid2Gain, 1.2f}, {eqAirGain, 2.0f},
                    {dblEnabled, 0}, {dlyEnabled, 1}, {dlyTimeMs, 480}, {dlyFeedback, 28}, {dlyDucking, 45}, {dlyMix, 18},
                    {revEnabled, 1}, {revSize, 78}, {revDecay, 3.4f}, {revPreDelay, 38}, {revDucking, 25}, {revMix, 30},
                    {lufsEnabled, 1}, {lufsPlatform, 4}, {lufsTarget, -16.0f}
                }
            },
            {
                "Mocny rock",
                {
                    {tuneEnabled, 1}, {tuneMode, 0}, {tuneSpeed, 45}, {tuneDepth, 65}, {tuneExpression, 90}, {tuneTransition, 80}, {tuneMix, 85},
                    {toneEnabled, 1}, {toneMode, 1}, {toneDrive, 58}, {toneWarmth, 28}, {toneBody, 40}, {toneAir, 35},
                    {dynEnabled, 1}, {dynThreshold, -21}, {dynRatio, 5.5f}, {dynAttack, 4}, {dynRelease, 75}, {dynMakeup, 4.0f}, {dynDeEsser, 35},
                    {eqEnabled, 1}, {eqHpfHz, 120}, {eqMid1Gain, -2.0f}, {eqMid2Freq, 2400}, {eqMid2Gain, 3.5f}, {eqAirGain, 3.0f},
                    {dblEnabled, 1}, {dblVoices, 0}, {dblDetune, 14}, {dblMix, 26},
                    {dlyEnabled, 1}, {dlyTimeMs, 145}, {dlyFeedback, 18}, {dlyPingPong, 0}, {dlyMix, 20},
                    {revEnabled, 1}, {revSize, 42}, {revDecay, 1.4f}, {revPreDelay, 18}, {revMix, 16},
                    {lufsEnabled, 1}, {lufsPlatform, 1}, {lufsTarget, -13.0f}
                }
            },
            {
                "Krystaliczny lektor",
                {
                    {tuneEnabled, 0},
                    {toneEnabled, 1}, {toneMode, 0}, {toneDrive, 14}, {toneWarmth, 32}, {toneBody, 30}, {toneAir, 22},
                    {dynEnabled, 1}, {dynGateThresh, -48}, {dynThreshold, -20}, {dynRatio, 4.0f}, {dynAttack, 6}, {dynRelease, 130}, {dynMakeup, 3.0f}, {dynDeEsser, 40},
                    {eqEnabled, 1}, {eqHpfHz, 90}, {eqLowGain, 1.8f}, {eqMid1Freq, 360}, {eqMid1Gain, -2.0f}, {eqMid2Freq, 3200}, {eqMid2Gain, 1.8f}, {eqAirGain, 2.0f},
                    {dblEnabled, 0}, {dlyEnabled, 0}, {revEnabled, 0},
                    {lufsEnabled, 1}, {lufsPlatform, 10}, {lufsTarget, -16.0f}
                }
            },
            {
                "Szeroki chór / dubler",
                {
                    {tuneEnabled, 1}, {tuneMode, 2}, {tuneSpeed, 78}, {tuneDepth, 90}, {tuneMix, 100},
                    {toneEnabled, 1}, {toneMode, 1}, {toneDrive, 26}, {toneWarmth, 40}, {toneAir, 38},
                    {dynEnabled, 1}, {dynThreshold, -20}, {dynRatio, 3.8f}, {dynAttack, 9}, {dynRelease, 120}, {dynMakeup, 2.5f},
                    {eqEnabled, 1}, {eqHpfHz, 110}, {eqAirGain, 3.5f},
                    {dblEnabled, 1}, {dblVoices, 1}, {dblDetune, 19}, {dblDelay, 28}, {dblWidth, 100}, {dblHumanize, 55}, {dblMix, 62},
                    {dlyEnabled, 1}, {dlySync, 1}, {dlySyncDiv, 3}, {dlyFeedback, 30}, {dlyMix, 18},
                    {revEnabled, 1}, {revSize, 75}, {revDecay, 3.1f}, {revPreDelay, 32}, {revMix, 34},
                    {lufsEnabled, 1}, {lufsPlatform, 1}, {lufsTarget, -14.0f}
                }
            },
            {
                "Twarde strojenie klubowe",
                {
                    {tuneEnabled, 1}, {tuneMode, 3}, {tuneSpeed, 100}, {tuneDepth, 100}, {tuneExpression, 10}, {tuneTransition, 5}, {tuneMix, 100},
                    {toneEnabled, 1}, {toneMode, 2}, {toneDrive, 45}, {toneWarmth, 10}, {toneAir, 55},
                    {dynEnabled, 1}, {dynThreshold, -25}, {dynRatio, 7.0f}, {dynAttack, 2}, {dynRelease, 55}, {dynMakeup, 5.0f}, {dynDeEsser, 55},
                    {eqEnabled, 1}, {eqHpfHz, 130}, {eqMid1Gain, -3.5f}, {eqMid2Gain, 3.8f}, {eqAirGain, 5.0f},
                    {dblEnabled, 1}, {dblVoices, 0}, {dblMix, 28},
                    {dlyEnabled, 1}, {dlySync, 1}, {dlySyncDiv, 2}, {dlyFeedback, 45}, {dlyPingPong, 1}, {dlyDucking, 60}, {dlyMix, 28},
                    {revEnabled, 1}, {revSize, 70}, {revDecay, 2.8f}, {revPreDelay, 20}, {revDucking, 50}, {revMix, 28},
                    {lufsEnabled, 1}, {lufsPlatform, 14}, {lufsTarget, -9.5f}
                }
            }
        };
        return kPresets;
    }

    static void applyFactoryPreset(juce::AudioProcessorValueTreeState& apvts, int index) {
        const auto& presets = getFactoryPresets();
        if (index >= 0 && index < static_cast<int>(presets.size())) {
            for (const auto& [paramId, val] : presets[static_cast<size_t>(index)].values)
                setParam(apvts, paramId, val);
        } else {
            // Indexes 8..27 correspond directly to full-chain 20 musical style presets
            const int styleIdx = index - static_cast<int>(presets.size());
            if (styleIdx >= 0 && styleIdx < kNumStyles)
                applyFullStylePreset(apvts, styleIdx);
        }
    }

    static int getTotalGlobalPresets() {
        return static_cast<int>(getFactoryPresets().size()) + kNumStyles;
    }

    static juce::String getGlobalPresetName(int index) {
        const auto& presets = getFactoryPresets();
        if (index >= 0 && index < static_cast<int>(presets.size()))
            return params::pl(presets[static_cast<size_t>(index)].nameUtf8);
        const int s = index - static_cast<int>(presets.size());
        if (s >= 0 && s < kNumStyles)
            return params::pl("Styl: ") + params::pl(getStyleNamesUtf8()[static_cast<size_t>(s)]);
        return {};
    }

    static juce::File getPresetDirectory() {
        auto dir = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                       .getChildFile("Mateo Audio")
                       .getChildFile("Mateo Vocal Suite")
                       .getChildFile("Presets");
        if (!dir.exists()) dir.createDirectory();
        return dir;
    }

    static bool savePresetToFile(juce::AudioProcessorValueTreeState& apvts, const juce::File& file) {
        auto state = apvts.copyState();
        std::unique_ptr<juce::XmlElement> xml(state.createXml());
        return xml ? xml->writeTo(file) : false;
    }

    static bool loadPresetFromFile(juce::AudioProcessorValueTreeState& apvts, const juce::File& file) {
        std::unique_ptr<juce::XmlElement> xml(juce::XmlDocument::parse(file));
        if (!xml || !xml->hasTagName(apvts.state.getType())) return false;
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
        return true;
    }

private:
    static inline void setParam(juce::AudioProcessorValueTreeState& apvts, const char* id, float val) {
        if (auto* p = apvts.getParameter(id))
            p->setValueNotifyingHost(p->convertTo0to1(val));
    }
};

} // namespace mateo
