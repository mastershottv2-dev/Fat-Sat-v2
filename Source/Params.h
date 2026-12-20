#pragma once

// FAT//SAT parameter definitions. Ranges, defaults and display formatting are
// identical to the VST3/VSTGUI version (all parameters are normalised 0..1):
//   Fatness -> "%.0f" of v*100   (unit "%")
//   Color   -> "%.1f" of v*10   (unit "dB")
//   Upward  -> "%.1f" of v*4    (no unit)
//   Bypass  -> On/Off

#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>

namespace FatSatParams {

enum Index { fatness = 0, color, upward, bypass, legacy, numParams };

inline juce::String valueText (int index, float normalised)
{
    const float v = juce::jlimit (0.0f, 1.0f, normalised);
    char text[32];
    switch (index)
    {
        case fatness:  std::snprintf (text, sizeof (text), "%.0f", v * 100.0f); break;
        case color:    std::snprintf (text, sizeof (text), "%.1f", v * 10.0f);  break;
        case upward:   std::snprintf (text, sizeof (text), "%.1f", v * 4.0f);   break;
        case bypass:
        case legacy:   std::snprintf (text, sizeof (text), "%s", v >= 0.5f ? "On" : "Off"); break;
        default:       text[0] = 0; break;
    }
    return { text };
}

// Display-space step sizes from the mockup (fat 1 unit, color/upward 0.1).
inline float stepNormalised (int index)
{
    switch (index)
    {
        case fatness:  return 0.01f;
        case color:    return 0.01f;
        case upward:   return 0.025f;
        default:       return 1.0f;
    }
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using FloatParam = juce::AudioParameterFloat;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    const auto stringOf = [] (int idx) {
        return [idx] (float v, int) { return valueText (idx, v); };
    };

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "fatness", 1 }, "Fatness",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.0f), 0.24f,
        juce::AudioParameterFloatAttributes()
            .withLabel ("%")
            .withStringFromValueFunction (stringOf (fatness))));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "color", 1 }, "Color",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.0f), 0.50f,
        juce::AudioParameterFloatAttributes()
            .withLabel ("dB")
            .withStringFromValueFunction (stringOf (color))));

    layout.add (std::make_unique<FloatParam> (
        juce::ParameterID { "upward", 1 }, "Upward",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.0f), 0.50f,
        juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction (stringOf (upward))));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "bypass", 1 }, "Bypass", false));

    // Legacy: the html prototype's WaveShaper-4x sound mode (pre-ADAA,
    // pre-residual-blend, pre-headroom-dynamics).
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "legacy", 1 }, "Legacy", false));

    return layout;
}

} // namespace FatSatParams
