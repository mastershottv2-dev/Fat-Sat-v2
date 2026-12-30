// PluginEditor.cpp - REV 1.00 - panel natywny (JUCE) z assetow PNG
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <BinaryData.h>

namespace
{
    constexpr float kDesignW = 1008.0f;   // 44 px symetrii + 6 px zapasu po prawej
    constexpr float kDesignH = 380.0f;
    constexpr float kPanelH  = 162.0f;

    // geometria panelu (px projektu) — ta sama co w mockupie / assetach
    // --- geometria panelu (px projektu) ---
    // wszystkie galki tej samej wielkosci (60 px), wyswietlacz + lista + przyciski
    // przesuniete w lewo, zeby zrobic miejsce na wieksze galki po prawej.
    const juce::Rectangle<float> kInput  {  44.0f,  44.0f, 60.0f, 60.0f };   // srodek ( 74, 74)
    const juce::Rectangle<float> kMix    { 118.0f,  44.0f, 60.0f, 60.0f };   // srodek (148, 74)
    const juce::Rectangle<float> kDelay  { 690.0f,  44.0f, 60.0f, 60.0f };   // srodek (720, 74)
    const juce::Rectangle<float> kDecay  { 768.0f,  44.0f, 60.0f, 60.0f };   // srodek (798, 74)
    const juce::Rectangle<float> kLevel  { 846.0f,  44.0f, 60.0f, 60.0f };   // srodek (876, 74)
    // wyswietlacz + legenda: troche mniejsze i przesuniete w prawo
    constexpr float kDispSc = 0.94f;
    const juce::Rectangle<float> kScreen { 339.0f,  43.0f, 92.0f, 70.0f };
    const juce::Rectangle<float> kGlass  { 344.0f,  48.0f, 82.0f, 60.0f };
    const juce::Rectangle<float> kLegend { 448.0f,  40.0f,132.0f, 81.0f };
    const juce::Rectangle<float> kMark   { 186.0f,  51.0f,140.0f, 22.8f };  // logo REV1.00 + podpis
    const juce::Rectangle<float> kBand   { 292.0f, 133.0f,674.0f, 24.0f };
    const juce::Rectangle<float> kStrip  { 292.0f,  19.0f,674.0f,  4.0f };  // do konca pasa, nad opisami
    const juce::Rectangle<float> kPower  { 930.0f,  56.0f, 28.0f, 28.0f };  // srodek (944, 70)

    const juce::Rectangle<float> kPgmUp  { 588.0f,  53.0f, 26.0f, 20.0f };
    const juce::Rectangle<float> kPgmDn  { 588.0f,  81.0f, 26.0f, 20.0f };
    const juce::Rectangle<float> kStore  { 628.0f,  53.0f, 36.0f, 20.0f };
    const juce::Rectangle<float> kReset  { 628.0f,  81.0f, 36.0f, 20.0f };

    // wspolne linie podpisow: wartosci, podpisy, MIN/MAX — dla wszystkich galk
    // jedna linia wartosci dla wszystkich galk: 0/10, DRY/WET, MIN/MAX
    // — taka sama odleglosc od skali po lewej i po prawej
    constexpr float kValueY   = 103.0f;
    constexpr float kCaptionY = 121.0f;   // INPUT LEVEL, MIX BALANCE (nizej, nad pasem)
    constexpr float kKnobTop  = 28.0f;    // DELAY / DECAY / LEVEL nad galkami

    // dok (lista programow)
    const juce::Rectangle<float> kDockFactory{  26.0f, 176.0f,  96.0f, 30.0f };   // FACTORY - lista fabrycznych
    const juce::Rectangle<float> kDockUser  { 130.0f, 176.0f, 110.0f, 30.0f };   // USER    - lista uzytkownika
    const juce::Rectangle<float> kDockName  { 271.0f, 176.0f, 274.0f, 30.0f };
    const juce::Rectangle<float> kDockArrows{ 560.0f, 176.0f,  64.0f, 30.0f };
    const juce::Rectangle<float> kDockSave  { 656.0f, 176.0f, 110.0f, 30.0f };   // + SAVE PRESET (odsuniety od strzalek)

    const juce::Colour kInk      (0xffdfe3f2);
    const juce::Colour kInkDim   (0xff9aa1bd);
    const juce::Colour kBoxBg    (0xff14161d);
    const juce::Colour kBoxLine  (0xff3b4763);
    const juce::Colour kAccent   (0xff8b9bf6);
    const juce::Colour kBlue     (0xff2765fa);   // jeden niebieski: ramki, listwa, luki galk
    const juce::Colour kInkSoft  (0xffc3c9e0);   // podpisy galk — przygaszone

    juce::Image img (const char* data, int size)
    {
        return juce::ImageFileFormat::loadFrom (data, (size_t) size);
    }

    const char* paramIdFor (const juce::String& knob)
    {
        if (knob == "input") return "inputLevel";
        if (knob == "mix")   return "mixBalance";
        if (knob == "delay") return "delayParam";
        if (knob == "decay") return "decayParam";
        if (knob == "level") return "levelParam";
        return nullptr;
    }

    void drawRotated (juce::Graphics& g, const juce::Image& image,
                      juce::Rectangle<float> area, float angleRad)
    {
        g.saveState();
        g.addTransform (juce::AffineTransform::rotation (angleRad, area.getCentreX(), area.getCentreY()));
        g.drawImage (image, area);
        g.restoreState();
    }
}

