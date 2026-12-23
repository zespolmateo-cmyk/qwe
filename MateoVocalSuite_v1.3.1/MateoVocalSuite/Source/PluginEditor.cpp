#include "PluginEditor.h"
#include "BinaryData.h"
#include <algorithm>
#include <cmath>

using namespace juce;
namespace ID = mateo::params::ID;
using mateo::params::pl;
using PresetManager = mateo::PresetManager;

namespace {
const Colour cWhite(0xFFECEAE4), cGrey(0xFF9A9994), cGold(0xFFE6B669), cGoldText(0xFFDFB673), cGoldHi(0xFFFFD98F), cInk(0xFF3B2A14);

struct TabInfo { const char* led; Point<float> pos; float x0, x1; };
const TabInfo kTabs[8] = {
    { ID::tuneEnabled, { 271, 226 },  66,  303 }, { ID::toneEnabled, { 511, 226 },  306, 543 },
    { ID::dynEnabled,  { 751, 226 },  546, 784 }, { ID::eqEnabled,   { 991, 226 },  786, 1022 },
    { ID::dblEnabled,  { 1231, 226 }, 1026, 1262 }, { ID::dlyEnabled, { 1470, 226 }, 1266, 1502 },
    { ID::revEnabled,  { 1711, 226 }, 1506, 1742 }, { ID::lufsEnabled, { 1950, 226 }, 1746, 1982 } };

// klawiatura: 24 biale klawisze od C3
constexpr float kbX = 652.0f, kbY = 806.0f, kbW = 31.0f, kbB = 935.0f, kbBlackB = 891.0f;
constexpr int kbStart = 48;
const int whitePc[7] = { 0, 2, 4, 5, 7, 9, 11 };
Rectangle<float> blackRect(int whiteIdx) {             // czarny klawisz nad granica za bialym whiteIdx
    static const float off[7] = { -3, 1, 0, -4, -1, 2, 0 };
    const float c = kbX + kbW * (float) (whiteIdx + 1) + off[whiteIdx % 7];
    return { c - 10.5f, kbY, 21.0f, kbBlackB - kbY };
}
bool hasBlack(int w) { const int d = w % 7; return d != 2 && d != 6 && w < 23; }

float eqX(float f)  { return 528.0f + 572.6f * std::log10(f / 100.0f); }
float eqF(float x)  { return 100.0f * std::pow(10.0f, (x - 528.0f) / 572.6f); }
float eqY(float db) { return 701.0f - 9.333f * jlimit(-12.0f, 12.0f, db); }
const Rectangle<float> eqRect(217, 589, 1614, 224);

float interp(float v, const std::vector<std::pair<float, float>>& t) {
    if (v <= t.front().first) return t.front().second;
    for (size_t i = 1; i < t.size(); ++i)
        if (v <= t[i].first)
            return jmap(v, t[i - 1].first, t[i].first, t[i - 1].second, t[i].second);
    return t.back().second;
}
Typeface::Ptr face(const char* d, int n) { return Typeface::createSystemTypefaceFor(d, (size_t) n); }
}

MateoVocalSuiteEditor::SkinLook::SkinLook() {
    regular = face(BinaryData::RobotoRegular_ttf, BinaryData::RobotoRegular_ttfSize);
    setColour(PopupMenu::backgroundColourId, Colour(0xFF1A1A1B));
    setColour(PopupMenu::textColourId, cWhite);
    setColour(PopupMenu::highlightedBackgroundColourId, Colour(0xFFD9A554));
    setColour(PopupMenu::highlightedTextColourId, Colour(0xFF20180C));
    setColour(TextEditor::backgroundColourId, Colour(0xFF101010));
    setColour(TextEditor::textColourId, cGoldText);
    setColour(TextEditor::outlineColourId, cGold);
    setColour(TextEditor::focusedOutlineColourId, cGold);
}
Font MateoVocalSuiteEditor::SkinLook::getPopupMenuFont() { return Font(FontOptions(regular).withPointHeight(14.0f)); }
void MateoVocalSuiteEditor::SkinLook::drawPopupMenuBackground(Graphics& g, int w, int h) {
    g.fillAll(Colour(0xFF1A1A1B)); g.setColour(Colour(0xFF5A4A30)); g.drawRect(0, 0, w, h);
}

MateoVocalSuiteEditor::MateoVocalSuiteEditor(MateoVocalSuiteProcessor& p) : AudioProcessorEditor(&p), processor(p) {
    faces = { look.regular, face(BinaryData::RobotoMedium_ttf, BinaryData::RobotoMedium_ttfSize),
              face(BinaryData::RobotoBold_ttf, BinaryData::RobotoBold_ttfSize) };
    setLookAndFeel(&look);
    setOpaque(true);
    spec.fill(-100.0f);
    buildControls();
    setResizable(true, true);
    setResizeLimits(840, 560, 2048, 1365);
    getConstrainer()->setFixedAspectRatio(kW / kH);
    setSize(1200, 800);
    startTimerHz(30);
}
MateoVocalSuiteEditor::~MateoVocalSuiteEditor() { stopTimer(); setLookAndFeel(nullptr); }

void MateoVocalSuiteEditor::resized() { entry.reset(); }
void MateoVocalSuiteEditor::selectTab(int i) { tab = jlimit(0, 7, i); active = hover = nullptr; entry.reset(); repaint(); }

float MateoVocalSuiteEditor::val(const char* id) const { return processor.getAPVTS().getRawParameterValue(id)->load(); }
void MateoVocalSuiteEditor::setVal(const String& id, float v) {
    if (auto* p = par(id)) { p->beginChangeGesture(); p->setValueNotifyingHost(p->convertTo0to1(v)); p->endChangeGesture(); }
}
void MateoVocalSuiteEditor::toggle(const char* id) { setVal(id, on(id) ? 0.0f : 1.0f); }

