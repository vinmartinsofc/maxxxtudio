#pragma once

#include "MxLayoutTokens.h"
#include "MxSkin.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>

namespace mx
{
float knobAngle (float proportion) noexcept;

namespace detail
{
int quantizedKnobProportionStep (float proportion) noexcept;
juce::Point<float> knobIndicatorPoint (juce::Point<float> centre, float radius,
                                       float proportion);
juce::Path knobValueArcPath (juce::Point<float> centre, float radius,
                             float proportion);
void drawKnobValueArc (juce::Graphics&, juce::Point<float> centre, float radius,
                       float proportion, const MxSkin&);
}

enum class KnobSize
{
    S,
    M,
    L
};

enum class ValueFormat
{
    number,
    percent,
    normalizedPercent,
    decibels,
    milliseconds,
    hertz,
    bpm
};

class MxKnob final : public juce::Component,
                     private juce::ChangeListener
{
public:
    MxKnob (juce::AudioProcessorValueTreeState&, const juce::String& parameterId,
            const juce::String& label, KnobSize, ValueFormat = ValueFormat::number);
    MxKnob (juce::AudioProcessorValueTreeState&, const juce::String& parameterId,
            const juce::String& label, MxPluginKnobSize,
            ValueFormat = ValueFormat::number);
    ~MxKnob() override;

    void setSkin (MxSkin);
    void setLabelBelowKnob (bool);
    void setParameterAttachment (juce::AudioProcessorValueTreeState&,
                                 const juce::String& parameterId);
    void setValueTextOverride (std::function<juce::String()>);
    juce::Slider& getSlider() noexcept { return slider; }
    int getDiameter() const noexcept { return diameter; }
    int getPreferredHeight() const noexcept;
    static int diameterFor (KnobSize) noexcept;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    MxKnob (juce::AudioProcessorValueTreeState&, const juce::String&, const juce::String&,
            int diameter, ValueFormat, bool standardPluginStyle);
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    class RotaryLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float,
                               float, float, juce::Slider&) override {}
    };

    static juce::String formatValue (float, ValueFormat);
    void refreshValue();
    void rebuildStaticCache();
    void rebuildShadowCache();
    void drawKnob (juce::Graphics&, juce::Point<float>, float);

    int diameter;
    bool standardPluginStyle = false;
    ValueFormat valueFormat;
    juce::String attachedParameterId;
    std::function<juce::String()> valueTextOverride;
    bool labelBelowKnob = false;
    MxSkin skin;
    RotaryLookAndFeel rotaryLookAndFeel;
    juce::Slider slider;
    juce::Label labelField;
    juce::Label valueField;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::Image shadowCache;
    juce::Rectangle<float> shadowBounds;
    juce::Image staticCache;
    juce::Rectangle<float> staticBounds;
};
}