//==============================================================================
void REV100AudioProcessorEditor::Look::load()
{
    ring60      = img (BinaryData::knob_ring_60_png,      BinaryData::knob_ring_60_pngSize);
    ring52      = img (BinaryData::knob_ring_52_png,      BinaryData::knob_ring_52_pngSize);
    cap46       = img (BinaryData::knob_cap_46_png,       BinaryData::knob_cap_46_pngSize);
    cap38       = img (BinaryData::knob_cap_38_png,       BinaryData::knob_cap_38_pngSize);
    ledOn       = img (BinaryData::led_on_png,            BinaryData::led_on_pngSize);
    ledOff      = img (BinaryData::led_off_png,           BinaryData::led_off_pngSize);
    btnUp       = img (BinaryData::btn_up_png,            BinaryData::btn_up_pngSize);
    btnUpDown   = img (BinaryData::btn_up_pressed_png,    BinaryData::btn_up_pressed_pngSize);
    btnDown     = img (BinaryData::btn_down_png,          BinaryData::btn_down_pngSize);
    btnDownDown = img (BinaryData::btn_down_pressed_png,  BinaryData::btn_down_pressed_pngSize);
    btnBlank    = img (BinaryData::btn_blank_png,         BinaryData::btn_blank_pngSize);
    btnBlankDown= img (BinaryData::btn_blank_pressed_png, BinaryData::btn_blank_pressed_pngSize);
    powerOn     = img (BinaryData::power_on_png,          BinaryData::power_on_pngSize);
    powerOff    = img (BinaryData::power_off_png,         BinaryData::power_off_pngSize);
    screenFrame = img (BinaryData::screen_frame_png,      BinaryData::screen_frame_pngSize);
    screenGlass = img (BinaryData::screen_glass_png,      BinaryData::screen_glass_pngSize);
    screenGlare = img (BinaryData::screen_glare_png,      BinaryData::screen_glare_pngSize);
    screenGlow  = img (BinaryData::screen_glow_png,       BinaryData::screen_glow_pngSize);
    legend      = img (BinaryData::legend_png,            BinaryData::legend_pngSize);
    band        = img (BinaryData::band_blue_png,         BinaryData::band_blue_pngSize);
    strip       = img (BinaryData::strip_line_png,        BinaryData::strip_line_pngSize);
    wordmark    = img (BinaryData::wordmark_png,          BinaryData::wordmark_pngSize);
    plate       = img (BinaryData::panel_plate_png,       BinaryData::panel_plate_pngSize);

    digit[0] = img (BinaryData::digit_0_png, BinaryData::digit_0_pngSize);
    digit[1] = img (BinaryData::digit_1_png, BinaryData::digit_1_pngSize);
    digit[2] = img (BinaryData::digit_2_png, BinaryData::digit_2_pngSize);
    digit[3] = img (BinaryData::digit_3_png, BinaryData::digit_3_pngSize);
    digit[4] = img (BinaryData::digit_4_png, BinaryData::digit_4_pngSize);
    digit[5] = img (BinaryData::digit_5_png, BinaryData::digit_5_pngSize);
    digit[6] = img (BinaryData::digit_6_png, BinaryData::digit_6_pngSize);
    digit[7] = img (BinaryData::digit_7_png, BinaryData::digit_7_pngSize);
    digit[8] = img (BinaryData::digit_8_png, BinaryData::digit_8_pngSize);
    digit[9] = img (BinaryData::digit_9_png, BinaryData::digit_9_pngSize);
    digitDash = img (BinaryData::digit_dash_png, BinaryData::digit_dash_pngSize);
    digitU    = img (BinaryData::digit_u_png,    BinaryData::digit_u_pngSize);
}

//==============================================================================
REV100AudioProcessorEditor::REV100AudioProcessorEditor (REV100AudioProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    look.load();
    layoutHits();

    addAndMakeVisible (list);
    list.setModel (this);
    list.setRowHeight (19);          // 4 programy w wierszu, 8 wierszy widocznych
    list.setColour (juce::ListBox::backgroundColourId, kBoxBg);
    list.setColour (juce::ListBox::outlineColourId,    kBoxLine);
    list.setOutlineThickness (0);          // ramke rysuje paintDock (wieksza, rowno od gory i dolu)
    selectCurrentRow();

    setResizable (true, true);
    setResizeLimits (700, 266, 1600, 608);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (kDesignW / kDesignH);

    setSize (1008, 380);
    startTimerHz (15);
}

void REV100AudioProcessorEditor::resized()
{
    const float s = scale();
    list.setBounds (juce::Rectangle<float> (26.0f, 218.0f, 956.0f, 152.0f)
                        .transformedBy (juce::AffineTransform::scale (s)).toNearestInt());
}

