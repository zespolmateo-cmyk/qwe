#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <vector>
#include <cmath>

namespace mateo::params {

inline juce::String pl(const char* utf8) {
    return juce::String::fromUTF8(utf8);
}

inline juce::Font makeFont(float height, int styleFlags = juce::Font::plain) {
#if JUCE_MAJOR_VERSION >= 8
    juce::FontOptions opts(height);
    if ((styleFlags & juce::Font::bold) != 0)
        opts = opts.withStyle("Bold");
    else if ((styleFlags & juce::Font::italic) != 0)
        opts = opts.withStyle("Italic");
    return juce::Font(opts);
#else
    return juce::Font(height, styleFlags);
#endif
}

namespace ID {
    // Global
    inline constexpr const char* bypass          = "bypass";
    inline constexpr const char* hqMode          = "hq_mode";
    inline constexpr const char* inputGain       = "input_gain";
    inline constexpr const char* outputGain      = "output_gain";
    inline constexpr const char* abLoudnessMatch = "ab_loudness_match";

    // STROJENIE (0)
    inline constexpr const char* tuneEnabled          = "tune_enabled";
    inline constexpr const char* tuneKey              = "tune_key";
    inline constexpr const char* tuneScale            = "tune_scale";
    inline constexpr const char* tuneNoteLock         = "tune_note_lock";
    inline constexpr const char* tuneMode             = "tune_mode";
    inline constexpr const char* tunePitchPct         = "tune_pitch_pct";
    inline constexpr const char* tuneFormantPct       = "tune_formant_pct";
    inline constexpr const char* tunePreserveVibrato  = "tune_preserve_vibrato";
    inline constexpr const char* tuneSibilanceProtect = "tune_sibilance_protect";
    inline constexpr const char* tuneSpeed            = "tune_speed";
    inline constexpr const char* tuneDepth            = "tune_depth";
    inline constexpr const char* tuneExpression       = "tune_expression";
    inline constexpr const char* tuneTransition       = "tune_transition";
    inline constexpr const char* tuneMix              = "tune_mix";
    inline constexpr const char* noteLockPrefix       = "note_on_";

    // BARWA (1)
    inline constexpr const char* toneEnabled = "tone_enabled";
    inline constexpr const char* toneMode    = "tone_mode";
    inline constexpr const char* toneDrive   = "tone_drive";
    inline constexpr const char* toneWarmth  = "tone_warmth";
    inline constexpr const char* toneBody    = "tone_body";
    inline constexpr const char* toneAir     = "tone_air";
    inline constexpr const char* toneMix     = "tone_mix";

    // DYNAMIKA (2)
    inline constexpr const char* dynEnabled    = "dyn_enabled";
    inline constexpr const char* dynGateThresh = "dyn_gate_thresh";
    inline constexpr const char* dynThreshold  = "dyn_threshold";
    inline constexpr const char* dynRatio      = "dyn_ratio";
    inline constexpr const char* dynAttack     = "dyn_attack";
    inline constexpr const char* dynRelease    = "dyn_release";
    inline constexpr const char* dynMakeup     = "dyn_makeup";
    inline constexpr const char* dynDeEsser    = "dyn_deesser";
    inline constexpr const char* dynMix        = "dyn_mix";

    // KOREKTOR (3)
    inline constexpr const char* eqEnabled  = "eq_enabled";
    inline constexpr const char* eqHpfHz    = "eq_hpf_hz";
    inline constexpr const char* eqLowFreq  = "eq_low_freq";
    inline constexpr const char* eqLowGain  = "eq_low_gain";
    inline constexpr const char* eqMid1Freq = "eq_mid1_freq";
    inline constexpr const char* eqMid1Gain = "eq_mid1_gain";
    inline constexpr const char* eqMid1Q    = "eq_mid1_q";
    inline constexpr const char* eqMid2Freq = "eq_mid2_freq";
    inline constexpr const char* eqMid2Gain = "eq_mid2_gain";
    inline constexpr const char* eqMid2Q    = "eq_mid2_q";
    inline constexpr const char* eqAirFreq  = "eq_air_freq";
    inline constexpr const char* eqAirGain  = "eq_air_gain";
    inline constexpr const char* eqLpfHz    = "eq_lpf_hz";

