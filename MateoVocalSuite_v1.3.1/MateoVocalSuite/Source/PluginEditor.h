#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <map>
#include <memory>
#include <vector>
#include "PluginProcessor.h"

// Okno rysowane w ukladzie 2048 x 1365, takim samym jak grafiki projektowe.
class MateoVocalSuiteEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    static constexpr float kW = 2048.0f, kH = 1365.0f;

    explicit MateoVocalSuiteEditor(MateoVocalSuiteProcessor&);
    ~MateoVocalSuiteEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    void selectTab(int index);
    void refresh() { timerCallback(); }

private:
    using P = juce::Point<float>;
    using R = juce::Rectangle<float>;
    enum class Fmt { pct, hz, ms0, ms1, db0, db1, dbSigned, q, ct, sec, ratio, num1, dbtp, lu };
    enum class Kind { knob, slider, trim, toggle, radio, action };
    struct Ctl {
        Kind kind; int tab; R r; const char* id = nullptr;
        Fmt fmt = Fmt::pct; int value = 0;           // value: indeks opcji dla przyciskow
        float kr = 0;                                // promien galki
        juce::String label, sub;
        std::function<void()> click;
    };
    enum class W { regular, medium, bold };
    enum class Al { left, centre, right };

    struct SkinLook : juce::LookAndFeel_V4 {
        SkinLook();
        void drawCornerResizer(juce::Graphics&, int, int, bool, bool) override {}
        juce::Font getPopupMenuFont() override;
        void drawPopupMenuBackground(juce::Graphics&, int, int) override;
        juce::Typeface::Ptr regular;
    };

    void timerCallback() override;
    void buildControls();
    juce::Image img(const juce::String& name);
    void drawBackground(juce::Graphics&);
    void drawHeader(juce::Graphics&);
    void drawTabs(juce::Graphics&);
    void drawFooter(juce::Graphics&);
    void drawControl(juce::Graphics&, const Ctl&);
    void drawKnob(juce::Graphics&, const Ctl&);
    void drawTune(juce::Graphics&);
    void drawTone(juce::Graphics&);
    void drawDyn(juce::Graphics&);
    void drawEq(juce::Graphics&);
    void drawDoubler(juce::Graphics&);
    void drawDelay(juce::Graphics&);
    void drawReverb(juce::Graphics&);
    void drawLufs(juce::Graphics&);
    void drawLit(juce::Graphics&, R r, const char* sprite, float margin, float corner);
    void drawSprite(juce::Graphics&, const char* name, float cx, float cy, float alpha = 1.0f);
    void glowStroke(juce::Graphics&, const juce::Path&, float w, juce::Colour, float glow = 1.0f);
    float text(juce::Graphics&, const juce::String&, float x, float cy, float em, W, juce::Colour, Al = Al::centre, float maxW = 0);

    juce::RangedAudioParameter* par(const juce::String& id) const { return processor.getAPVTS().getParameter(id); }
    float val(const char* id) const;
    bool on(const char* id) const { return val(id) >= 0.5f; }
    int idx(const char* id) const { return juce::roundToInt(val(id)); }
    void setVal(const juce::String& id, float realValue);
    void toggle(const char* id);
    juce::String format(const Ctl&) const;

    P toSkin(const juce::MouseEvent& e) const { return e.position / scale(); }
    float scale() const { return (float) getWidth() / kW; }
    juce::Rectangle<int> toWin(R r) const { return (r * scale()).getSmallestIntegerContainer(); }
    const Ctl* hit(P) const;

    struct PresetBox { float x0, a, t, chev, b, x1, y, em; };
    static const PresetBox& presetBox(int tab);
    void showStyleMenu();
    void stepStyle(int delta);
    void applyStyle(int tab, int style);
    void showChoiceMenu(const char* id, const juce::StringArray&, R anchor);
    void showPresetMenu();
    void stepPreset(int delta);
    void showOptionsMenu();
    void beginTextEntry(const Ctl&);
    void clickKeyboard(P);
    int keyAt(P) const;
    uint16_t activeNotes() const;
    int eqNodeAt(P) const;
    std::array<P, 6> eqNodes() const;
    void dragEqNode(P);

    MateoVocalSuiteProcessor& processor;
    SkinLook look;
    std::array<juce::Typeface::Ptr, 3> faces;
    std::map<juce::String, juce::Image> images;
    juce::Image bgCache; int bgTab = -1;
    std::vector<Ctl> ctls;
    int tab = 0;
    const Ctl* active = nullptr; const Ctl* hover = nullptr;
    float dragStart = 0; P dragFrom; int eqDrag = -1;
    std::unique_ptr<juce::TextEditor> entry;
    std::shared_ptr<juce::FileChooser> chooser;
    juce::int64 lastHash = 0;
    int lufsMode = 0;

    float cents = 0, vu = -20, gr = 0, de = 0;
    float pk[4] {};
    std::array<float, 256> spec {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MateoVocalSuiteEditor)
};