//==============================================================================
void REV100AudioProcessorEditor::layoutHits()
{
    hits.clear();
    auto add = [this] (juce::Rectangle<float> r, const juce::String& id) { hits.push_back ({ r, id }); };

    add (kInput,  "input");
    add (kMix,    "mix");
    add (kDelay,  "delay");
    add (kDecay,  "decay");
    add (kLevel,  "level");
    add (kScreen, "screen");
    add (kBand,   "band");
    add (kPgmUp,  "pgmUp");
    add (kPgmDn,  "pgmDown");
    add (kStore,  "store");
    add (kReset,  "reset");
    add (kPower,  "power");

    add (kDockFactory, "factory");
    add (kDockUser,    "user");
    add (kDockName,    "name");
    add (kDockSave,    "save");
    add (kDockArrows.withTrimmedRight (32.0f), "prev");
    add (kDockArrows.withTrimmedLeft (32.0f),  "next");
}

juce::String REV100AudioProcessorEditor::hitTestDesign (juce::Point<float> p) const
{
    for (auto it = hits.rbegin(); it != hits.rend(); ++it)
        if (it->area.expanded (2.0f).contains (p))
            return it->id;
    return {};
}

juce::Point<float> REV100AudioProcessorEditor::toDesign (juce::Point<int> p) const
{
    const float s = juce::jmax (0.0001f, scale());
    return { p.x / s, p.y / s };
}

float REV100AudioProcessorEditor::knobAngle (float value)
{
    return juce::degreesToRadians (-140.0f + juce::jlimit (0.0f, 1.0f, value) * 280.0f);
}

//==============================================================================
void REV100AudioProcessorEditor::drawText (juce::Graphics& g, const juce::String& text,
                                           juce::Rectangle<float> area, float size,
                                           juce::Colour colour, juce::Justification just,
                                           bool bold, float tracking)
{
    auto font = juce::Font (juce::FontOptions (size));
    font.setBold (bold);
    if (tracking != 0.0f)
        font = font.withExtraKerningFactor (tracking);
    g.setFont (font);
    g.setColour (colour);
    g.drawText (text, area, just, false);
}

void REV100AudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff07070a));
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);

    juce::Graphics::ScopedSaveState ss (g);
    g.addTransform (juce::AffineTransform::scale (scale()));

    paintPanel (g, true);
    paintDock (g);
}

