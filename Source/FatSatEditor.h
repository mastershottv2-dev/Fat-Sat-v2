#pragma once

// FAT//SAT editor: the interface is the HTML mockup rendered to bitmaps
// (design/render_mockup.py produces Resources/bg_*.png and Source/SkinLayout.h),
// with live parameter value texts drawn on top and invisible interactive
// knobs (vertical drag) + a clickable Bypass button.

#include <juce_audio_processors/juce_audio_processors.h>
#include "FatSatProcessor.h"
#include "SkinKnob.h"

class FatSatEditor final : public juce::AudioProcessorEditor,
                           private juce::AudioProcessorValueTreeState::Listener
{
public:
    explicit FatSatEditor (FatSatProcessor&);
    ~FatSatEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void parameterChanged (const juce::String&, float) override;
    void drawValueText (juce::Graphics&, int paramIndex, const SkinLayout::ValueText&);
    static juce::Typeface::Ptr valueFace();

    FatSatProcessor& proc;
    SkinKnob fatKnob, colorKnob, upwardKnob;
    juce::Image bgOff, bgOn, bgLegacy, bgLegacyOn;
    juce::Image btnLegacyOff, btnLegacyOn;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FatSatEditor)
};