//==============================================================================
void MateoVocalSuiteEditor::buildControls() {
    auto knob = [this](int t, float x, float y, float r, const char* id, Fmt f) {
        Ctl c { Kind::knob, t, R(x, y, 0, 0).expanded(r * 1.45f), id, f }; c.kr = r; ctls.push_back(c);
    };
    auto tog = [this](int t, float x0, float y0, float x1, float y1, const char* id) {
        ctls.push_back({ Kind::toggle, t, R(x0, y0, x1 - x0, y1 - y0), id });
    };
    auto radio = [this](int t, float x, float y, float w, float h, const char* id, int v, const String& l) {
        Ctl c { Kind::radio, t, R(x, y, w, h), id, Fmt::pct, v }; c.label = l; ctls.push_back(c); return &ctls.back();
    };
    auto act = [this](int t, R r, std::function<void()> f) { Ctl c { Kind::action, t, r }; c.click = std::move(f); ctls.push_back(c); };

    const float dx[5] = { 278, 651, 1023, 1395, 1768 };
    // STROJENIE
    const char* tk[5] = { ID::tuneSpeed, ID::tuneDepth, ID::tuneExpression, ID::tuneTransition, ID::tuneMix };
    for (int i = 0; i < 5; ++i) knob(0, dx[i], 1193, 66, tk[i], Fmt::pct);
    act(0, { 276, 435, 277, 64 }, [this] { showChoiceMenu(ID::tuneKey, mateo::params::getKeyChoices(), { 276, 435, 277, 64 }); });
    act(0, { 276, 546, 277, 64 }, [this] { showChoiceMenu(ID::tuneScale, mateo::params::getScaleChoices(), { 276, 546, 277, 64 }); });
    tog(0, 470, 667, 552, 711, ID::tuneNoteLock);
    tog(0, 1863, 815, 1945, 859, ID::tunePreserveVibrato);
    tog(0, 1863, 902, 1945, 946, ID::tuneSibilanceProtect);
    const auto tm = mateo::params::getTuneModeChoices();
    for (int i = 0; i < 4; ++i) radio(0, i % 2 ? 337.0f : 103.0f, i < 2 ? 820.0f : 897.0f, 215, 57, ID::tuneMode, i, tm[i]);
    ctls.push_back({ Kind::slider, 0, R(1500, 564, 340, 56), ID::tunePitchPct });
    ctls.push_back({ Kind::slider, 0, R(1500, 707, 340, 56), ID::tuneFormantPct });
    // BARWA
    const char* bk[5] = { ID::toneDrive, ID::toneWarmth, ID::toneBody, ID::toneAir, ID::toneMix };
    for (int i = 0; i < 5; ++i) knob(1, dx[i], 1193, 66, bk[i], Fmt::pct);
    tog(1, 1833, 457, 1915, 500, ID::toneEnabled);
    const auto bm = mateo::params::getToneModeChoices();
    for (int i = 0; i < 3; ++i) radio(1, i == 0 ? 693.0f : i == 1 ? 922.0f : 1152.0f, 908, 203, 57, ID::toneMode, i, bm[i]);
    // DYNAMIKA
    const char* dk[8] = { ID::dynGateThresh, ID::dynThreshold, ID::dynRatio, ID::dynAttack, ID::dynRelease, ID::dynMakeup, ID::dynDeEsser, ID::dynMix };
    const Fmt df[8] = { Fmt::db0, Fmt::db1, Fmt::ratio, Fmt::ms1, Fmt::ms0, Fmt::db1, Fmt::pct, Fmt::pct };
    const float d4[4] = { 343.5f, 796.5f, 1250, 1704 };
    for (int i = 0; i < 8; ++i) knob(2, d4[i % 4], i < 4 ? 936.0f : 1172.0f, 51, dk[i], df[i]);
    tog(2, 1840, 450, 1922, 492, ID::dynEnabled);
    // KOREKTOR
    const char* ek[12] = { ID::eqLowGain, ID::eqMid1Gain, ID::eqMid1Q, ID::eqMid2Gain, ID::eqMid2Q, ID::eqAirGain,
                           ID::eqHpfHz, ID::eqLowFreq, ID::eqMid1Freq, ID::eqMid2Freq, ID::eqAirFreq, ID::eqLpfHz };
    for (int i = 0; i < 12; ++i)
        knob(3, (i < 6 ? 300.0f : 299.0f) + 290.0f * (float) (i % 6), i < 6 ? 989.0f : 1189.0f, 34, ek[i],
             i >= 6 ? Fmt::hz : (i == 2 || i == 4) ? Fmt::q : Fmt::dbSigned);
    tog(3, 1830, 440, 1912, 482, ID::eqEnabled);
    // DUBLER
    const char* uk[6] = { ID::dblDetune, ID::dblDelay, ID::dblWidth, ID::dblHumanize, ID::dblLowCut, ID::dblMix };
    const Fmt uf[6] = { Fmt::ct, Fmt::ms1, Fmt::pct, Fmt::pct, Fmt::hz, Fmt::pct };
    const float ux[6] = { 282, 581, 876, 1172, 1468, 1765 };
    for (int i = 0; i < 6; ++i) knob(4, ux[i], 1174, 53, uk[i], uf[i]);
    tog(4, 1582, 443, 1665, 489, ID::dblEnabled);
    radio(4, 815, 918, 194, 59, ID::dblVoices, 0, pl("2 głosy"));
    radio(4, 1038, 918, 194, 59, ID::dblVoices, 1, pl("4 głosy"));
    // OPOZNIENIE
    const char* yk[6] = { ID::dlyTimeMs, ID::dlyFeedback, ID::dlyLowCut, ID::dlyHighCut, ID::dlyDucking, ID::dlyMix };
    const Fmt yf[6] = { Fmt::ms0, Fmt::pct, Fmt::hz, Fmt::hz, Fmt::pct, Fmt::pct };
    const float yx[6] = { 278, 583, 884, 1157, 1458, 1768 };
    for (int i = 0; i < 6; ++i) knob(5, yx[i], 1193, 66, yk[i], yf[i]);
    tog(5, 1605, 446, 1685, 489, ID::dlyEnabled);
    tog(5, 611, 933, 690, 976, ID::dlySync);
    tog(5, 1185, 933, 1264, 976, ID::dlyPingPong);
    act(5, { 978, 925, 154, 58 }, [this] { showChoiceMenu(ID::dlySyncDiv, mateo::params::getSyncDivChoices(), { 978, 925, 154, 58 }); });
    // POGLOS
    const char* rk[8] = { ID::revSize, ID::revDecay, ID::revPreDelay, ID::revDamping, ID::revWidth, ID::revLowCut, ID::revDucking, ID::revMix };
    const Fmt rf[8] = { Fmt::pct, Fmt::sec, Fmt::ms0, Fmt::pct, Fmt::pct, Fmt::hz, Fmt::pct, Fmt::pct };
    const float r4[4] = { 392, 813, 1233.5f, 1655 };
    for (int i = 0; i < 8; ++i) knob(6, r4[i % 4], i < 4 ? 950.0f : 1180.0f, 51, rk[i], rf[i]);
    tog(6, 1828, 440, 1910, 482, ID::revEnabled);
    // LUFS
    const char* lk[5] = { ID::lufsTarget, ID::lufsCeilingTp, ID::lufsAutoStrength, ID::lufsAutoSpeed, ID::lufsLraTarget };
    const Fmt lf[5] = { Fmt::num1, Fmt::dbtp, Fmt::pct, Fmt::pct, Fmt::lu };
    for (int i = 0; i < 5; ++i) knob(7, dx[i], 1193, 66, lk[i], lf[i]);
    tog(7, 1853, 435, 1945, 483, ID::lufsEnabled);
    tog(7, 1026, 941, 1094, 979, ID::lufsLimiterTp);
    tog(7, 1279, 941, 1347, 979, ID::lufsAutoLearn);
    const float px[4] = { 104, 324, 545, 765 }, mx[4] = { 104, 325, 546, 768 };
    const auto& plats = PresetManager::getPlatformProfiles();
    for (int i = 0; i < 12; ++i) {
        auto* c = radio(7, px[i % 4], 623.0f + 92.0f * (float) (i / 4), 203, 76, ID::lufsPlatform, i, pl(plats[(size_t) i].shortLabelUtf8));
        c->sub = plats[(size_t) i].targetLabelUtf8;
        c->click = [this, i] { PresetManager::applyPlatformProfile(processor.getAPVTS(), i); };
    }
    const auto am = mateo::params::getLufsAutoModeChoices();
    for (int i = 0; i < 4; ++i) radio(7, mx[i], 934, 203, 52, ID::lufsAutoMode, i, am[i]);
    act(7, { 1577, 935, 114, 50 }, [this] { processor.getLufs().requestResetMeters(); });
    act(7, { 1711, 935, 233, 50 }, [this] { processor.getLufs().requestMatchNow(); });

    // naglowek
    act(-1, { 686, 52, 66, 74 }, [this] { stepPreset(-1); });
    act(-1, { 1154, 52, 66, 74 }, [this] { stepPreset(1); });
    act(-1, { 752, 52, 402, 74 }, [this] { showPresetMenu(); });
    act(-1, { 1268, 58, 58, 62 }, [this] { processor.getUndoManager().undo(); });
    act(-1, { 1328, 58, 60, 62 }, [this] { processor.getUndoManager().redo(); });
    act(-1, { 1437, 58, 51, 62 }, [this] { processor.selectSlotAB(false); });
    act(-1, { 1488, 58, 50, 62 }, [this] { processor.selectSlotAB(true); });
    act(-1, { 1541, 58, 80, 62 }, [this] { showOptionsMenu(); });
    act(-1, { 1668, 57, 124, 62 }, [this] { setVal(ID::hqMode, 0); });
    act(-1, { 1797, 57, 87, 62 }, [this] { setVal(ID::hqMode, 1); });
    act(-1, { 1908, 50, 74, 78 }, [this] { toggle(ID::bypass); });
    for (int i = 0; i < 8; ++i) {
        act(-1, R(kTabs[i].pos.x, kTabs[i].pos.y, 0, 0).expanded(24), [this, i] { toggle(kTabs[i].led); });
        act(-1, { kTabs[i].x0, 196, kTabs[i].x1 - kTabs[i].x0, 160 }, [this, i] { selectTab(i); });
    }
    // wybor stylu w modulach
    for (int t = 2; t < 8; ++t) {
        const auto& b = presetBox(t);
        act(t, R(b.x0, b.y - 32, b.a - b.x0, 64), [this] { stepStyle(-1); });
        act(t, R(b.b, b.y - 32, b.x1 - b.b, 64), [this] { stepStyle(1); });
        act(t, R(b.a, b.y - 32, b.b - b.a, 64), [this] { showStyleMenu(); });
    }
    ctls.push_back({ Kind::trim, -1, R(690, 1311, 86, 44), ID::inputGain });
    ctls.push_back({ Kind::trim, -1, R(1435, 1311, 86, 44), ID::outputGain });
    act(-1, { 548, 1314, 132, 38 }, [this] { lufsMode = (lufsMode + 1) % 3; });
    act(-1, { 1293, 1314, 130, 38 }, [this] { lufsMode = (lufsMode + 1) % 3; });
}

const MateoVocalSuiteEditor::PresetBox& MateoVocalSuiteEditor::presetBox(int t) {
    //                          x0    a     tekst strz. b     x1    y      em
    static const PresetBox b[8] = { {}, {},
        { 1167, 1222, 1241, 1419, 1458, 1515, 476.5f, 32.6f }, { 1197, 1253, 1273, 1420, 1462, 1518, 466.5f, 30.0f },
        { 1152, 1207, 1253, 1429, 1463, 1518, 477.5f, 32.0f }, { 1152, 1207, 1250, 1429, 1463, 1518, 477.5f, 31.0f },
        { 1247, 1296, 1310, 1453, 1487, 1536, 468.5f, 27.5f }, { 1244, 1290, 1295, 1452, 1480, 1528, 472.5f, 29.1f } };
    return b[t];
}

//==============================================================================
Image MateoVocalSuiteEditor::img(const String& name) {
    auto it = images.find(name);
    if (it != images.end()) return it->second;
    int n = 0; const char* d = BinaryData::getNamedResource(name.toRawUTF8(), n);
    return images[name] = d ? ImageFileFormat::loadFrom(d, (size_t) n) : Image();
}

float MateoVocalSuiteEditor::text(Graphics& g, const String& s, float x, float cy, float em, W w, Colour c, Al al, float maxW) {
    Font f(FontOptions(faces[(size_t) w]).withPointHeight(em));
    float tw = GlyphArrangement::getStringWidth(f, s);
    if (maxW > 0 && tw > maxW) { f = f.withPointHeight(em * maxW / tw); tw = maxW; }
    if (al == Al::centre) x -= tw * 0.5f; else if (al == Al::right) x -= tw;
    GlyphArrangement a; a.addLineOfText(f, s, x, cy + em * 0.3555f);
    g.setColour(c); a.draw(g); return x + tw;
}