void REV100AudioProcessorEditor::paintPanel (juce::Graphics& g, bool)
{
    g.drawImage (look.plate, juce::Rectangle<float> (0.0f, 0.0f, kDesignW, kPanelH));

    g.drawImage (look.strip, kStrip);

    // --- slowo znakowe
    g.drawImage (look.wordmark, kMark);

    // --- wyswietlacz
    const auto glowR = kScreen.withSizeKeepingCentre (170.0f * kDispSc, 146.0f * kDispSc);
    g.setOpacity (0.30f);
    g.drawImage (look.screenGlow, glowR);
    g.setOpacity (1.0f);

    g.drawImage (look.screenFrame, kScreen);
    g.drawImage (look.screenGlass, kGlass);

    const int number = proc.getCurrentPreset();
    // fabryczne 1..99 -> "01".."99"
    // presety uzytkownika -> "U" + numer: "U3", "U12", "U22" ...
    // (przy 3 znakach cyfry sa zmniejszone, zeby zmiescily sie w szkle 82 px)
    const juce::String digits = number > 99
                                  ? juce::String ("U") + juce::String (number - 99)
                                  : juce::String (number).paddedLeft ('0', 2);

    const int   count = digits.length();
    const float k     = count > 2 ? 0.72f : 1.0f;        // 3 znaki -> mniejsze cyfry
    const float digitW = 42.0f * kDispSc * k, digitH = 60.0f * kDispSc * k;   // sprite z marginesem poswiaty
    const float coreW = 30.0f * kDispSc * k, gap = 8.0f * kDispSc * k;
    const float totalW = count * coreW + (count - 1) * gap;
    const float x0 = kGlass.getCentreX() - totalW * 0.5f - 6.0f * kDispSc * k;
    const float y0 = kGlass.getY() + (kGlass.getHeight() - 48.0f * kDispSc * k) * 0.5f - 6.0f * kDispSc * k;

    for (int i = 0; i < count; ++i)                   // widmo (zgaszone 8)
    {
        g.setOpacity (0.28f);
        g.drawImage (look.digit[8], { x0 + i * (coreW + gap), y0, digitW, digitH });
    }
    g.setOpacity (1.0f);

    for (int i = 0; i < count; ++i)                   // wlasciwe znaki
    {
        const auto ch = digits[i];
        const auto& image = (ch >= '0' && ch <= '9') ? look.digit[ch - '0']
                          : (ch == 'U' ? look.digitU : look.digitDash);
        g.drawImage (image, { x0 + i * (coreW + gap), y0, digitW, digitH });
    }

    g.setOpacity (0.22f);
    g.drawImage (look.screenGlare, kGlass);
    g.setOpacity (1.0f);

    // --- legenda kategorii
    g.drawImage (look.legend, kLegend);

    // --- galki (wszystkie 60 px, kapsel 46 px)
    const float vIn = proc.getKnobValue ("inputLevel");
    const float vMix = proc.getKnobValue ("mixBalance");
    const float vDly = proc.getKnobValue ("delayParam");
    const float vDec = proc.getKnobValue ("decayParam");
    const float vLev = proc.getKnobValue ("levelParam");

    const juce::Colour kArcBlue (0xff2765fa);      // niebieski elementow aktywnych

    auto knob = [&g, this, &kArcBlue] (juce::Rectangle<float> r, float value)
    {
        g.drawImage (look.ring60, r);
        drawRotated (g, look.cap46, r.reduced (7.0f), knobAngle (value));

        // niebieski luk wartosci tuz przy kapslu (-140deg -> wartosc), NAD bitmapa galki
        const auto c = r.getCentre();
        const float radius = r.getWidth() * 0.5f - 6.0f;
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, radius, radius, 0.0f,
                           knobAngle (0.0f), knobAngle (value), true);
        g.setColour (kArcBlue);
        g.strokePath (arc, juce::PathStrokeType (3.0f,
                                                 juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
    };

    knob (kInput, vIn);
    knob (kMix,   vMix);
    knob (kDelay, vDly);
    knob (kDecay, vDec);
    knob (kLevel, vLev);

    // diody nad DELAY / DECAY / LEVEL
    const bool running = ! proc.isBypassed();
    for (auto r : { kDelay, kDecay, kLevel })
    {
        // dioda z boku opisu (po lewej stronie napisu), na linii kKnobTop
        const juce::Rectangle<float> led (r.getCentreX() - 32.0f, kKnobTop + 1.0f, 11.0f, 11.0f);
        g.drawImage (running ? look.ledOn : look.ledOff, led);
    }

    // --- napisy pod galkami (kazdy wycentrowany na srodku swojej galki)
    auto centred = [this, &g] (juce::String text, float cx, float y, float w, float size,
                               juce::Colour colour, bool bold = true, float tracking = 0.14f)
    {
        drawText (g, text, { cx - w * 0.5f, y, w, 12.0f }, size, colour,
                  juce::Justification::centred, bold, tracking);
    };

    centred ("0",     kInput.getCentreX() - 17.0f, kValueY, 28.0f, 7.8f, kInkDim, false, 0.0f);
    centred ("10",    kInput.getCentreX() + 17.0f, kValueY, 32.0f, 7.8f, kInkDim, false, 0.0f);
    centred (u8"INPUT LEVEL", kInput.getCentreX(), kCaptionY, 108.0f, 8.6f, kInkSoft, true, 0.08f);

    centred ("DRY",   kMix.getCentreX() - 16.0f, kValueY, 34.0f, 7.8f, kInkDim, false, 0.0f);
    centred ("WET",   kMix.getCentreX() + 18.0f, kValueY, 34.0f, 7.8f, kInkDim, false, 0.0f);
    centred (u8"MIX BALANCE", kMix.getCentreX(), kCaptionY, 108.0f, 8.6f, kInkSoft, true, 0.08f);

    // --- PEAK L / R: miernik z silnika (peakL/peakR, atak natychmiastowy, opadanie ~350 ms)
    //     rowno pomiedzy galkami INPUT LEVEL i MIX BALANCE (jak na oryginalnym panelu)
    {
        const float cx = (kInput.getCentreX() + kMix.getCentreX()) * 0.5f;
        centred ("PEAK", cx, 20.0f, 60.0f, 6.8f, kInkDim, true, 0.12f);

        const float lvlL = proc.peakL.load();
        const float lvlR = proc.peakR.load();
        constexpr float onThreshold = 0.006f;          // ~ -44 dBFS

        g.drawImage (lvlL > onThreshold ? look.ledOn : look.ledOff,
                     { cx - 20.0f, 31.0f, 9.0f, 9.0f });
        g.drawImage (lvlR > onThreshold ? look.ledOn : look.ledOff,
                     { cx, 31.0f, 9.0f, 9.0f });

        drawText (g, "L", { cx - 9.0f,  30.0f, 8.0f, 10.0f }, 6.4f, kInkDim, juce::Justification::centred);
        drawText (g, "R", { cx + 11.0f, 30.0f, 8.0f, 10.0f }, 6.4f, kInkDim, juce::Justification::centred);
    }

    // etykiety nad galkami po prawej + MIN/MAX pod nimi
    centred ("DELAY", kDelay.getCentreX(), kKnobTop,    70.0f, 8.8f, kInk, true, 0.10f);
    centred ("DECAY", kDecay.getCentreX(), kKnobTop,    70.0f, 8.8f, kInk, true, 0.10f);
    centred ("LEVEL", kLevel.getCentreX(), kKnobTop,    70.0f, 8.8f, kInk, true, 0.10f);
    for (auto r : { kDelay, kDecay, kLevel })
    {
        drawText (g, "MIN", { r.getX() - 2.0f,     kValueY, 36.0f, 11.0f }, 8.2f, kInkDim,
                  juce::Justification::centredLeft);
        drawText (g, "MAX", { r.getRight() - 34.0f, kValueY, 36.0f, 11.0f }, 8.2f, kInkDim,
                  juce::Justification::centredRight);
    }

    // --- przyciski + podpisy wycentrowane pod kolumnami
    const bool pd = (pressedId.isNotEmpty());
    g.drawImage (pd && pressedId == "pgmUp"   ? look.btnUpDown   : look.btnUp,   kPgmUp);
    g.drawImage (pd && pressedId == "pgmDown" ? look.btnDownDown : look.btnDown, kPgmDn);
    g.drawImage (pd && pressedId == "store"   ? look.btnBlankDown : look.btnBlank, kStore);
    g.drawImage (pd && pressedId == "reset"   ? look.btnBlankDown : look.btnBlank, kReset);

    drawText (g, "STORE", kStore, 7.6f, kInk, juce::Justification::centred, true, 0.10f);
    drawText (g, "RESET", kReset, 7.6f, kInk, juce::Justification::centred, true, 0.10f);

    // PROGRAM — dokladnie pod para strzalek, w JEDNEJ LINII z MIN/MAX
    // (ten sam prostokat i wyrownanie co MIN/MAX, +2 px bo mniejsza i poglebiona czcionka)
    drawText (g, "PROGRAM", { kPgmUp.getCentreX() - 30.0f, kValueY + 2.0f, 60.0f, 11.0f },
              7.6f, kInk, juce::Justification::centred, true, 0.08f);

    // --- POWER (wiekszy przycisk, podpis wycentrowany pod nim)
    const juce::Rectangle<float> kPowerLed (kPower.getCentreX() - 6.0f, kPower.getY() - 14.0f, 12.0f, 12.0f);
    g.drawImage (running ? look.ledOn : look.ledOff, kPowerLed);

    g.drawImage (proc.isBypassed() ? look.powerOff : look.powerOn, kPower);
    centred ("POWER",  kPower.getCentreX(), kPower.getBottom() + 3.0f, 62.0f, 8.0f, kInk, true, 0.12f);
    centred ("BYPASS", kPower.getCentreX(), kPower.getBottom() + 12.5f, 62.0f, 6.6f, kInkDim, false, 0.06f);

    // --- dolny pas
    g.drawImage (look.band, kBand);
    drawText (g, "INT", kBand.withTrimmedLeft (22.0f), 10.2f, juce::Colour (0xffeef1ff),
              juce::Justification::centredLeft, true, 0.12f);
    // trojkat rysowany wektorowo (zadnych znakow Unicode - patrz drawTriangle)
    drawTriangle (g, { 341.0f, 140.0f, 7.5f, 7.5f }, 0, juce::Colour (0xffeef1ff));   // INT ▲
    drawText (g, u8"PROGRAM SELECT", kBand, 10.2f, juce::Colour (0xffeef1ff),
              juce::Justification::centred, true, 0.22f);
    drawText (g, u8"BYPASS", kBand.withTrimmedRight (26.0f), 10.2f, juce::Colour (0xffeef1ff),
              juce::Justification::centredRight, true, 0.12f);
}

void REV100AudioProcessorEditor::paintDock (juce::Graphics& g)
{
    // tlo doku
    g.setColour (juce::Colour (0xff0b0c10));
    g.fillRoundedRectangle ({ 26.0f, 168.0f, 956.0f, 44.0f }, 6.0f);

    // AA: cienkie ramki i linie rysujemy jako sciezki (drawRect/fillRect sa bez antyaliasingu)
    auto aaStroke = [&g] (juce::Rectangle<float> r, float thickness)
    {
        juce::Path p;
        p.addRectangle (r);
        g.strokePath (p, juce::PathStrokeType (thickness,
                                               juce::PathStrokeType::curved,
                                               juce::PathStrokeType::butt));
    };
    auto aaFill = [&g] (juce::Rectangle<float> r)
    {
        juce::Path p;
        p.addRectangle (r);
        g.fillPath (p);
    };

    // ramka listy presetow — wieksza niz obszar wierszy, zeby odstep u gory = odstepowi u dolu
    // kolor jak wczesniej (przygaszony #3b4763), rysowana sciezka = z antyaliasingiem
    if (listMode != ListMode::none)
    {
        g.setColour (kBoxLine);
        aaStroke ({ 26.5f, 214.5f, 955.0f, 159.0f }, 1.0f);
    }

    auto box = [&g] (juce::Rectangle<float> r)
    {
        g.setColour (kBoxBg);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (kBoxLine);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
    };

    // LISTA 99 — niebieska ramka, delikatny gradient w pionie
    g.setGradientFill (juce::ColourGradient (
        listMode == ListMode::factory ? juce::Colour (0xff26356a) : juce::Colour (0xff1b2340),
        kDockFactory.getX(), kDockFactory.getY(),
        listMode == ListMode::factory ? juce::Colour (0xff141c33) : juce::Colour (0xff10141f),
        kDockFactory.getX(), kDockFactory.getBottom(), false));
    g.fillRoundedRectangle (kDockFactory, 5.0f);
    g.setColour (kBlue);
    g.drawRoundedRectangle (kDockFactory, 5.0f, 1.2f);
    drawText (g, u8"FACTORY", kDockFactory, 10.2f, kInk, juce::Justification::centred, true, 0.12f);
    if (listMode == ListMode::factory)
    {
        g.setColour (kAccent.withAlpha (0.35f));
        g.drawRoundedRectangle (kDockFactory.reduced (1.0f), 5.0f, 1.0f);
    }

    // USER — zielona ramka (jak dawniej SAVE PRESET): lista presetow uzytkownika
    g.setGradientFill (juce::ColourGradient (
        juce::Colour (0xff22304a), kDockUser.getX(), kDockUser.getY(),
        juce::Colour (0xff121823), kDockUser.getX(), kDockUser.getBottom(), false));
    g.fillRoundedRectangle (kDockUser, 5.0f);
    g.setColour (juce::Colour (0xff6ab66e));
    g.drawRoundedRectangle (kDockUser, 5.0f, 1.2f);
    drawText (g, u8"USER", kDockUser, 10.2f, juce::Colour (0xffedf2ee),
              juce::Justification::centred, true, 0.10f);
    if (listMode == ListMode::user)           // podswietlenie aktywnego widoku
    {
        g.setColour (juce::Colour (0xff9fe0a4).withAlpha (0.35f));
        g.drawRoundedRectangle (kDockUser.reduced (1.0f), 5.0f, 1.0f);
    }

    box (kDockName);
    drawText (g, REV100AudioProcessor::presetLabel (proc.getCurrentPreset()),
              kDockName.withTrimmedLeft (14.0f), 13.5f, kInk, juce::Justification::centredLeft, true, 0.14f);
    drawText (g, currentPresetName(), kDockName.withTrimmedLeft (52.0f).withTrimmedRight (10.0f),
              12.5f, juce::Colour (0xffc9cfee), juce::Justification::centredLeft, false, 0.12f);

    box (kDockArrows);
    g.setColour (kBoxLine);
    aaFill ({ kDockArrows.getX() + 31.0f, kDockArrows.getY() + 8.0f, 1.0f, kDockArrows.getHeight() - 16.0f });
    // trojkaty wielkosci dawnych glyphow (~9 px), wysrodkowane w polowkach przycisku
    const float arrCy = kDockArrows.getCentreY();
    drawTriangle (g, { kDockArrows.getX() + 15.5f - 4.5f, arrCy - 4.5f, 9.0f, 9.0f }, 2, kInk);
    drawTriangle (g, { kDockArrows.getX() + 47.5f - 4.5f, arrCy - 4.5f, 9.0f, 9.0f }, 3, kInk);

    // + SAVE PRESET — zapisuje ustawienia galk jako preset UZYTKOWNIKA (niebieski)
    g.setGradientFill (juce::ColourGradient (
        juce::Colour (0xff1d3557), kDockSave.getX(), kDockSave.getY(),
        juce::Colour (0xff101a2b), kDockSave.getX(), kDockSave.getBottom(), false));
    g.fillRoundedRectangle (kDockSave, 5.0f);
    g.setColour (kBlue);
    g.drawRoundedRectangle (kDockSave, 5.0f, 1.2f);
    drawText (g, u8"+ SAVE PRESET", kDockSave, 10.2f, kInk, juce::Justification::centred, true, 0.10f);
}

//==============================================================================
juce::String REV100AudioProcessorEditor::presetName (int number) const
{
    return proc.getPresetDisplayName (number);      // fabryczna nazwa / userName / preset uzytkownika
}

juce::String REV100AudioProcessorEditor::currentPresetName() const
{
    return presetName (proc.getCurrentPreset());
}

void REV100AudioProcessorEditor::setPreset (int number)
{
    const int total = proc.getTotalPresets();
    while (number > total) number -= total;
    while (number < 1)     number += total;

    proc.setCurrentPreset (number);
    list.updateContent();
    selectCurrentRow();
    list.repaint();
    repaint();
}

// zaznacza wiersz biezacego presetu w aktywnym widoku (jesli widok go zawiera)
void REV100AudioProcessorEditor::selectCurrentRow()
{
    const int cur = proc.getCurrentPreset();

    if (listMode == ListMode::factory && cur <= 99)
        list.selectRow ((cur - 1) / kListColumns);
    else if (listMode == ListMode::user && cur > 99)
        list.selectRow ((cur - 100) / kListColumns);
    else
        list.deselectAllRows();
}

// przelaczanie widoku listy: FACTORY (1..99) / USER (U1..U99) / brak
void REV100AudioProcessorEditor::setListMode (ListMode mode)
{
    listMode = mode;
    list.updateContent();
    selectCurrentRow();
    list.setVisible (mode != ListMode::none);
    layoutHits();
    resized();
    list.repaint();
    repaint();
}

// STORE oraz + SAVE PRESET: zapisuje ustawienia galk jako preset UZYTKOWNIKA.
// Presety fabryczne pozostaja nietkniete - zapis zawsze trafia do slotu U..
void REV100AudioProcessorEditor::saveUserPresetFromKnobs()
{
    const int before = proc.getNumUserPresets();
    const int number = proc.saveUserPreset();

    if (number == 0)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon,
            juce::String::fromUTF8 (u8"Limit presetów"),
            juce::String::fromUTF8 (u8"Można dodać maksymalnie 99 presetów użytkownika (U1-U99)."));
        return;
    }

    if (listMode == ListMode::none)      // pokaz nowy preset na liscie uzytkownika
        setListMode (ListMode::user);

    list.updateContent();
    selectCurrentRow();
    list.repaint();
    repaint();

    // nowy slot dostaje domyslna nazwe od presetu fabrycznego, na ktorym powstal -
    // od razu otwieramy okno, zeby ja przyjac (Enter) albo dopisac / zmienic
    if (proc.getNumUserPresets() > before)
        savePresetDialog();
}

