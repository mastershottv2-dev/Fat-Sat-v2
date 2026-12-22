#include "FatSatEditor.h"
#include "BinaryData.h"

namespace {
// Draw a single line of text with per-character tracking (the mockup uses
// CSS letter-spacing on the value texts), optically centred in `rect`.
void drawTrackedText (juce::Graphics& g, const juce::Font& font, const juce::String& text,
                      juce::Rectangle<float> rect, float trackingPx, juce::Colour colour)
{
    float total = 0.0f;
    for (int i = 0; i < text.length(); ++i)
    {
        total += juce::GlyphArrangement::getStringWidth (font, text.substring (i, i + 1));
        if (i + 1 < text.length())
            total += trackingPx;
    }

    float x = rect.getCentreX() - total * 0.5f;
    const float baseline = rect.getCentreY() + (font.getAscent() - font.getDescent()) * 0.5f;

    juce::GlyphArrangement ga;
    for (int i = 0; i < text.length(); ++i)
    {
        const juce::String ch = text.substring (i, i + 1);
        ga.addLineOfText (font, ch, x, baseline);
        x += juce::GlyphArrangement::getStringWidth (font, ch) + trackingPx;
    }

    g.setColour (colour);
    ga.draw (g);
}

juce::Colour colourFromARGB (unsigned int argb)
{
    return juce::Colour (0xff000000u | argb);
}

// Rotating white knob indicator (mockup .indicator:after). The value maps onto
// the 270 deg arc with the unfilled quarter at the bottom: 0 -> 7:30,
// mid -> 12:00 (the pole opposite the gap centre), max -> 4:30.
void drawKnobTick (juce::Graphics& g, const SkinLayout::Rect& knob,
                   float tickW, float tickL, float glowR, float norm)
{
    const float cx = (float) (knob.x + knob.w * 0.5);
    const float cy = (float) (knob.y + knob.h * 0.5);
    const float outerR = (float) (knob.w * 0.5);
    const float angleDeg = 225.0f + 270.0f * juce::jlimit (0.0f, 1.0f, norm);
    const float rad = juce::degreesToRadians (angleDeg);
    const float rMid = outerR - tickL * 0.5f;
    const float tx = cx + std::sin (rad) * rMid;
    const float ty = cy - std::cos (rad) * rMid;

    juce::ColourGradient glow (juce::Colours::white.withAlpha (0.45f), tx, ty,
                               juce::Colours::white.withAlpha (0.0f), tx, ty + glowR, true);
    g.setGradientFill (glow);
    g.fillEllipse (tx - glowR, ty - glowR, glowR * 2.0f, glowR * 2.0f);

    g.saveState();
    g.addTransform (juce::AffineTransform::rotation (rad, tx, ty));
    g.setColour (juce::Colours::white);
    g.fillRoundedRectangle (tx - tickW * 0.5f, ty - tickL * 0.5f, tickW, tickL, 2.0f);
    g.restoreState();
}
}

FatSatEditor::FatSatEditor (FatSatProcessor& p)
    : AudioProcessorEditor (&p),
      proc (p),
      fatKnob (*p.apvts.getParameter ("fatness"), FatSatParams::fatness),
      colorKnob (*p.apvts.getParameter ("color"), FatSatParams::color),
      upwardKnob (*p.apvts.getParameter ("upward"), FatSatParams::upward)
{
    bgOff = juce::ImageCache::getFromMemory (BinaryData::bg_off_png, BinaryData::bg_off_pngSize);
    bgOn = juce::ImageCache::getFromMemory (BinaryData::bg_on_png, BinaryData::bg_on_pngSize);
    bgLegacy = juce::ImageCache::getFromMemory (BinaryData::bg_legacy_png, BinaryData::bg_legacy_pngSize);
    bgLegacyOn = juce::ImageCache::getFromMemory (BinaryData::bg_legacy_on_png, BinaryData::bg_legacy_on_pngSize);
    btnLegacyOff = juce::ImageCache::getFromMemory (BinaryData::btn_legacy_off_png, BinaryData::btn_legacy_off_pngSize);
    btnLegacyOn = juce::ImageCache::getFromMemory (BinaryData::btn_legacy_on_png, BinaryData::btn_legacy_on_pngSize);

    addAndMakeVisible (fatKnob);
    addAndMakeVisible (colorKnob);
    addAndMakeVisible (upwardKnob);

    auto toBounds = [] (const SkinLayout::Rect& r) {
        return juce::Rectangle<int> ((int) std::floor (r.x), (int) std::floor (r.y),
                                     (int) std::ceil (r.w), (int) std::ceil (r.h));
    };
    fatKnob.setBounds (toBounds (SkinLayout::fatKnob));
    colorKnob.setBounds (toBounds (SkinLayout::colorKnob));
    upwardKnob.setBounds (toBounds (SkinLayout::upwardKnob));

    for (const auto* id : { "fatness", "color", "upward", "bypass", "legacy" })
        proc.apvts.addParameterListener (id, this);

    setOpaque (true);
    setSize ((int) SkinLayout::uiWidth, (int) SkinLayout::uiHeight);
}