void MateoVocalSuiteEditor::glowStroke(Graphics& g, const Path& p, float w, Colour c, float glow) {
    if (glow > 0) for (int i = 4; i >= 1; --i) {
        g.setColour(Colour(0xFFF0922A).withAlpha(0.055f * glow * (5 - (float) i) * 0.7f));
        g.strokePath(p, PathStrokeType(w + 5.0f * (float) i, PathStrokeType::curved, PathStrokeType::rounded));
    }
    g.setColour(c); g.strokePath(p, PathStrokeType(w, PathStrokeType::curved, PathStrokeType::rounded));
}

void MateoVocalSuiteEditor::drawSprite(Graphics& g, const char* name, float cx, float cy, float alpha) {
    const auto im = img(name); g.setOpacity(alpha);
    g.drawImage(im, R(cx, cy, 0, 0).withSizeKeepingCentre((float) im.getWidth(), (float) im.getHeight()));
    g.setOpacity(1.0f);
}

void MateoVocalSuiteEditor::drawLit(Graphics& g, R r, const char* sprite, float m, float corner) {
    const auto im = img(sprite); const int iw = im.getWidth(), ih = im.getHeight(), c = (int) (m + corner);
    r = r.expanded(m); g.setOpacity(1.0f);
    const float xs[4] = { r.getX(), r.getX() + (float) c, r.getRight() - (float) c, r.getRight() };
    const float ys[4] = { r.getY(), r.getY() + (float) c, r.getBottom() - (float) c, r.getBottom() };
    const int sx[4] = { 0, c, iw - c, iw }, sy[4] = { 0, c, ih - c, ih };
    // skladanie w pelnej rozdzielczosci, zeby nie bylo widac laczen po zmniejszeniu
    const String key = String(sprite) + "|" + r.toString();
    auto it = images.find(key);
    if (it == images.end()) {
        Image o(Image::ARGB, roundToInt(r.getWidth()), roundToInt(r.getHeight()), true);
        { Graphics q(o);
          for (int j = 0; j < 3; ++j) for (int i = 0; i < 3; ++i) {
              const int x0 = roundToInt(xs[i] - r.getX()), x1 = roundToInt(xs[i + 1] - r.getX());
              const int y0 = roundToInt(ys[j] - r.getY()), y1 = roundToInt(ys[j + 1] - r.getY());
              q.drawImage(im, x0, y0, x1 - x0, y1 - y0, sx[i], sy[j], sx[i + 1] - sx[i], sy[j + 1] - sy[j]);
          } }
        it = images.emplace(key, o).first;
    }
    g.drawImage(it->second, r);
}

//==============================================================================
void MateoVocalSuiteEditor::paint(Graphics& g) {
    g.setImageResamplingQuality(Graphics::highResamplingQuality);
    drawBackground(g);
    g.addTransform(AffineTransform::scale(scale()));
    drawHeader(g); drawTabs(g);
    switch (tab) {
        case 0: drawTune(g); break;    case 1: drawTone(g); break;
        case 2: drawDyn(g); break;     case 3: drawEq(g); break;
        case 4: drawDoubler(g); break; case 5: drawDelay(g); break;
        case 6: drawReverb(g); break;  default: drawLufs(g); break;
    }
    const auto clip = g.getClipBounds().toFloat();
    for (const auto& c : ctls)
        if (c.tab == tab && c.r.expanded(40).intersects(clip)) drawControl(g, c);
    if (tab >= 2) {
        const auto& b = presetBox(tab);
        text(g, "Styl: " + PresetManager::getStyleChoices()[processor.getModuleStyleIndex(tab)].upToFirstOccurrenceOf(" /", false, false), b.t, b.y, b.em, W::regular,
             cWhite, Al::left, b.chev - b.t - 10);
    }
    drawFooter(g);
}

void MateoVocalSuiteEditor::drawBackground(Graphics& g) {
    const float ps = g.getInternalContext().getPhysicalPixelScaleFactor();
    const int w = jlimit(1, 4096, roundToInt((float) getWidth() * ps)), h = jmax(1, roundToInt((float) getHeight() * ps));
    if (bgTab != tab || bgCache.getWidth() != w || bgCache.getHeight() != h) {
        // zmniejszanie z usrednianiem, zeby drobne linie nie falowaly
        int n = 0; const char* d = BinaryData::getNamedResource(("bg" + String(tab) + "_jpg").toRawUTF8(), n);
        Image s = ImageFileFormat::loadFrom(d, (size_t) n).convertedToFormat(Image::RGB);
        if (w >= s.getWidth()) bgCache = s.rescaled(w, h, Graphics::highResamplingQuality);
        else {
            const int sw = s.getWidth(), sh = s.getHeight();
            Image o(Image::RGB, w, h, false);
            Image::BitmapData a(s, Image::BitmapData::readOnly), b(o, Image::BitmapData::writeOnly);
            std::vector<float> tmp((size_t) (w * sh * 3), 0.0f);
            auto weights = [](int in, int out) {
                std::vector<std::vector<std::pair<int, float>>> r((size_t) out);
                const float k = (float) in / (float) out;
                for (int i = 0; i < out; ++i) {
                    const float x0 = (float) i * k, x1 = x0 + k;
                    for (int j = (int) x0; j < jmin(in, (int) std::ceil(x1)); ++j)
                        r[(size_t) i].push_back({ j, (jmin(x1, (float) j + 1) - jmax(x0, (float) j)) / k });
                }
                return r;
            };
            const auto wx = weights(sw, w), wy = weights(sh, h);
            for (int y = 0; y < sh; ++y) {
                const uint8* p = a.getLinePointer(y); float* t = tmp.data() + (size_t) (y * w * 3);
                for (int x = 0; x < w; ++x) for (auto& [j, q] : wx[(size_t) x]) for (int c = 0; c < 3; ++c)
                    t[x * 3 + c] += q * (float) p[j * a.pixelStride + c];
            }
            std::vector<float> row((size_t) (w * 3));
            for (int y = 0; y < h; ++y) {
                std::fill(row.begin(), row.end(), 0.0f);
                for (auto& [j, q] : wy[(size_t) y]) { const float* t = tmp.data() + (size_t) (j * w * 3); for (int i = 0; i < w * 3; ++i) row[(size_t) i] += q * t[i]; }
                uint8* p = b.getLinePointer(y);
                for (int x = 0; x < w; ++x) for (int c = 0; c < 3; ++c) p[x * b.pixelStride + c] = (uint8) jlimit(0, 255, roundToInt(row[(size_t) (x * 3 + c)]));
            }
            bgCache = o;
        }
        bgTab = tab;
    }
    g.drawImage(bgCache, getLocalBounds().toFloat());
}

void MateoVocalSuiteEditor::drawHeader(Graphics& g) {
    text(g, processor.getCurrentPresetName().isNotEmpty() ? processor.getCurrentPresetName() : processor.getProgramName(processor.getCurrentProgram()),
         953, 88.5f, 32.3f, W::regular, Colour(0xFFF2F1EE), Al::centre, 380);
    auto& um = processor.getUndoManager();
    const auto u = img("undo_png"); const float uw = (float) u.getWidth(), uh = (float) u.getHeight();
    g.setOpacity(um.canUndo() ? 1.0f : 0.5f); g.drawImageAt(u, 1276, 66);
    g.setOpacity(um.canRedo() ? 1.0f : 0.38f);
    g.drawImageTransformed(u, AffineTransform(-1, 0, 1331 + uw, 0, 1, 66)); ignoreUnused(uh);
    g.setOpacity(1.0f);
    const bool b = processor.isSlotBActive();
    text(g, "A", 1465, 89, 31, W::medium, b ? Colour(0xFF757472) : Colours::white);
    text(g, "B", 1510, 89, 31, b ? W::medium : W::regular, b ? Colours::white : Colour(0xFF757472));
    const bool hq = on(ID::hqMode);
    if (hq) drawLit(g, { 1797, 57, 85, 62 }, "lit_hq_png", 14, 14); else drawLit(g, { 1669, 57, 121, 62 }, "lit_hq_png", 14, 14);
    text(g, pl("NA ŻYWO"), 1729, 89, 22.4f, hq ? W::regular : W::medium, hq ? Colour(0xFF979692) : cInk);
    text(g, "HQ", 1839, 89, 29.4f, W::bold, hq ? cInk : Colour(0xFF979692));
    drawSprite(g, "power_png", 1945, 87.5f, on(ID::bypass) ? 0.28f : 1.0f);
}

void MateoVocalSuiteEditor::drawTabs(Graphics& g) {
    const auto s = img("act" + String(tab) + "_png");
    g.drawImage(s, R(kTabs[tab].x0 - 12, 183, (float) s.getWidth(), (float) s.getHeight()));
    for (const auto& t : kTabs) drawSprite(g, on(t.led) ? "led_on_png" : "led_off_png", t.pos.x, t.pos.y);
}