void REV100AudioProcessorEditor::step (int delta)
{
    setPreset (proc.getCurrentPreset() + delta);
}

//==============================================================================
void REV100AudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto p = toDesign (e.getPosition());
    const auto id = hitTestDesign (p);
    pressedId = id;
    dragId = id;

    if (id == "pgmUp")        step (1);
    else if (id == "pgmDown") step (-1);
    else if (id == "prev")    step (-1);
    else if (id == "next")    step (1);
    else if (id == "power")
    {
        proc.setBypassed (! proc.isBypassed());
        repaint();
    }
    else if (id == "store")
    {
        saveUserPresetFromKnobs();          // STORE robi to samo co + SAVE PRESET
    }
    else if (id == "reset")
    {
        proc.resetPreset (proc.getCurrentPreset());   // wartosci zapisane w presecie
        list.updateContent();
        list.repaint();
        repaint();
    }
    else if (id == "save")
    {
        saveUserPresetFromKnobs();          // + SAVE PRESET (nowa pozycja w doku)
    }
    else if (id == "factory")
    {
        setListMode (listMode == ListMode::factory ? ListMode::none : ListMode::factory);
    }
    else if (id == "user")
    {
        setListMode (listMode == ListMode::user ? ListMode::none : ListMode::user);
    }
    else if (id == "name")
    {
        savePresetDialog();                 // zmiana nazwy (tylko presety uzytkownika)
    }
    else if (paramIdFor (id) != nullptr)
    {
        dragStartValue = proc.getKnobValue (paramIdFor (id));
        dragStartY = (int) p.y;
    }
    else if (id == "screen")
    {
        pressedId.clear();
    }
}

