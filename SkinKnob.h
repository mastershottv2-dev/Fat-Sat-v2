#pragma once

// Invisible knob control: the visual dial is part of the skin bitmap
// (Resources/bg_*.png rendered from the HTML mockup), so this component only
// handles interaction. Drag feel matches the mockup exactly:
//   - vertical mouse drag, full parameter range over 180 CSS pixels
//   - double-click resets to the default value
//   - keyboard: arrows step, Home/End jump to min/max

#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include "SkinLayout.h"

class SkinKnob : public juce::Component
{
public:
    SkinKnob (juce::RangedAudioParameter& parameter, int paramIndex, juce::UndoManager* undo = nullptr)
        : param (parameter), index (paramIndex),
          attachment (parameter, [this] (float) { repaint(); }, undo)
    {
        setWantsKeyboardFocus (true);
        attachment.sendInitialUpdate();
    }

    void paint (juce::Graphics&) override {}

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragStartY = e.position.y;
        startNorm = normalised();
        attachment.beginGesture();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const float delta = (dragStartY - e.position.y) / (float) SkinLayout::dragPixelsForFullRange;
        setNormalised (startNorm + delta);
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        attachment.endGesture();
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        attachment.beginGesture();
        setNormalised (param.getDefaultValue());
        attachment.endGesture();
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        const float step = FatSatParams::stepNormalised (index);
        float n = normalised();
        if (key == juce::KeyPress::upKey || key == juce::KeyPress::rightKey)  n += step;
        else if (key == juce::KeyPress::downKey || key == juce::KeyPress::leftKey) n -= step;
        else if (key == juce::KeyPress::homeKey) n = 0.0f;
        else if (key == juce::KeyPress::endKey)  n = 1.0f;
        else return false;
        attachment.beginGesture();
        setNormalised (n);
        attachment.endGesture();
        return true;
    }

private:
    float normalised() const { return param.convertTo0to1 (param.getValue()); }

    void setNormalised (float n)
    {
        const float step = FatSatParams::stepNormalised (index);
        n = std::round (juce::jlimit (0.0f, 1.0f, n) / step) * step;
        n = juce::jlimit (0.0f, 1.0f, n);
        attachment.setValueAsPartOfGesture (param.convertFrom0to1 (n));
        repaint();
    }

    juce::RangedAudioParameter& param;
    int index;
    juce::ParameterAttachment attachment;
    float dragStartY { 0.0f }, startNorm { 0.0f };
};