void MateoVocalSuiteEditor::drawFooter(Graphics& g) {
    const auto& l = processor.getLufs();
    const float lin = lufsMode == 0 ? l.getMainInIntegrated() : lufsMode == 1 ? l.getMainInShortTerm() : l.getMainInMomentary();
    const float lout = lufsMode == 0 ? l.getOutIntegrated() : lufsMode == 1 ? l.getOutShortTerm() : l.getOutMomentary();
    for (int s = 0; s < 2; ++s) {
        const float ox = s * 745.0f;
        for (int c = 0; c < 2; ++c) {
            const R tr(193 + ox, 1313.0f + 14.0f * (float) c, 222, 8);
            const float v = pk[s * 2 + c], db = mateo::dsp::linToDb(v);
            g.setColour(Colour(0xFF35281A)); g.fillRect(tr);
            const float x = interp(db, { { -60, 193 }, { -48, 202 }, { -24, 265 }, { -12, 322 }, { -6, 376 }, { 0, 415 } }) - 193;
            if (x > 0.5f) {
                Path p; p.addRectangle(tr.withWidth(x));
                for (int i = 3; i > 0; --i) { g.setColour(Colour(0xFFF0922A).withAlpha(0.05f)); g.fillRect(tr.withWidth(x).expanded((float) i * 3)); }
                g.setGradientFill(ColourGradient(Colour(0xFFD99A43), tr.getX(), 0, Colour(0xFFFFE3A6), tr.getX() + jmax(60.0f, x), 0, false)); g.fillPath(p);
            }
            g.setColour(v >= 0.99f ? Colour(0xFFFF3B3B) : Colour(0xFF561A20)); g.fillRect(R(423 + ox, tr.getY(), 8, 8));
        }
        const float m = jmax(pk[s * 2], pk[s * 2 + 1]);
        text(g, m < 0.0005f ? String("-inf dB") : String(mateo::dsp::linToDb(m), 1) + " dB", 449 + ox, 1332, 24.4f, W::regular, cGoldText.withMultipliedBrightness(.9f), Al::left, 98);
        const float lv = s ? lout : lin;
        text(g, (lv <= -68 ? String("-inf") : String(lv, 1)) + (lufsMode == 0 ? " LUFS" : lufsMode == 1 ? " LUFS S" : " LUFS M"),
             556 + ox, 1332, 24.4f, W::regular, cGoldText.withMultipliedBrightness(.9f), Al::left, 124);
        const float x0 = 695 + ox, x1 = 773 + ox, x = x0 + (x1 - x0) * par(s ? ID::outputGain : ID::inputGain)->getValue();
        g.setColour(Colour(0xFF4A4947)); g.fillRect(R(x0, 1331.7f, x1 - x0, 2.6f));
        g.setColour(Colour(0xFFC98D45)); g.fillRect(R(x0, 1331, x - x0, 4));
        drawSprite(g, "fthumb_png", x, 1332);
        for (const auto* q : { active, hover }) if (q && q->kind == Kind::trim && (q->id == ID::outputGain) == (s == 1)) {
            text(g, (val(q->id) > 0 ? "+" : "") + String(val(q->id), 1) + " dB", s ? 1605.0f : 734.0f, s ? 1332.0f : 1303.0f, 22, W::regular, cGoldText); break; }
    }
    text(g, pl("Mateo Audio • v") + String(JucePlugin_VersionString).replace(".0", "", false), 1977, 1332.5f, 26, W::regular, Colour(0xFF92918D), Al::right);
}

//==============================================================================
String MateoVocalSuiteEditor::format(const Ctl& c) const {
    const float v = val(c.id);
    auto n = [&](int d) { return String(std::abs(v) < 0.5f * std::pow(10.0f, (float) -d) ? 0.0f : v, d); };
    auto i = [&] { return String(roundToInt(v)); };
    switch (c.fmt) {
        case Fmt::hz: return i() + " Hz";        case Fmt::ms0: return i() + " ms";
        case Fmt::ms1: return n(1) + " ms";      case Fmt::db0: return i() + " dB";
        case Fmt::db1: return n(1) + " dB";      case Fmt::dbSigned: return (v >= 0.05f ? "+" : "") + n(1) + " dB";
        case Fmt::q: return n(2);                case Fmt::ct: return n(1) + " ct";
        case Fmt::sec: return n(2) + " s";       case Fmt::ratio: return n(1) + ":1";
        case Fmt::num1: return n(1);             case Fmt::dbtp: return n(1) + " dBTP";
        case Fmt::lu: return n(1) + " LU";       case Fmt::pct: default: return i() + "%";
    }
}

void MateoVocalSuiteEditor::drawKnob(Graphics& g, const Ctl& c) {
    const float cx = c.r.getCentreX(), cy = c.r.getCentreY(), k = c.kr / 66.0f;
    const float n = par(c.id)->getValue(), a0 = -2.356f, a = a0 + n * 4.712f;
    const float ar = c.tab == 3 ? 43.0f : 81.5f * k, aw = c.tab == 3 ? 5.5f : 7.6f * k;
    if (n > 0.004f) {
        Path p; p.addCentredArc(cx, cy, ar, ar, 0, a0, a, true);
        const float gk = c.tab == 3 ? 0.45f : 0.8f;
        for (int i = 4; i >= 1; --i) {
            g.setColour(Colour(0xFFF0922A).withAlpha(0.05f * gk * (5 - (float) i)));
            g.strokePath(p, PathStrokeType(aw + 6.0f * k * (float) i, PathStrokeType::curved, PathStrokeType::butt));
        }
        g.setGradientFill(ColourGradient(Colour(0xFFFFD591), cx, cy - ar, Colour(0xFFD9953F), cx, cy + ar * 0.75f, false));
        g.strokePath(p, PathStrokeType(aw, PathStrokeType::curved, PathStrokeType::butt));
    }
    float r1 = c.tab == 3 ? 13.0f : 36.0f * k, r2 = c.tab == 3 ? 29.0f : 58.0f * k;
    if (c.tab == 7 && std::abs(std::cos(a)) < 0.36f) { r1 = c.fmt == Fmt::dbtp ? 54.0f : 42.0f; r2 = 62.0f; }   // wskaznik nie zaslania liczby
    Path ptr; ptr.startNewSubPath(cx + r1 * std::sin(a), cy - r1 * std::cos(a)); ptr.lineTo(cx + r2 * std::sin(a), cy - r2 * std::cos(a));
    g.setColour(Colours::black.withAlpha(0.35f)); g.strokePath(ptr, PathStrokeType(5.6f * k + 2.5f));
    g.setColour(Colour(0xFFF0BA60)); g.strokePath(ptr, PathStrokeType(c.tab == 3 ? 4.0f : 5.6f * k));

    static const struct { float dy, em; uint32 col; W w; } st[8] = {
        { 41, 28.6f, 0xFFEFC987, W::regular }, { 41, 28.6f, 0xFFEFC987, W::regular }, { 81, 28.0f, 0xFFB5946A, W::regular }, { 65, 26.4f, 0xFFC1996A, W::regular },
        { 84, 28.6f, 0xFFD2AC75, W::regular }, { 71, 28.0f, 0xFFC9A470, W::regular }, { 77, 28.0f, 0xFFCBA87A, W::regular }, { 1, 28.2f, 0xFFF0C682, W::medium } };
    const auto& s = st[c.tab];
    const bool showsValue = c.tab != 0 || active == &c || hover == &c;   // w STROJENIU liczba tylko pod myszka, jak w projekcie
    if (showsValue && ! (entry && active == &c))
        text(g, format(c), cx, cy + s.dy, s.em, s.w, Colour(s.col), Al::centre, c.tab == 7 ? 102.0f : 0.0f);
}

void MateoVocalSuiteEditor::drawControl(Graphics& g, const Ctl& c) {
    if (c.kind == Kind::knob) return drawKnob(g, c);
    if (c.kind == Kind::toggle) {
        const auto im = img(on(c.id) ? "tog_on_png" : "tog_off_png");
        const float m = 16.0f * c.r.getWidth() / ((float) im.getWidth() - 32.0f);
        g.drawImage(im, c.r.expanded(m, 16.0f * c.r.getHeight() / ((float) im.getHeight() - 32.0f)));
    } else if (c.kind == Kind::radio) {
        const bool lit = idx(c.id) == c.value;
        if (lit) drawLit(g, c.r, "lit_png", 18, 14);
        const auto col = lit ? Colour(0xFF33230F) : (c.id == ID::lufsPlatform ? Colour(0xFFE2E1DD) : Colour(0xFFD9D7CF));
        const float cx = c.r.getCentreX(), cy = c.r.getCentreY();
        if (c.sub.isNotEmpty()) {
            text(g, c.label, cx, cy - 13.5f, 26.2f, W::regular, col, Al::centre, 184);
            text(g, c.sub, cx, cy + 16.5f, 24.3f, W::regular, lit ? col : Colour(0xFF92918D));
        } else text(g, c.label, cx, cy + 0.5f, c.tab == 0 ? 26.3f : c.tab == 1 ? 29.1f : c.tab == 4 ? 30.2f : 26.3f, W::regular, col, Al::centre, c.r.getWidth() - 14);
    } else if (c.kind == Kind::slider) {
        const float x = c.r.getX() + 3 + (c.r.getWidth() - 6) * par(c.id)->getValue(), y = c.r.getCentreY();
        Path p; p.startNewSubPath(c.r.getX() + 2, y); p.lineTo(x, y);
        if (x > c.r.getX() + 4) glowStroke(g, p, 6.5f, Colour(0xFFF6C474), 1.2f);
        drawSprite(g, "thumb_png", x, y + 0.5f);
        text(g, String(roundToInt(val(c.id))) + "%", 1945, y - 1, 30.5f, W::regular, cGoldText, Al::right);
    }
}