void REV100AudioProcessorEditor::mouseDrag (const juce::MouseEvent& e)
{
    const char* paramId = paramIdFor (dragId);
    if (paramId == nullptr)
        return;

    const float dy = (float) (dragStartY - toDesign (e.getPosition()).y);
    const float value = juce::jlimit (0.0f, 1.0f, dragStartValue + dy / 140.0f);

    if (auto* param = proc.apvts.getParameter (paramId))
        param->setValueNotifyingHost (
            proc.apvts.getParameterRange (paramId).convertTo0to1 (value));

    repaint();
}

void REV100AudioProcessorEditor::mouseUp (const juce::MouseEvent&)
{
    dragId.clear();
    pressedId.clear();
    repaint();
}

void REV100AudioProcessorEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto id = hitTestDesign (toDesign (e.getPosition()));
    if (const char* paramId = paramIdFor (id))
    {
        if (auto* param = proc.apvts.getParameter (paramId))
            param->setValueNotifyingHost (param->getDefaultValue());
        repaint();
    }
}

void REV100AudioProcessorEditor::mouseWheelMove (const juce::MouseEvent& e,
                                                 const juce::MouseWheelDetails& wheel)
{
    const auto id = hitTestDesign (toDesign (e.getPosition()));

    if (id == "screen")
    {
        step (wheel.deltaY > 0 ? 1 : -1);
        return;
    }

    if (const char* paramId = paramIdFor (id))
    {
        const float value = juce::jlimit (0.0f, 1.0f,
            proc.getKnobValue (paramId) + (wheel.deltaY > 0 ? 0.02f : -0.02f));
        if (auto* param = proc.apvts.getParameter (paramId))
            param->setValueNotifyingHost (proc.apvts.getParameterRange (paramId).convertTo0to1 (value));
        repaint();
    }
}