    // DUBLER (4)
    inline constexpr const char* dblEnabled  = "dbl_enabled";
    inline constexpr const char* dblVoices   = "dbl_voices";
    inline constexpr const char* dblDetune   = "dbl_detune";
    inline constexpr const char* dblDelay    = "dbl_delay";
    inline constexpr const char* dblWidth    = "dbl_width";
    inline constexpr const char* dblHumanize = "dbl_humanize";
    inline constexpr const char* dblLowCut   = "dbl_lowcut";
    inline constexpr const char* dblMix      = "dbl_mix";

    // OPÓŹNIENIE (5)
    inline constexpr const char* dlyEnabled  = "dly_enabled";
    inline constexpr const char* dlyTimeMs   = "dly_time_ms";
    inline constexpr const char* dlySync     = "dly_sync";
    inline constexpr const char* dlySyncDiv  = "dly_sync_div";
    inline constexpr const char* dlyFeedback = "dly_feedback";
    inline constexpr const char* dlyPingPong = "dly_pingpong";
    inline constexpr const char* dlyLowCut   = "dly_lowcut";
    inline constexpr const char* dlyHighCut  = "dly_highcut";
    inline constexpr const char* dlyDucking  = "dly_ducking";
    inline constexpr const char* dlyMix      = "dly_mix";

    // POGŁOS (6)
    inline constexpr const char* revEnabled  = "rev_enabled";
    inline constexpr const char* revSize     = "rev_size";
    inline constexpr const char* revDecay    = "rev_decay";
    inline constexpr const char* revPreDelay = "rev_predelay";
    inline constexpr const char* revDamping  = "rev_damping";
    inline constexpr const char* revWidth    = "rev_width";
    inline constexpr const char* revLowCut   = "rev_lowcut";
    inline constexpr const char* revDucking  = "rev_ducking";
    inline constexpr const char* revMix      = "rev_mix";