//==============================================================================
int MateoVocalSuiteEditor::keyAt(P p) const {
    if (p.x < kbX || p.x >= kbX + 24 * kbW || p.y < kbY || p.y > kbB) return -1;
    const int w = (int) ((p.x - kbX) / kbW);
    for (int i : { w - 1, w }) if (i >= 0 && hasBlack(i) && blackRect(i).contains(p)) return kbStart + (i / 7) * 12 + whitePc[i % 7] + 1;
    return kbStart + (w / 7) * 12 + whitePc[w % 7];
}
uint16_t MateoVocalSuiteEditor::activeNotes() const {
    if (! on(ID::tuneNoteLock)) return mateo::dsp::ScaleTable::getMaskForScale(idx(ID::tuneKey), idx(ID::tuneScale));
    uint16_t m = 0;
    for (int i = 0; i < 12; ++i) if (auto* p = par(mateo::params::noteLockParamId(i)); p && p->getValue() >= 0.5f) m |= (uint16_t) (1u << i);
    return m;
}
void MateoVocalSuiteEditor::clickKeyboard(P p) {
    const int k = keyAt(p); if (k < 0) return;
    if (! on(ID::tuneNoteLock)) {
        const auto m = activeNotes();
        for (int i = 0; i < 12; ++i) setVal(mateo::params::noteLockParamId(i), (m >> i) & 1 ? 1.0f : 0.0f);
        setVal(ID::tuneNoteLock, 1);
    }
    const auto id = mateo::params::noteLockParamId(k % 12);
    if (auto* q = par(id)) setVal(id, q->getValue() >= 0.5f ? 0.0f : 1.0f);
}

void MateoVocalSuiteEditor::drawTune(Graphics& g) {
    text(g, mateo::params::getKeyChoices()[idx(ID::tuneKey)], 298, 467, 33, W::regular, cWhite, Al::left);
    text(g, mateo::params::getScaleChoices()[idx(ID::tuneScale)], 298, 578.5f, 33, W::regular, cWhite, Al::left, 198);

    const auto& pt = processor.getPitchTune();
    const bool voiced = pt.isVoiced() && on(ID::tuneEnabled);
    const float a = jlimit(-50.0f, 50.0f, cents) * 1.22f * MathConstants<float>::pi / 180.0f;
    const P o(1024, 819);
    Path n; n.startNewSubPath(o.x + 226 * std::sin(a), o.y - 226 * std::cos(a)); n.lineTo(o.x + 327 * std::sin(a), o.y - 327 * std::cos(a));
    if (voiced) {
        for (int i = 6; i > 0; --i) { g.setColour(Colour(0xFFF0922A).withAlpha(0.035f)); g.strokePath(n, PathStrokeType(8 + 6.0f * (float) i)); }
        g.setColour(Colour(0xFFFFCF7C)); g.strokePath(n, PathStrokeType(8.5f));
        text(g, mateo::params::getKeyChoices()[((pt.getTargetMidi() % 12) + 12) % 12], 1024, 645, 73, W::bold, Colour(0xFFF6EDDF));
        text(g, mateo::params::formatCentsPolish(roundToInt(cents)), 1024, 708.5f, 37.6f, W::bold, Colour(0xFFEDE4D6));
    } else {
        g.setColour(Colour(0xFF8A6A3C)); g.strokePath(n, PathStrokeType(6));
        text(g, pl("–"), 1024, 645, 73, W::bold, Colour(0xFF8B857B));
    }
    // klawiatura
    const auto mask = activeNotes(); const bool lock = on(ID::tuneNoteLock);
    const int det = voiced ? pt.getTargetMidi() : -1;
    const auto lit = img("kb_lit_jpg");
    for (int w = 0; w < 24; ++w) {
        const int midi = kbStart + (w / 7) * 12 + whitePc[w % 7];
        RectangleList<float> shape(R(kbX + kbW * (float) w + 1, kbY, kbW - 2, kbB - kbY));
        for (int i : { w - 1, w }) if (i >= 0 && hasBlack(i)) shape.subtract(blackRect(i).expanded(1, 1));
        const R key(kbX + kbW * (float) w, kbY, kbW, kbB - kbY);
        if (midi == det) {
            Graphics::ScopedSaveState s(g); g.reduceClipRegion(shape.toPath());
            g.drawImage(lit, R(650, 803, (float) lit.getWidth(), (float) lit.getHeight()));
        } else if (! ((mask >> (midi % 12)) & 1) && lock) {
            g.setColour(Colours::black.withAlpha(0.45f)); g.fillRectList(shape);
        }
        if (midi == det) { g.setGradientFill(ColourGradient(Colour(0x66F0A23A), 0, kbB, Colour(0x00F0A23A), 0, kbB + 16, false)); g.fillRect(key.withTop(kbB).withHeight(16).expanded(3, 0)); }
    }
    for (int w = 0; w < 24; ++w) if (hasBlack(w)) {
        const int midi = kbStart + (w / 7) * 12 + whitePc[w % 7] + 1;
        if (midi == det) { g.setGradientFill(ColourGradient(Colour(0xD0B87628), 0, kbY, Colour(0xD0FFCF7C), 0, kbBlackB, false)); g.fillRoundedRectangle(blackRect(w).reduced(1.5f), 3); }
    }
    for (int i = 0; i < 3; ++i) text(g, "G" + String(3 + i), kbX + kbW * (4.5f + 7.0f * (float) i), 969, 29, W::regular, cGrey);
}

void MateoVocalSuiteEditor::drawTone(Graphics& g) {
    // wskaznik VU
    const float deg = interp(vu, { { -20, -60.6f }, { -10, -43.1f }, { -7, -30.1f }, { -5, -13.5f }, { -3, 6.3f }, { 0, 25.9f }, { 3, 59.6f } });
    const float len = interp(deg, { { -61, 206 }, { -43, 190 }, { -30, 178 }, { -13, 170 }, { 6, 170 }, { 26, 184 }, { 60, 190 } });
    text(g, "VU", 735.5f, 780, 38.5f, W::bold, Colour(0xFF3F2F1E));
    { Graphics::ScopedSaveState s(g); g.reduceClipRegion(Rectangle<int>(500, 620, 470, 222));
      const float a = degreesToRadians(deg); const P o(743, 846);
      for (int sh = 1; sh >= 0; --sh) {
          Path n; const float d = 5.0f * (float) sh;
          n.startNewSubPath(o.x + d, o.y + d); n.lineTo(o.x + d + len * std::sin(a), o.y + d - len * std::cos(a));
          g.setColour(sh ? Colour(0x38604018) : Colour(0xFF2A2018)); g.strokePath(n, PathStrokeType(sh ? 5.0f : 3.4f));
      } }
    // krzywa nasycenia
    const int mode = idx(ID::toneMode); const float drive = val(ID::toneDrive);
    const float lo = mateo::dsp::ToneModule::shapeTransfer(-1.0f, mode, drive), hi = jmax(lo + 0.05f, mateo::dsp::ToneModule::shapeTransfer(1.0f, mode, drive));
    Path w;
    for (int i = 0; i <= 120; ++i) {
        const float t = (float) i / 120.0f, y = jmap(mateo::dsp::ToneModule::shapeTransfer(-1 + 2 * t, mode, drive), lo, hi, -1.0f, 1.0f);
        const P q(1072 + 482 * t, 728 - 112 * y); i ? w.lineTo(q) : w.startNewSubPath(q);
    }
    glowStroke(g, w, 4.2f, Colour(0xFFEBC27C));
    text(g, mateo::params::getToneModeChoices()[jlimit(0, 2, mode)], 1539, 818, 29, W::regular, cGoldText, Al::right);
}

void MateoVocalSuiteEditor::drawDyn(Graphics& g) {
    auto bar = [&](float v, float y) {
        const float x = interp(v, { { -24, 399 }, { -18, 575 }, { -12, 755 }, { -9, 887 }, { -6, 1020 }, { -3, 1153 }, { 0, 1281 } });
        const R r(399, y - 8.5f, jmax(2.0f, x - 399), 17);
        for (int i = 4; i > 0; --i) { g.setColour(Colour(0xFFF0922A).withAlpha(0.035f)); g.fillRoundedRectangle(r.expanded((float) i * 3), 6); }
        g.setGradientFill(ColourGradient(Colour(0xFFC58A40), 399, 0, Colour(0xFFFFD98F), r.getRight(), 0, false)); g.fillRoundedRectangle(r, 3);
        text(g, String(std::abs(v) < 0.05f ? 0.0f : v, 1) + " dB", 1420, y - 0.5f, 31.8f, W::medium, cGoldText, Al::right);
    };
    bar(-std::abs(gr), 668); bar(-std::abs(de), 733);
    const R q(1511, 597, 392, 168);
    g.setColour(Colour(0xFF55534E)); g.drawLine(q.getX(), q.getBottom(), q.getRight(), q.getY(), 2.2f);
    const auto dp = processor.getCurrentDynamicsParams();
    Path c;
    for (int i = 0; i <= 80; ++i) {
        const float in = -48 + 0.6f * (float) i, out = jlimit(-48.0f, 0.0f, mateo::dsp::DynamicsModule::computeTransferOutputDb(in, dp));
        const P t(q.getX() + (in + 48) / 48 * q.getWidth(), q.getBottom() - (out + 48) / 48 * q.getHeight()); i ? c.lineTo(t) : c.startNewSubPath(t);
    }
    Path f(c); f.lineTo(q.getBottomRight()); f.lineTo(q.getBottomLeft()); f.closeSubPath();
    g.setGradientFill(ColourGradient(Colour(0x55C58A40), 0, q.getY() + 40, Colour(0x18C58A40), 0, q.getBottom(), false)); g.fillPath(f);
    glowStroke(g, c, 4, Colour(0xFFF6C878), 0.7f);
}