//==============================================================================
// Zmiana NAZWY presetu uzytkownika. Presety fabryczne (1..99) sa tylko do odczytu,
// wiec dla nich okno tylko informuje o tym, ze nie mozna ich nadpisac.
void REV100AudioProcessorEditor::savePresetDialog()
{
    const int n = proc.getCurrentPreset();

    if (n <= 99)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon,
            juce::String::fromUTF8 (u8"Preset fabryczny"),
            juce::String::fromUTF8 (u8"Presety fabryczne są tylko do odczytu.\n"
                                        u8"Aby zapisać własne ustawienia, użyj + SAVE PRESET — "
                                        u8"powstanie preset użytkownika (U1, U2, ...)."));
        return;
    }

    auto* aw = new juce::AlertWindow (juce::String::fromUTF8 (u8"Nazwa presetu użytkownika"),
                                      juce::String::fromUTF8 (u8"Nazwa pochodzi od presetu bazowego — "
                                                                     u8"możesz ją dopisać lub zmienić:"),
                                      juce::MessageBoxIconType::NoIcon);
    aw->addTextEditor ("name", proc.getUserPresetName (n), juce::String::fromUTF8 (u8"Nazwa"));
    aw->addButton (juce::String::fromUTF8 (u8"Zapisz"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    aw->addButton (juce::String::fromUTF8 (u8"Anuluj"), 0, juce::KeyPress (juce::KeyPress::escapeKey));

    aw->enterModalState (true,
        juce::ModalCallbackFunction::create ([this, aw, n] (int result)
        {
            if (result != 1) return;

            const auto name = aw->getTextEditorContents ("name").trim();
            if (name.isNotEmpty())
                proc.renameUserPreset (n, name);

            list.updateContent();
            selectCurrentRow();
            list.repaint();
            repaint();
        }), true);
}

//==============================================================================
// ile pozycji ma aktywny widok listy
int REV100AudioProcessorEditor::listItemCount() const
{
    return listMode == ListMode::user ? proc.getNumUserPresets() : 99;
}

// index na liscie -> numer presetu (FACTORY: 1..99, USER: 100.. )
int REV100AudioProcessorEditor::presetNumberAt (int index) const
{
    return listMode == ListMode::user ? 99 + index + 1 : index + 1;
}

void REV100AudioProcessorEditor::paintListBoxItem (int row, juce::Graphics& g,
                                                   int width, int height, bool selected)
{
    // lista w poziomie: jeden wiersz ListBoxa = 4 programy w 4 kolumnach
    const float cellW = (float) width / (float) kListColumns;

    g.fillAll (juce::Colour (0xff0d0f14));

    const int count = listItemCount();

    if (count == 0)         // lista presetow uzytkownika jest jeszcze pusta
    {
        g.setColour (juce::Colour (0xff9aa1bd));
        g.setFont (juce::Font (juce::FontOptions (11.0f)).withExtraKerningFactor (0.08f));
        g.drawText (juce::String::fromUTF8 (u8"BRAK PRESETÓW UŻYTKOWNIKA — KLIKNIJ  + SAVE PRESET"),
                    juce::Rectangle<int> (0, 0, width, height), juce::Justification::centred, false);
        return;
    }

    for (int c = 0; c < kListColumns; ++c)
    {
        if (row * kListColumns + c >= count)
            break;

        const int number = presetNumberAt (row * kListColumns + c);

        const juce::Rectangle<float> cell ((float) c * cellW, 0.0f, cellW, (float) height);
        const bool isCurrent = (number == proc.getCurrentPreset());
        const bool isRowSel  = selected && row == list.getSelectedRow();

        if (isCurrent)
        {
            g.setColour (juce::Colour (0xff2a3450));
            g.fillRoundedRectangle (cell.reduced (2.0f, 1.5f), 3.0f);
            g.setColour (kAccent);
            g.fillRoundedRectangle (cell.reduced (2.0f, 1.5f).withWidth (2.5f), 1.2f);
        }
        else if (isRowSel)
        {
            g.setColour (juce::Colour (0xff161a24));
            g.fillRoundedRectangle (cell.reduced (2.0f, 1.5f), 3.0f);
        }

        // cienka linia miedzy kolumnami
        if (c > 0)
        {
            g.setColour (juce::Colour (0xff1b1f2b));
            juce::Path sep;                                   // AA zamiast fillRect
            sep.addRectangle (cell.getX(), 3.0f, 1.0f, (float) height - 6.0f);
            g.fillPath (sep);
        }

        g.setFont (juce::Font (juce::FontOptions (11.0f)).withExtraKerningFactor (0.04f));
        g.setColour (isCurrent ? juce::Colour (0xffeef1ff) : juce::Colour (0xffc2c8de));
        g.drawText (REV100AudioProcessor::presetLabel (number),   // "07" lub "U1"
                    cell.withWidth (30.0f).withTrimmedLeft (10.0f),
                    juce::Justification::centredLeft, false);
        g.drawText (presetName (number),
                    cell.withTrimmedLeft (34.0f).withTrimmedRight (12.0f),
                    juce::Justification::centredLeft, false);

    }
}

void REV100AudioProcessorEditor::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    // klik w konkretna kolumne wybiera program z tego wiersza
    const float cellW = (float) juce::jmax (1, list.getVisibleContentWidth()) / (float) kListColumns;
    const int col = juce::jlimit (0, kListColumns - 1, (int) ((float) e.x / juce::jmax (1.0f, cellW)));
    const int index = row * kListColumns + col;

    if (index < listItemCount())
        setPreset (presetNumberAt (index));
}

