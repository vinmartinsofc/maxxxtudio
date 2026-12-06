#pragma once

#include "MxSkin.h"
#include <juce_audio_processors/juce_audio_processors.h>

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
    ~MxKnob() override;

    void setSkin (MxSkin);
    void setLabelBelowKnob (bool);
    juce::Slider& getSlider() noexcept { return slider; }
    static int diameterFor (KnobSize) noexcept;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct ValueArcGlowCacheKey
    {
        int proportionStep = -1;
        KnobSize size = KnobSize::M;
        float scaleFactor = -1.0f;
        int pixelWidth = 0;
        int pixelHeight = 0;
        unsigned int glowColour = 0;

        bool operator== (const ValueArcGlowCacheKey&) const = default;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    class RotaryLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float,
                               float, float, juce::Slider&) override {}
    };

    static juce::String formatValue (float, ValueFormat);
    void refreshValue();
    void rebuildShadowCache();
    void rebuildValueArcGlowCache();
    void drawKnob (juce::Graphics&, juce::Point<float>, float);

    KnobSize size;
    ValueFormat valueFormat;
    bool labelBelowKnob = false;
    MxSkin skin;
    RotaryLookAndFeel rotaryLookAndFeel;
    juce::Slider slider;
    juce::Label labelField;
    juce::Label valueField;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::Image shadowCache;
    juce::Rectangle<float> shadowBounds;
    juce::Image valueArcGlowCache;
    juce::Rectangle<float> valueArcGlowBounds;
    ValueArcGlowCacheKey valueArcGlowCacheKey;
};
}