std::array<MateoVocalSuiteEditor::P, 6> MateoVocalSuiteEditor::eqNodes() const {
    const auto e = processor.getCurrentEqParams();
    auto at = [&](const char* f) { const float hz = val(f); return P(jlimit(217.0f, 1831.0f, eqX(hz)), eqY(processor.getEqModule().getMagnitudeDb(hz, e))); };
    return { at(ID::eqHpfHz), at(ID::eqLowFreq), at(ID::eqMid1Freq), at(ID::eqMid2Freq), at(ID::eqAirFreq), at(ID::eqLpfHz) };
}
int MateoVocalSuiteEditor::eqNodeAt(P p) const {
    const auto n = eqNodes(); int best = -1; float bd = 32;
    for (int i = 0; i < 6; ++i) if (const float d = p.getDistanceFrom(n[(size_t) i]); d < bd) { bd = d; best = i; }
    return best;
}
void MateoVocalSuiteEditor::dragEqNode(P p) {
    static const char* f[6] = { ID::eqHpfHz, ID::eqLowFreq, ID::eqMid1Freq, ID::eqMid2Freq, ID::eqAirFreq, ID::eqLpfHz };
    static const char* q[6] = { nullptr, ID::eqLowGain, ID::eqMid1Gain, ID::eqMid2Gain, ID::eqAirGain, nullptr };
    if (auto* a = par(f[eqDrag])) a->setValueNotifyingHost(a->convertTo0to1(eqF(p.x)));
    if (q[eqDrag]) if (auto* a = par(q[eqDrag])) a->setValueNotifyingHost(a->convertTo0to1(jlimit(-12.0f, 12.0f, (701 - p.y) / 9.333f)));
}

void MateoVocalSuiteEditor::drawEq(Graphics& g) {
    { Graphics::ScopedSaveState s(g); g.reduceClipRegion(eqRect.toNearestInt());
      const double sr = processor.getEqModule().getSampleRate();
      Path sp; const int N = 160;
      std::vector<float> ys((size_t) N + 1);
      for (int i = 0; i <= N; ++i) {
          const float fq = eqF(eqRect.getX() + eqRect.getWidth() * (float) i / (float) N), b = jlimit(1.0f, 254.0f, (float) (fq * 512.0 / sr));
          const int k = (int) b; const float db = spec[(size_t) k] + (b - (float) k) * (spec[(size_t) k + 1] - spec[(size_t) k]);
          ys[(size_t) i] = eqRect.getBottom() - jlimit(0.0f, 1.0f, (db + 80) / 76) * eqRect.getHeight() * 0.92f;
      }
      for (int r = 0; r < 2; ++r) { auto t = ys; for (size_t i = 1; i < (size_t) N; ++i) ys[i] = 0.25f * t[i - 1] + 0.5f * t[i] + 0.25f * t[i + 1]; }
      for (int i = 0; i <= N; ++i) { const P t(eqRect.getX() + eqRect.getWidth() * (float) i / (float) N, ys[(size_t) i]); i ? sp.lineTo(t) : sp.startNewSubPath(t); }
      Path sf(sp); sf.lineTo(eqRect.getRight(), eqRect.getBottom()); sf.lineTo(eqRect.getX(), eqRect.getBottom()); sf.closeSubPath();
      g.setGradientFill(ColourGradient(Colour(0x48A8A49A), 0, 680, Colour(0x28A8A49A), 0, 813, false)); g.fillPath(sf);
      g.setColour(Colour(0xFF69655D)); g.strokePath(sp, PathStrokeType(2.6f));

      const auto e = processor.getCurrentEqParams(); Path c;
      for (int i = 0; i <= 260; ++i) {
          const float x = eqRect.getX() + eqRect.getWidth() * (float) i / 260.0f, db = e.enabled ? processor.getEqModule().getMagnitudeDb(eqF(x), e) : 0.0f;
          const P t(x, 701 - 9.333f * jlimit(-14.0f, 14.0f, db)); i ? c.lineTo(t) : c.startNewSubPath(t);
      }
      Path f(c); f.lineTo(eqRect.getRight(), 701); f.lineTo(eqRect.getX(), 701); f.closeSubPath();
      g.setColour(Colour(0x40C58A40)); g.fillPath(f);
      glowStroke(g, c, 4.2f, Colour(0xFFF1BE69), 0.6f);
    }
    if (! on(ID::eqEnabled)) return;
    const auto n = eqNodes();
    for (int i = 0; i < 5; ++i) {
        const P p = n[(size_t) i]; const float r = i == eqDrag ? 19.0f : 16.0f;
        for (int k = 4; k > 0; --k) { g.setColour(Colour(0xFFF0922A).withAlpha(i ? 0.06f : 0.02f)); g.fillEllipse(R(p.x, p.y, 0, 0).expanded(r + 4.0f * (float) k)); }
        g.setColour(i ? Colour(0xFF6B5023) : Colour(0xFF1C1711)); g.fillEllipse(R(p.x, p.y, 0, 0).expanded(r));
        g.setColour(Colour(0xFFF1BE69)); g.drawEllipse(R(p.x, p.y, 0, 0).expanded(r), 2.8f);
        if (i) { g.setColour(Colour(0xFFFFDFA0)); g.fillEllipse(R(p.x, p.y, 0, 0).expanded(9.5f)); }
        else { text(g, "1", p.x, p.y, 25, W::regular, Colour(0xFFF1BE69)); if (p.y < 775) text(g, "HPF", p.x, p.y + 37, 21.4f, W::regular, cGoldText); }
    }
}

void MateoVocalSuiteEditor::drawDoubler(Graphics& g) {
    const float th = val(ID::dblWidth) * 0.01f * degreesToRadians(69.5f);
    auto at = [](float t) { return P(1024 + 429 * std::sin(t), 883 - 157 * std::cos(t)); };
    for (float s : { -1.0f, 1.0f }) {                       // przerywany luk od LEAD do glosow
        Path a; bool first = true;
        for (float t = 0.055f; t <= th; t += 0.01f) { const auto p = at(s * t); first ? a.startNewSubPath(p) : a.lineTo(p); first = false; }
        if (first) continue;
        Path d; const float da[2] = { 13, 8 }; PathStrokeType(3.6f).createDashedStroke(d, a, da, 2);
        g.setColour(Colour(0xFFC48F48)); g.fillPath(d);
    }
    std::vector<std::pair<float, float>> v { { -th, 1.0f }, { th, 1.0f } };
    if (idx(ID::dblVoices) == 1) { v.push_back({ -th * 0.55f, 0.72f }); v.push_back({ th * 0.55f, 0.72f }); }
    for (auto [t, k] : v) {
        const auto p = at(t); const R h = R(p.x, p.y, 0, 0).expanded(56 * k);
        g.setGradientFill(ColourGradient(Colour(0xA0E09A3C), p.x, p.y, Colour(0x80987238), p.x + 56 * k, p.y, true)); g.fillEllipse(h);
        g.setColour(Colour(0x70C8A060)); g.drawEllipse(h, 1.6f);
        g.setGradientFill(ColourGradient(Colour(0xC0FFB04A), p.x, p.y, Colour(0x00FFB04A), p.x + 34 * k, p.y, true)); g.fillEllipse(R(p.x, p.y, 0, 0).expanded(34 * k));
        g.setColour(Colour(0xFFFFD58A)); g.fillEllipse(R(p.x, p.y, 0, 0).expanded(16.5f * k));
    }
}

void MateoVocalSuiteEditor::drawDelay(Graphics& g) {
    text(g, mateo::params::getSyncDivChoices()[idx(ID::dlySyncDiv)], 997, 954.5f, 27.3f, W::regular, on(ID::dlySync) ? cWhite : Colour(0xFFD0CEC8), Al::left);
    const float ms = jlimit(40.0f, 1500.0f, processor.getDelay().getEffectiveDelayMs()), fb = jlimit(0.0f, 0.92f, val(ID::dlyFeedback) * 0.01f);
    const bool pp = on(ID::dlyPingPong); float amp = 1;
    for (int k = 1; k <= 37 && ms * (float) k <= 1505 && amp > 0.02f; ++k, amp *= fb) {
        const float x = 167 + ms * (float) k * 1.1427f, h = jmax(10.0f, 99 * std::pow(amp, 0.55f)), al = 0.45f + 0.55f * std::pow(amp, 0.4f);
        auto tap = [&](bool up) {
            const R r(x - 6, up ? 711 - h : 711, 12, h);
            for (int i = 4; i > 0; --i) { g.setColour(Colour(0xFFF0922A).withAlpha(0.055f * al)); g.fillRoundedRectangle(r.expanded((float) i * 4), 6 + (float) i * 3); }
            if (up && pp) { g.setGradientFill(ColourGradient(Colour(0xFFB87E38).withAlpha(0.7f * al), 0, 711, Colour(0x00B87E38), 0, 711 + h * 0.75f, false)); g.fillRect(R(x - 5.5f, 711, 11, h * 0.75f)); }
            g.setGradientFill(ColourGradient(Colour(0xFFFFD98F).withAlpha(al), 0, up ? r.getY() : r.getBottom(), Colour(0xFFF0B656).withAlpha(al), 0, 711, false)); g.fillRoundedRectangle(r, 5);
        };
        if (! pp || k % 2) tap(true);
        if (! pp || ! (k % 2)) tap(false);
    }
}

