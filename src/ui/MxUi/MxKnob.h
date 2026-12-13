#pragma once

#include "MxLayoutTokens.h"
#include "MxSkin.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <optional>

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
juce::Path knobValueArcPath (juce::Point<float> centre, float radius,
                             float startProportion, float endProportion);
void drawKnobValueArc (juce::Graphics&, juce::Point<float> centre, float radius,
                       float proportion, const MxSkin&, float knobDiameter = 0.0f,
                       float startProportion = 0.0f,
                       std::optional<juce::Colour> accentOverride = std::nullopt);
void drawKnobModulationRange (juce::Graphics&, juce::Point<float> centre, float radius,
                             float lowerProportion, float upperProportion,
                             const MxSkin&);
}

enum class KnobSize
{
    S,
    M,
    L
};

enum class MxLavaKnobRole
{
    Hero,
    Standard,
    Compact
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

class MxKnob : public juce::Component,
               private juce::ChangeListener
{
public:
    MxKnob (juce::AudioProcessorValueTreeState&, const juce::String& parameterId,
            const juce::String& label, KnobSize, ValueFormat = ValueFormat::number);
    MxKnob (juce::AudioProcessorValueTreeState&, const juce::String& parameterId,
            const juce::String& label, MxPluginKnobSize,
            ValueFormat = ValueFormat::number);
    MxKnob (juce::AudioProcessorValueTreeState&, const juce::String& parameterId,
            const juce::String& label, int diameter,
            ValueFormat = ValueFormat::number);
    MxKnob (const juce::String& parameterId, const juce::String& label,
            MxPluginKnobSize, ValueFormat = ValueFormat::number);
    MxKnob (const juce::String& parameterId, const juce::String& label,
            KnobSize, ValueFormat = ValueFormat::number);
    ~MxKnob() override;

    void setSkin (MxSkin);
    void setLabelBelowKnob (bool);
    void setKnobCentreY (int);
    void setValueFieldVisible (bool);
    void setOriginMarkerVisible (bool);
    void setBipolarValueArcVisible (bool);
    void setValueAccentColour (juce::Colour);
    void clearValueAccentColour();
    bool isBipolarValueArcVisible() const noexcept { return bipolarValueArcVisible; }
    void setModulationRange (float lowerProportion, float upperProportion);
    void setParameterAttachment (juce::AudioProcessorValueTreeState&,
                                 const juce::String& parameterId);
    void setValueTextOverride (std::function<juce::String()>);
    void refreshValueDisplay();
    juce::Slider& getSlider() noexcept { return slider; }
    int getDiameter() const noexcept { return diameter; }
    int getPreferredHeight() const noexcept;
    static int diameterFor (KnobSize) noexcept;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    MxKnob (juce::AudioProcessorValueTreeState*, const juce::String&, const juce::String&,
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
    float modulationRangeLow = 0.0f;
    float modulationRangeHigh = 0.0f;
    juce::String attachedParameterId;
    std::function<juce::String()> valueTextOverride;
    bool labelBelowKnob = false;
    int knobCentreY = -1;
    bool originMarkerVisible = false;
    bool bipolarValueArcVisible = false;
    std::optional<juce::Colour> valueAccentColour;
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

class MxLavaKnob final : public MxKnob
{
public:
    using Role = MxLavaKnobRole;

    MxLavaKnob (juce::AudioProcessorValueTreeState&, const juce::String& parameterId,
                const juce::String& label, Role, ValueFormat = ValueFormat::number);
    MxLavaKnob (juce::AudioProcessorValueTreeState&, const juce::String& parameterId,
                const juce::String& label, MxPluginKnobSize,
                ValueFormat = ValueFormat::number);
    MxLavaKnob (const juce::String& parameterId, const juce::String& label,
                MxPluginKnobSize, ValueFormat = ValueFormat::number);

    static constexpr int diameterFor (Role role) noexcept
    {
        switch (role)
        {
            case Role::Hero: return 72;
            case Role::Standard: return 48;
            case Role::Compact: return 36;
        }

        return 72;
    }

    static constexpr int diameterFor (MxPluginKnobSize size) noexcept
    {
        return MxLayoutTokens::knobDiameter (size);
    }
};
}