FatSatEditor::~FatSatEditor()
{
    for (const auto* id : { "fatness", "color", "upward", "bypass", "legacy" })
        proc.apvts.removeParameterListener (id, this);
}

juce::Typeface::Ptr FatSatEditor::valueFace()
{
    static juce::Typeface::Ptr face = juce::Typeface::createSystemTypefaceFor (
        BinaryData::InterExtraBold_ttf, (size_t) BinaryData::InterExtraBold_ttfSize);
    return face;
}

void FatSatEditor::paint (juce::Graphics& g)
{
    const bool bypassed = proc.apvts.getRawParameterValue ("bypass")->load() >= 0.5f;
    const bool legacyOn = proc.apvts.getRawParameterValue ("legacy")->load() >= 0.5f;
    const auto& bg = legacyOn ? (bypassed ? bgLegacyOn : bgLegacy)
                              : (bypassed ? bgOn : bgOff);
    g.drawImage (bg, getLocalBounds().toFloat());

    // Legacy button: bitmap layer (bitmaps live in Resources/btn_legacy_*.png,
    // drawn here so the whole surface is clickable in mouseDown).
    g.drawImage (legacyOn ? btnLegacyOn : btnLegacyOff,
                 juce::Rectangle<float> ((float) SkinLayout::legacy.x, (float) SkinLayout::legacy.y,
                                         (float) SkinLayout::legacy.w, (float) SkinLayout::legacy.h));

    drawValueText (g, FatSatParams::fatness, SkinLayout::fatValue);
    drawValueText (g, FatSatParams::color, SkinLayout::colorValue);
    drawValueText (g, FatSatParams::upward, SkinLayout::upwardValue);

    drawKnobTick (g, SkinLayout::fatKnob, 6.0f, 15.0f, 13.0f,
                  proc.apvts.getParameter ("fatness")->getValue());
    drawKnobTick (g, SkinLayout::colorKnob, 4.0f, 9.5f, 8.5f,
                  proc.apvts.getParameter ("color")->getValue());
    drawKnobTick (g, SkinLayout::upwardKnob, 4.0f, 9.5f, 8.5f,
                  proc.apvts.getParameter ("upward")->getValue());
}

void FatSatEditor::drawValueText (juce::Graphics& g, int paramIndex, const SkinLayout::ValueText& v)
{
    const auto* param = proc.apvts.getParameter (
        paramIndex == FatSatParams::fatness ? "fatness"
        : paramIndex == FatSatParams::color ? "color" : "upward");
    const float norm = param->getValue();
    const juce::String text = FatSatParams::valueText (paramIndex, norm);

    juce::Font font (juce::FontOptions ((float) v.fontSizePx).withTypeface (valueFace()));
    const juce::Rectangle<float> rect ((float) v.rect.x, (float) v.rect.y,
                                       (float) v.rect.w, (float) v.rect.h);
    drawTrackedText (g, font, text, rect, (float) v.trackingPx, colourFromARGB (v.color));
}

void FatSatEditor::mouseDown (const juce::MouseEvent& e)
{
    auto toggle = [this] (const char* id) {
        auto* param = proc.apvts.getParameter (id);
        const float next = param->getValue() >= 0.5f ? 0.0f : 1.0f;
        param->beginChangeGesture();
        param->setValueNotifyingHost (next);
        param->endChangeGesture();
    };

    const auto bypassRect = juce::Rectangle<float> (
        (float) SkinLayout::bypass.x, (float) SkinLayout::bypass.y,
        (float) SkinLayout::bypass.w, (float) SkinLayout::bypass.h);
    if (bypassRect.contains (e.position))
    {
        toggle ("bypass");
        return;
    }

    const auto legacyRect = juce::Rectangle<float> (
        (float) SkinLayout::legacy.x, (float) SkinLayout::legacy.y,
        (float) SkinLayout::legacy.w, (float) SkinLayout::legacy.h);
    if (legacyRect.contains (e.position))
        toggle ("legacy");
}

void FatSatEditor::resized() {}

void FatSatEditor::parameterChanged (const juce::String&, float)
{
    repaint();
}