void MateoVocalSuiteEditor::drawReverb(Graphics& g) {
    const float pre = val(ID::revPreDelay), dec = val(ID::revDecay), x0 = 238 + 6.5f * pre, top = 594, bot = 783, R0 = 1884;
    const Colour gold(0xFFF3C06A);
    g.setGradientFill(ColourGradient(Colour(0xFFFFE0A2), 0, 560, Colour(0xFFD0953F), 0, 783, false));
    Path imp; imp.startNewSubPath(195, 783); imp.lineTo(197, 560); imp.lineTo(202, 560); imp.lineTo(204, 783); imp.closeSubPath(); g.fillPath(imp);
    text(g, "0", 221, 569, 26, W::regular, cGrey);
    const float lx0 = 214, lx1 = x0 - 5;
    if (lx1 - lx0 > 60) {
        g.setColour(Colour(0xFFD8D5CD)); g.fillRect(R(lx0, 718.5f, lx1 - lx0, 2)); g.fillRect(R(lx0 - 1, 711, 2, 17)); g.fillRect(R(lx1 - 1, 711, 2, 17));
        if (lx1 - lx0 > 146) text(g, "PRE-DELAY", (lx0 + lx1) / 2, 660, 26, W::regular, cGrey);
        text(g, String(roundToInt(pre)) + " ms", (lx0 + lx1) / 2, 693, 27.4f, W::regular, cGrey, Al::centre, lx1 - lx0);
    }
    Path e; e.startNewSubPath(164, bot); e.lineTo(x0 - 8, bot); e.quadraticTo(x0 + 2, bot, x0 + 4, bot - 26); e.lineTo(x0 + 15, top + 18); e.quadraticTo(x0 + 17, top, x0 + 28, top);
    const float sx = x0 + 28, span = R0 - sx;
    for (int i = 1; i <= 100; ++i) { const float t = (float) i / 100.0f; e.lineTo(sx + span * t, bot - (bot - top) * std::exp(-3.9f * t * 2.1f / dec) * (1 - 0.0f * t)); }
    { Path f; f.startNewSubPath(x0, bot); f.lineTo(x0 + 15, top + 18); f.quadraticTo(x0 + 17, top, x0 + 28, top);
      for (int i = 1; i <= 100; ++i) { const float t = (float) i / 100.0f; f.lineTo(sx + span * t, bot - (bot - top) * std::exp(-3.9f * t * 2.1f / dec)); }
      f.lineTo(R0, bot); f.closeSubPath();
      g.setGradientFill(ColourGradient(Colour(0x62C58A40), sx, 0, Colour(0x10C58A40), sx + 800, 0, false)); g.fillPath(f); }
    const float ref[8][2] = { { 14, 126 }, { 24, 30 }, { 42, 76 }, { 73, 39 }, { 90, 26 }, { 120, 7 }, { 155, 12 }, { 222, 6 } };
    for (auto& q : ref) { g.setColour(Colour(0xFFB08A50).withAlpha(0.6f)); g.fillRect(R(x0 + q[0] - 1.8f, bot - q[1], 3.6f, q[1])); }
    glowStroke(g, e, 4, gold, 0.8f);
    text(g, String(dec, 2) + " s", 1870, dec > 3.4f ? 575.0f : 756.0f, 27.6f, W::regular, cGoldText, Al::right);
}

void MateoVocalSuiteEditor::drawLufs(Graphics& g) {
    const auto& l = processor.getLufs();
    const float in = l.getInIntegrated() > -65 ? l.getInIntegrated() : l.getInShortTerm(), out = l.getOutIntegrated() > -65 ? l.getOutIntegrated() : l.getOutShortTerm();
    const float tgt = val(ID::lufsTarget);
    auto X = [](float v) { return interp(v, { { -36, 1187 }, { -24, 1322 }, { -18, 1416 }, { -14, 1483 }, { -9, 1578 }, { -6, 1643 }, { 0, 1744 } }); };
    auto bar = [&](float v, float y) {
        const R r(1188, y, X(v) - 1188, 43);
        if (r.getWidth() > 1) {
            for (int i = 4; i > 0; --i) { g.setColour(Colour(0xFFF0922A).withAlpha(0.035f)); g.fillRoundedRectangle(r.expanded((float) i * 3), 6); }
            g.setGradientFill(ColourGradient(Colour(0xFFCB924A), 1188, 0, Colour(0xFFFFDB94), r.getRight(), 0, false)); g.fillRoundedRectangle(r, 3);
        }
        text(g, v <= -68 ? String("-inf LUFS") : String(v, 1) + " LUFS", 1764, y + 21.5f, 30, W::medium, cGoldText, Al::left);
    };
    bar(in, 628.5f); bar(out, 704.5f);
    const float tx = X(tgt); Path ln, d; ln.startNewSubPath(tx, 610); ln.lineTo(tx, 766); const float da[2] = { 8, 5 };
    PathStrokeType(2.6f).createDashedStroke(d, ln, da, 2); g.setColour(Colour(0xFFF1BE69)); g.fillPath(d);
    for (int v : { -36, -24, -18, -9, -6, 0 }) if (std::abs(X((float) v) - tx) > 44) text(g, String(v), X((float) v), 787, 25, W::regular, Colour(0xFFA6A49E));
    text(g, tgt == std::round(tgt) ? String((int) tgt) : String(tgt, 1), tx, 787, 25, W::medium, cGold);
    auto pair = [&](float x, const char* a, const String& b) { const float e = text(g, a, x, 862.5f, 29.2f, W::regular, Colour(0xFFAAA89F), Al::left); text(g, b, e + 9, 862.5f, 29.4f, W::medium, Colour(0xFFF0C178), Al::left); };
    const float cor = l.getCorrectionDb();
    pair(1113, "CEL:", String(tgt, 1) + " LUFS"); pair(1376, "TP:", String(val(ID::lufsCeilingTp), 1) + " dBTP");
    pair(1609, "KOREKTA:", (cor >= 0.05f ? "+" : "") + String(std::abs(cor) < 0.05f ? 0.0f : cor, 1) + " dB");
}

//==============================================================================
const MateoVocalSuiteEditor::Ctl* MateoVocalSuiteEditor::hit(P p) const {
    for (const auto& c : ctls) {
        if (c.tab != -1 && c.tab != tab) continue;
        if (c.kind == Kind::knob ? p.getDistanceFrom(c.r.getCentre()) < c.kr * 1.35f : c.r.expanded(c.kind == Kind::toggle || c.kind == Kind::slider ? 8.0f : 0.0f).contains(p)) return &c;
    }
    return nullptr;
}

void MateoVocalSuiteEditor::mouseDown(const MouseEvent& e) {
    const P p = toSkin(e); entry.reset();
    if (tab == 0 && p.y >= kbY && p.y <= kbB && keyAt(p) >= 0) { processor.getUndoManager().beginNewTransaction(); clickKeyboard(p); repaint(); return; }
    if (tab == 3 && on(ID::eqEnabled) && eqRect.expanded(20).contains(p)) {
        eqDrag = eqNodeAt(p); if (eqDrag >= 0) processor.getUndoManager().beginNewTransaction(); return; }
    const auto* c = hit(p); if (! c) return;
    if (c->click == nullptr || c->kind == Kind::radio) processor.getUndoManager().beginNewTransaction();
    const bool drag = c->kind == Kind::knob || c->kind == Kind::slider || c->kind == Kind::trim;
    if (drag) {
        if (e.mods.isPopupMenu()) { active = c; beginTextEntry(*c); return; }
        active = c; dragFrom = p; par(c->id)->beginChangeGesture();
        if (c->kind == Kind::slider) { const float x = c->r.getX() + 3 + (c->r.getWidth() - 6) * par(c->id)->getValue();
            if (std::abs(p.x - x) > 24) par(c->id)->setValueNotifyingHost(jlimit(0.0f, 1.0f, (p.x - c->r.getX() - 3) / (c->r.getWidth() - 6))); }
        dragStart = par(c->id)->getValue();
    }
    else if (c->kind == Kind::toggle) toggle(c->id);
    else if (c->click) c->click();
    else if (c->kind == Kind::radio) setVal(c->id, (float) c->value);
    repaint();
}