void REV100AudioProcessorEditor::timerCallback()
{
    if (listMode != ListMode::none)
        list.repaint();
    repaint();
}

//==============================================================================
// Trojkaty (strzalki) rysowane wektorowo. Wczesniej byly to znaki Unicode
// (u8"\u25C0"), ktore w czcionce systemowej wychodzily jako "krzaczki".
void REV100AudioProcessorEditor::drawTriangle (juce::Graphics& g, juce::Rectangle<float> area,
                                               int direction, juce::Colour colour)
{
    const auto c = area.getCentre();
    const float w = area.getWidth()  * 0.5f;
    const float h = area.getHeight() * 0.5f;

    juce::Path p;

    switch (direction)
    {
        case 0:  p.addTriangle (c.x, c.y - h, c.x - w, c.y + h, c.x + w, c.y + h); break; // gora
        case 1:  p.addTriangle (c.x, c.y + h, c.x - w, c.y - h, c.x + w, c.y - h); break; // dol
        case 2:  p.addTriangle (c.x - w, c.y, c.x + w, c.y - h, c.x + w, c.y + h); break; // lewo
        default: p.addTriangle (c.x + w, c.y, c.x - w, c.y - h, c.x - w, c.y + h); break; // prawo
    }

    g.setColour (colour);
    g.fillPath (p);          // fillPath jest antyaliasowany
}

//==============================================================================
// Fabryka edytora. Definicja MUSI byc w ktoryms pliku .cpp - bez niej linker
// VST3 zglasza: LNK2001 unresolved external symbol
// "REV100AudioProcessor::createEditor(void)" (blad z buildu 08:56).
juce::AudioProcessorEditor* REV100AudioProcessor::createEditor()
{
    return new REV100AudioProcessorEditor (*this);
}
