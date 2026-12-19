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

    for (const auto* id : { "fatness", "color", "upward", "bypass" })
        proc.apvts.addParameterListener (id, this);

    setOpaque (true);
    setSize ((int) SkinLayout::uiWidth, (int) SkinLayout::uiHeight);
}

FatSatEditor::~FatSatEditor()
{
    for (const auto* id : { "fatness", "color", "upward", "bypass" })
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
    const auto& bg = proc.apvts.getRawParameterValue ("bypass")->load() >= 0.5f ? bgOn : bgOff;
    g.drawImage (bg, getLocalBounds().toFloat());

    drawValueText (g, FatSatParams::fatness, SkinLayout::fatValue);
    drawValueText (g, FatSatParams::color, SkinLayout::colorValue);
    drawValueText (g, FatSatParams::upward, SkinLayout::upwardValue);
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
    const auto bypassRect = juce::Rectangle<float> (
        (float) SkinLayout::bypass.x, (float) SkinLayout::bypass.y,
        (float) SkinLayout::bypass.w, (float) SkinLayout::bypass.h);
    if (bypassRect.contains (e.position))
    {
        auto* param = proc.apvts.getParameter ("bypass");
        const float next = param->getValue() >= 0.5f ? 0.0f : 1.0f;
        param->beginChangeGesture();
        param->setValueNotifyingHost (next);
        param->endChangeGesture();
    }
}

void FatSatEditor::resized() {}

void FatSatEditor::parameterChanged (const juce::String&, float)
{
    repaint();
}