void MateoVocalSuiteEditor::mouseDrag(const MouseEvent& e) {
    const P p = toSkin(e);
    if (eqDrag >= 0) { dragEqNode(p); repaint(); return; }
    if (! active || entry) return;
    const float fine = e.mods.isShiftDown() ? 0.15f : 1.0f;
    const float d = active->kind == Kind::knob ? ((dragFrom.y - p.y) + (p.x - dragFrom.x) * 0.5f) / 380.0f
                                               : (p.x - dragFrom.x) / (active->r.getWidth() - 6);
    auto* a = par(active->id); a->setValueNotifyingHost(a->convertTo0to1(a->convertFrom0to1(jlimit(0.0f, 1.0f, dragStart + d * fine)))); repaint();
}
void MateoVocalSuiteEditor::mouseUp(const MouseEvent&) {
    eqDrag = -1; if (active && ! entry) { par(active->id)->endChangeGesture(); active = nullptr; } repaint();
}
void MateoVocalSuiteEditor::mouseMove(const MouseEvent& e) {
    const auto* c = hit(toSkin(e)); if (c != hover) { hover = c; repaint(); }
    setMouseCursor(c || (tab == 0 && keyAt(toSkin(e)) >= 0) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}
void MateoVocalSuiteEditor::mouseExit(const MouseEvent&) { hover = nullptr; repaint(); }
void MateoVocalSuiteEditor::mouseDoubleClick(const MouseEvent& e) {
    const auto* c = hit(toSkin(e));
    if (c && (c->kind == Kind::knob || c->kind == Kind::slider || c->kind == Kind::trim)) { auto* a = par(c->id); a->setValueNotifyingHost(a->getDefaultValue()); dragStart = a->getDefaultValue(); dragFrom = toSkin(e); repaint(); }
}
void MateoVocalSuiteEditor::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& w) {
    const P p = toSkin(e); const float d = (std::abs(w.deltaY) > std::abs(w.deltaX) ? w.deltaY : w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
    if (tab == 3 && eqRect.contains(p)) { const int n = eqNodeAt(p); if (n == 2 || n == 3) { const char* q = n == 2 ? ID::eqMid1Q : ID::eqMid2Q; setVal(q, val(q) + d * 1.2f); repaint(); } return; }
    const auto* c = hit(p);
    if (c && (c->kind == Kind::knob || c->kind == Kind::slider || c->kind == Kind::trim)) {
        auto* a = par(c->id); const float step = a->getNumSteps() > 1 ? 1.0f / (float) (a->getNumSteps() - 1) : 0.01f;
        float inc = d * (e.mods.isShiftDown() ? 0.02f : 0.12f); if (std::abs(inc) < step) inc = inc < 0 ? -step : step;
        a->beginChangeGesture(); a->setValueNotifyingHost(jlimit(0.0f, 1.0f, a->getValue() + inc)); a->endChangeGesture(); repaint();
    }
}
void MateoVocalSuiteEditor::beginTextEntry(const Ctl& c) {
    entry = std::make_unique<TextEditor>(); addAndMakeVisible(*entry);
    const P m = c.r.getCentre(); entry->setBounds(toWin(R(m.x, m.y, 0, 0).withSizeKeepingCentre(120, 46)));
    entry->setFont(Font(FontOptions(faces[0]).withPointHeight(26 * scale()))); entry->setJustification(Justification::centred);
    entry->setText(String(val(c.id), 2).trimCharactersAtEnd("0").trimCharactersAtEnd(".")); entry->selectAll(); entry->grabKeyboardFocus();
    const String id(c.id); Component::SafePointer<MateoVocalSuiteEditor> self(this);
    auto close = [self] { MessageManager::callAsync([self] { if (self) { self->entry.reset(); self->active = nullptr; self->repaint(); } }); };
    entry->onReturnKey = [self, id, close] { if (self && self->entry) { self->setVal(id, self->entry->getText().replaceCharacter(',', '.').getFloatValue()); close(); } };
    entry->onEscapeKey = close; entry->onFocusLost = close;
}

//==============================================================================
void MateoVocalSuiteEditor::applyStyle(int t, int s) { processor.setModuleStyleIndex(t, s); repaint(); }
void MateoVocalSuiteEditor::stepStyle(int d) { const int n = PresetManager::kNumStyles; applyStyle(tab, (processor.getModuleStyleIndex(tab) + d + n) % n); }
void MateoVocalSuiteEditor::showStyleMenu() {
    PopupMenu m; const auto s = PresetManager::getStyleChoices(); const int t = tab;
    for (int i = 0; i < s.size(); ++i) m.addItem(i + 1, s[i], true, i == processor.getModuleStyleIndex(t));
    const auto& b = presetBox(t);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(toWin({ b.a, b.y - 30, b.b - b.a, 60 }))),
                    [self = Component::SafePointer(this), t](int r) { if (self && r > 0) self->applyStyle(t, r - 1); });
}
void MateoVocalSuiteEditor::showChoiceMenu(const char* id, const StringArray& s, R a) {
    PopupMenu m; for (int i = 0; i < s.size(); ++i) m.addItem(i + 1, s[i], true, i == idx(id));
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(toWin(a))),
                    [self = Component::SafePointer(this), id](int r) { if (self && r > 0) { self->setVal(id, (float) (r - 1)); self->repaint(); } });
}
void MateoVocalSuiteEditor::stepPreset(int d) { const int n = processor.getNumPrograms(); if (n > 0) { processor.setCurrentProgram((processor.getCurrentProgram() + d + n) % n); repaint(); } }
void MateoVocalSuiteEditor::showPresetMenu() {
    PopupMenu m; const int f = (int) PresetManager::getFactoryPresets().size();
    for (int i = 0; i < processor.getNumPrograms(); ++i) { if (i == f) m.addSeparator(); m.addItem(i + 1, processor.getProgramName(i), true, i == processor.getCurrentProgram()); }
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(toWin({ 752, 56, 402, 66 }))),
                    [self = Component::SafePointer(this)](int r) { if (self && r > 0) { self->processor.setCurrentProgram(r - 1); self->repaint(); } });
}
void MateoVocalSuiteEditor::showOptionsMenu() {
    PopupMenu m, s0, s1, plat, size; const auto st = PresetManager::getStyleChoices(); const auto& pf = PresetManager::getPlatformProfiles();
    for (int i = 0; i < st.size(); ++i) { s0.addItem(100 + i, st[i], true, i == processor.getModuleStyleIndex(0)); s1.addItem(200 + i, st[i], true, i == processor.getModuleStyleIndex(1)); }
    for (int i = 12; i < (int) pf.size(); ++i) plat.addItem(300 + i, pl(pf[(size_t) i].shortLabelUtf8) + "  (" + pl(pf[(size_t) i].targetLabelUtf8) + " LUFS)", true, idx(ID::lufsPlatform) == i);
    m.addItem(1, pl("Zapisz preset...")); m.addItem(2, pl("Wczytaj preset...")); m.addSeparator();
    m.addItem(3, processor.isSlotBActive() ? "Kopiuj B do A" : "Kopiuj A do B");
    m.addItem(5, pl("Wyrównaj głośność A/B"), true, on(ID::abLoudnessMatch)); m.addItem(4, pl("Ustawienia domyślne")); m.addSeparator();
    m.addSubMenu("Style: STROJENIE", s0); m.addSubMenu("Style: BARWA", s1); m.addSubMenu(pl("Więcej platform LUFS"), plat); m.addSeparator();
    const int ws[4] = { 960, 1200, 1500, 2048 }; for (int i = 0; i < 4; ++i) size.addItem(10 + i, String(ws[i]) + " x " + String(roundToInt((float) ws[i] * kH / kW)), true, getWidth() == ws[i]);
    m.addSubMenu("Rozmiar okna", size);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(toWin({ 1541, 58, 80, 62 }))),
        [self = Component::SafePointer(this)](int r) {
        if (! self || r <= 0) return; auto& p = self->processor;
        if (r == 1 || r == 2) {
            const bool save = r == 1;
            self->chooser = std::make_shared<FileChooser>(save ? "Zapisz preset" : "Wczytaj preset", save ? PresetManager::getPresetDirectory().getChildFile("MojPreset.xml") : PresetManager::getPresetDirectory(), "*.xml");
            self->chooser->launchAsync((save ? FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting : FileBrowserComponent::openMode) | FileBrowserComponent::canSelectFiles, [self, save](const FileChooser& fc) {
                auto f = fc.getResult(); if (! self || f == File()) return; auto& q = self->processor;
                if (save) { f = f.withFileExtension("xml"); if (PresetManager::savePresetToFile(q.getAPVTS(), f)) q.setCurrentPresetName(f.getFileNameWithoutExtension()); }
                else if (f.existsAsFile() && PresetManager::loadPresetFromFile(q.getAPVTS(), f)) q.setCurrentPresetName(f.getFileNameWithoutExtension());
                self->repaint(); });
        }
        else if (r == 3) p.copyCurrentToOtherAB();
        else if (r == 4) p.setCurrentProgram(0);
        else if (r == 5) self->toggle(ID::abLoudnessMatch);
        else if (r >= 10 && r < 14) { const int w[4] = { 960, 1200, 1500, 2048 }; self->setSize(w[r - 10], roundToInt((float) w[r - 10] * kH / kW)); }
        else if (r >= 300) PresetManager::applyPlatformProfile(p.getAPVTS(), r - 300);
        else if (r >= 200) self->applyStyle(1, r - 200);
        else if (r >= 100) self->applyStyle(0, r - 100);
        self->repaint();
    });
}

//==============================================================================
void MateoVocalSuiteEditor::timerCallback() {
    const auto& pt = processor.getPitchTune();
    cents += 0.28f * ((pt.isVoiced() ? jlimit(-50.0f, 50.0f, pt.getDetectedCents()) : 0.0f) - cents);
    vu += 0.25f * (jlimit(-20.0f, 3.0f, processor.getTone().getVuDb()) - vu);
    gr += 0.35f * (processor.getDynamics().getGainReductionDb() - gr);
    de += 0.35f * (processor.getDynamics().getDeEsserGrDb() - de);
    const float t[4] = { processor.getInPeakL(), processor.getInPeakR(), processor.getOutPeakL(), processor.getOutPeakR() };
    for (int i = 0; i < 4; ++i) pk[i] = t[i] > pk[i] ? t[i] : pk[i] * 0.86f;
    if (tab == 3) {
        std::array<float, 512> w {}; processor.getEqModule().copySpectrumWindow(w); std::array<float, 256> r {}; mateo::dsp::computeSpectrumDb512(w, r);
        for (size_t i = 0; i < 256; ++i) spec[i] += (r[i] > spec[i] ? 0.45f : 0.14f) * (r[i] - spec[i]);
    }
    // cale okno tylko gdy zmienilo sie ustawienie; poza tym same wskazniki
    int64 h = processor.getCurrentPresetName().hashCode64() + (processor.isSlotBActive() ? 7 : 0) + (processor.getUndoManager().canUndo() ? 11 : 0) + (processor.getUndoManager().canRedo() ? 13 : 0);
    for (auto* p : processor.getParameters()) h = h * 31 + (int64) (p->getValue() * 1.0e6f);
    if (h != lastHash) { lastHash = h; repaint(); return; }
    static const R disp[8] = { { 640, 425, 770, 570 }, { 475, 595, 540, 270 }, { 380, 640, 1060, 125 }, { 200, 575, 1650, 260 }, {}, { 130, 590, 1800, 240 }, {}, { 1040, 590, 900, 300 } };
    if (! disp[tab].isEmpty()) repaint(toWin(disp[tab]));
    repaint(toWin({ 46, 1295, 1955, 70 }));
}