    // LUFS / PLATFORMY (7)
    inline constexpr const char* lufsEnabled      = "lufs_enabled";
    inline constexpr const char* lufsPlatform     = "lufs_platform";
    inline constexpr const char* lufsAutoMode     = "lufs_auto_mode";
    inline constexpr const char* lufsTarget       = "lufs_target";
    inline constexpr const char* lufsCeilingTp    = "lufs_ceiling_tp";
    inline constexpr const char* lufsAutoStrength = "lufs_auto_strength";
    inline constexpr const char* lufsAutoSpeed    = "lufs_auto_speed";
    inline constexpr const char* lufsLraTarget    = "lufs_lra_target";
    inline constexpr const char* lufsLimiterTp    = "lufs_limiter_tp";
    inline constexpr const char* lufsAutoLearn    = "lufs_auto_learn";
} // namespace ID

inline juce::String noteLockParamId(int pitchClass) {
    return juce::String(ID::noteLockPrefix) + juce::String(((pitchClass % 12) + 12) % 12);
}

inline juce::StringArray getKeyChoices() {
    return { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
}

inline juce::StringArray getScaleChoices() {
    return {
        pl("Chromatyczna"), pl("Dur"), pl("Mol naturalny"),
        pl("Mol harmoniczny"), pl("Mol melodyczny"),
        pl("Pentatonika durowa"), pl("Pentatonika molowa"),
        pl("Dorycka"), pl("Miksolidyjska")
    };
}

inline juce::StringArray getTuneModeChoices() {
    return { pl("Przejrzysty"), pl("Naturalny"), pl("Nowoczesny"), pl("Twarde strojenie") };
}

inline juce::StringArray getToneModeChoices() {
    return { pl("Lampa"), pl("Taśma"), pl("Tranzystor") };
}

inline juce::StringArray getSyncDivChoices() {
    return { "1/16", "1/8", "1/8.", "1/4", "1/4.", "1/2" };
}

inline juce::StringArray getLufsAutoModeChoices() {
    return { pl("Ręczny"), pl("Skan stały"), pl("Auto na żywo"), pl("Normalizuj") };
}

inline juce::StringArray getPlatformChoices() {
    return {
        "YouTube", "Spotify", pl("Spotify Głośny"), "Spotify Cichy",
        "Apple Music", "Tidal", "Amazon", "Deezer",
        "SoundCloud", "TikTok", "Podcast", "EBU R128",
        "Podcast Mono", "ATSC A/85", pl("Radio / Klub"), "CD Master", pl("Własny")
    };
}

inline juce::String formatCentsPolish(int cents) {
    const int absC = std::abs(cents);
    const char* sign = (cents > 0) ? "+" : (cents < 0 ? "-" : "");
    juce::String unit = pl("centów");
    if (absC == 1) unit = "cent";
    else if (absC % 10 >= 2 && absC % 10 <= 4 && !(absC % 100 >= 12 && absC % 100 <= 14))
        unit = "centy";
    return juce::String(sign) + juce::String(absC) + " " + unit;
}

// Wlacznik, ktory zawsze ma stan 0 albo 1 (zwykly AudioParameterBool potrafi zapamietac wartosc posrednia)
class SwitchParameter : public juce::AudioParameterFloat {
public:
    SwitchParameter(const juce::ParameterID& pid, const juce::String& name, bool def)
        : AudioParameterFloat(pid, name, juce::NormalisableRange<float>(0.0f, 1.0f, 1.0f), def ? 1.0f : 0.0f,
                              juce::AudioParameterFloatAttributes()
                                  .withStringFromValueFunction([](float v, int) { return v >= 0.5f ? pl("Wł.") : pl("Wył."); })
                                  .withValueFromStringFunction([](const juce::String& s) { return s.trim().startsWithIgnoreCase(pl("Wł")) || s.getFloatValue() >= 0.5f ? 1.0f : 0.0f; })) {}
    bool isDiscrete() const override { return true; }
    bool isBoolean() const override { return true; }
    int getNumSteps() const override { return 2; }
};

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto linRange = [](float lo, float hi, float step = 0.5f) {
        return juce::NormalisableRange<float>(lo, hi, step);
    };
    auto logRange = [](float lo, float hi) {
        juce::NormalisableRange<float> r(lo, hi, 0.1f);
        r.setSkewForCentre(std::sqrt(lo * hi));
        return r;
    };

    // Global
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID{ID::bypass, 1}, pl("Obejście"), false));
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID{ID::hqMode, 1}, pl("Tryb HQ"), true));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::inputGain, 1}, pl("Wejście"), linRange(-18.0f, 18.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::outputGain, 1}, pl("Wyjście"), linRange(-18.0f, 18.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID{ID::abLoudnessMatch, 1}, pl("Kompensacja głośności A/B"), false));

    // STROJENIE
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID{ID::tuneEnabled, 1}, pl("Strojenie aktywne"), true));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ID::tuneKey, 1}, pl("Tonacja"), getKeyChoices(), 7));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ID::tuneScale, 1}, pl("Skala"), getScaleChoices(), 1));
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID{ID::tuneNoteLock, 1}, pl("Blokada nut"), false));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ID::tuneMode, 1}, pl("Tryb korekcji"), getTuneModeChoices(), 1));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::tunePitchPct, 1}, pl("Wysokość"), linRange(0.0f, 200.0f, 1.0f), 100.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::tuneFormantPct, 1}, pl("Formant"), linRange(0.0f, 100.0f, 1.0f), 50.0f));
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID{ID::tunePreserveVibrato, 1}, pl("Zachowaj wibrato"), true));
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID{ID::tuneSibilanceProtect, 1}, pl("Ochrona sybilantów"), true));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::tuneSpeed, 1}, pl("Szybkość"), linRange(0.0f, 100.0f, 1.0f), 65.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::tuneDepth, 1}, pl("Głębokość"), linRange(0.0f, 100.0f, 1.0f), 80.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::tuneExpression, 1}, pl("Ekspresja"), linRange(0.0f, 100.0f, 1.0f), 85.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::tuneTransition, 1}, pl("Przejście"), linRange(0.0f, 100.0f, 1.0f), 75.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::tuneMix, 1}, pl("Miks strojenia"), linRange(0.0f, 100.0f, 1.0f), 100.0f));

    const bool gMajorInit[12] = {true, false, true, false, true, false, true, true, false, true, false, true};
    for (int pc = 0; pc < 12; ++pc) {
        layout.add(std::make_unique<SwitchParameter>(
            juce::ParameterID{noteLockParamId(pc), 1}, pl("Nuta ") + getKeyChoices()[pc], gMajorInit[pc]));
    }

    // BARWA
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID{ID::toneEnabled, 1}, pl("Barwa aktywna"), true));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ID::toneMode, 1}, pl("Charakter barwy"), getToneModeChoices(), 0));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::toneDrive, 1}, pl("Nasycenie"), linRange(0.0f, 100.0f, 1.0f), 28.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::toneWarmth, 1}, pl("Ciepło"), linRange(0.0f, 100.0f, 1.0f), 35.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::toneBody, 1}, pl("Ciało"), linRange(0.0f, 100.0f, 1.0f), 22.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::toneAir, 1}, pl("Powietrze"), linRange(0.0f, 100.0f, 1.0f), 30.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::toneMix, 1}, pl("Miks barwy"), linRange(0.0f, 100.0f, 1.0f), 100.0f));

    // DYNAMIKA
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID{ID::dynEnabled, 1}, pl("Dynamika aktywna"), true));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::dynGateThresh, 1}, pl("Bramka"), linRange(-70.0f, -15.0f, 0.5f), -60.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::dynThreshold, 1}, pl("Próg"), linRange(-45.0f, 0.0f, 0.5f), -18.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::dynRatio, 1}, pl("Proporcja"), linRange(1.0f, 12.0f, 0.1f), 3.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::dynAttack, 1}, pl("Atak"), linRange(0.5f, 80.0f, 0.5f), 8.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::dynRelease, 1}, pl("Powrót"), linRange(20.0f, 600.0f, 1.0f), 110.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::dynMakeup, 1}, pl("Wzmocnienie"), linRange(-6.0f, 18.0f, 0.1f), 2.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::dynDeEsser, 1}, pl("De-esser"), linRange(0.0f, 100.0f, 1.0f), 30.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::dynMix, 1}, pl("Miks dynamiki"), linRange(0.0f, 100.0f, 1.0f), 100.0f));

    // KOREKTOR
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID{ID::eqEnabled, 1}, pl("Korektor aktywny"), true));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::eqHpfHz, 1}, pl("Filtr górnoprzep."), logRange(25.0f, 350.0f), 85.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::eqLowFreq, 1}, pl("Częst. dół"), logRange(60.0f, 400.0f), 160.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::eqLowGain, 1}, pl("Wzm. dół"), linRange(-12.0f, 12.0f, 0.1f), 0.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::eqMid1Freq, 1}, pl("Częst. środek 1"), logRange(180.0f, 1800.0f), 420.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::eqMid1Gain, 1}, pl("Wzm. środek 1"), linRange(-12.0f, 12.0f, 0.1f), -1.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::eqMid1Q, 1}, pl("Q środek 1"), linRange(0.3f, 8.0f, 0.05f), 1.4f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::eqMid2Freq, 1}, pl("Częst. środek 2"), logRange(1000.0f, 7500.0f), 2800.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::eqMid2Gain, 1}, pl("Wzm. środek 2"), linRange(-12.0f, 12.0f, 0.1f), 2.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::eqMid2Q, 1}, pl("Q środek 2"), linRange(0.3f, 8.0f, 0.05f), 1.1f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::eqAirFreq, 1}, pl("Częst. powietrze"), logRange(4000.0f, 16000.0f), 9500.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::eqAirGain, 1}, pl("Wzm. powietrze"), linRange(-12.0f, 12.0f, 0.1f), 2.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::eqLpfHz, 1}, pl("Filtr dolnoprzep."), logRange(4000.0f, 20000.0f), 18500.0f));

    // DUBLER
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID{ID::dblEnabled, 1}, pl("Dubler aktywny"), false));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ID::dblVoices, 1}, pl("Głosy"), juce::StringArray{ pl("2 głosy"), pl("4 głosy") }, 0));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::dblDetune, 1}, pl("Odstrojenie"), linRange(0.0f, 40.0f, 0.5f), 12.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::dblDelay, 1}, pl("Opóźnienie gł."), linRange(4.0f, 55.0f, 0.5f), 22.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::dblWidth, 1}, pl("Szerokość"), linRange(0.0f, 100.0f, 1.0f), 85.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::dblHumanize, 1}, pl("Humanizacja"), linRange(0.0f, 100.0f, 1.0f), 35.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::dblLowCut, 1}, pl("Filtr dołu"), logRange(60.0f, 600.0f), 180.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::dblMix, 1}, pl("Miks dublera"), linRange(0.0f, 100.0f, 1.0f), 32.0f));

    // OPÓŹNIENIE
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID{ID::dlyEnabled, 1}, pl("Opóźnienie aktywne"), false));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::dlyTimeMs, 1}, pl("Czas opóźnienia"), linRange(40.0f, 1500.0f, 1.0f), 375.0f));
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID{ID::dlySync, 1}, pl("Sync z tempem"), false));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ID::dlySyncDiv, 1}, pl("Podział rytmiczny"), getSyncDivChoices(), 2));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::dlyFeedback, 1}, pl("Sprzężenie"), linRange(0.0f, 92.0f, 1.0f), 34.0f));
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID{ID::dlyPingPong, 1}, pl("Ping-Pong"), true));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::dlyLowCut, 1}, pl("Filtr HPF"), logRange(60.0f, 800.0f), 220.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::dlyHighCut, 1}, pl("Filtr LPF"), logRange(1200.0f, 16000.0f), 5200.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::dlyDucking, 1}, pl("Ducking"), linRange(0.0f, 100.0f, 1.0f), 35.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::dlyMix, 1}, pl("Miks opóźnienia"), linRange(0.0f, 100.0f, 1.0f), 24.0f));

    // POGŁOS
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID{ID::revEnabled, 1}, pl("Pogłos aktywny"), true));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::revSize, 1}, pl("Rozmiar"), linRange(0.0f, 100.0f, 1.0f), 58.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::revDecay, 1}, pl("Czas wybrzmiewania"), linRange(0.3f, 8.0f, 0.05f), 2.1f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::revPreDelay, 1}, pl("Pre-delay"), linRange(0.0f, 140.0f, 1.0f), 24.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::revDamping, 1}, pl("Tłumienie"), linRange(0.0f, 100.0f, 1.0f), 42.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::revWidth, 1}, pl("Szerokość"), linRange(0.0f, 100.0f, 1.0f), 90.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::revLowCut, 1}, pl("Filtr dołu"), logRange(40.0f, 600.0f), 180.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::revDucking, 1}, pl("Ducking"), linRange(0.0f, 100.0f, 1.0f), 25.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::revMix, 1}, pl("Miks pogłosu"), linRange(0.0f, 100.0f, 1.0f), 22.0f));

    // LUFS / PLATFORMY
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID{ID::lufsEnabled, 1}, pl("LUFS aktywny"), true));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ID::lufsPlatform, 1}, pl("Platforma docelowa"), getPlatformChoices(), 1)); // Spotify
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ID::lufsAutoMode, 1}, pl("Tryb auto LUFS"), getLufsAutoModeChoices(), 2)); // Auto na żywo
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::lufsTarget, 1}, pl("Cel LUFS"), linRange(-30.0f, -6.0f, 0.1f), -14.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::lufsCeilingTp, 1}, pl("Sufit True Peak"), linRange(-6.0f, 0.0f, 0.1f), -1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::lufsAutoStrength, 1}, pl("Siła auto"), linRange(0.0f, 100.0f, 1.0f), 85.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::lufsAutoSpeed, 1}, pl("Szybkość auto"), linRange(0.0f, 100.0f, 1.0f), 40.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{ID::lufsLraTarget, 1}, pl("Zakres LRA"), linRange(2.0f, 20.0f, 0.5f), 8.0f));
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID{ID::lufsLimiterTp, 1}, pl("Limiter TP"), true));
    layout.add(std::make_unique<SwitchParameter>(juce::ParameterID{ID::lufsAutoLearn, 1}, pl("Auto-uczenie"), true));

    return layout;
}

} // namespace mateo::params
