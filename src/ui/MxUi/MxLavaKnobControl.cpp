#include "MxLavaKnobControl.h"

#include <cmath>
#include <utility>

namespace mx
{
namespace
{
MxPluginKnobSize pluginSizeFor (KnobSize size)
{
    switch (size)
    {
        case KnobSize::S: return MxPluginKnobSize::Secondary;
        case KnobSize::M: return MxPluginKnobSize::Main;
        case KnobSize::L: return MxPluginKnobSize::Hero;
    }

    return MxPluginKnobSize::Main;
}
}

MxLavaKnobControl::MxLavaKnobControl (
    juce::AudioProcessorValueTreeState& state, const juce::String& parameterId,
    const juce::String& label, MxPluginKnobSize knobSize,
    MxValuePill::Unit unit, double minimum, double maximum)
    : knob (state, parameterId, label, knobSize),
      valuePill (unit),
      size (knobSize),
      minimumValue (minimum),
      maximumValue (maximum)
{
    initialise();
}

MxLavaKnobControl::MxLavaKnobControl (
    juce::AudioProcessorValueTreeState& state, const juce::String& parameterId,
    const juce::String& label, KnobSize knobSize,
    MxValuePill::Unit unit, double minimum, double maximum)
    : MxLavaKnobControl (state, parameterId, label, pluginSizeFor (knobSize),
                         unit, minimum, maximum)
{
}

MxLavaKnobControl::MxLavaKnobControl (
    const juce::String& parameterId, const juce::String& label,
    MxPluginKnobSize knobSize, MxValuePill::Unit unit,
    double minimum, double maximum)
    : knob (parameterId, label, knobSize),
      valuePill (unit),
      size (knobSize),
      minimumValue (minimum),
      maximumValue (maximum)
{
    initialise();
}

MxLavaKnobControl::MxLavaKnobControl (
    const juce::String& parameterId, const juce::String& label,
    KnobSize knobSize, MxValuePill::Unit unit,
    double minimum, double maximum)
    : MxLavaKnobControl (parameterId, label, pluginSizeFor (knobSize),
                         unit, minimum, maximum)
{
}

void MxLavaKnobControl::initialise()
{
    setName (knob.getName());
    addAndMakeVisible (knob);
    addAndMakeVisible (valuePill);
    knob.getSlider().addListener (this);
    refreshValuePill();
}

MxLavaKnobControl::~MxLavaKnobControl()
{
    knob.getSlider().removeListener (this);
}

void MxLavaKnobControl::setSkin (MxSkin newSkin)
{
    knob.setSkin (newSkin);
    valuePill.setSkin (std::move (newSkin));
    repaint();
}

void MxLavaKnobControl::setParameterAttachment (
    juce::AudioProcessorValueTreeState& state, const juce::String& parameterId)
{
    knob.setParameterAttachment (state, parameterId);
    refreshValuePill();
    resized();
}

int MxLavaKnobControl::getPreferredHeight() const noexcept
{
    const auto capDiameter = static_cast<float> (MxLavaKnob::diameterFor (size))
                           * MxSkin::lavaKnobCapDiameterRatio;
    return (commonKnobComponentHeight > 0
                ? commonKnobComponentHeight : knob.getPreferredHeight()) + 3
         + MxValuePill::preferredHeight (capDiameter);
}

void MxLavaKnobControl::setCommonRowLayout (int knobComponentHeight,
                                            int knobCentreY)
{
    commonKnobComponentHeight = juce::jmax (0, knobComponentHeight);
    knob.setKnobCentreY (knobCentreY);
    resized();
}

void MxLavaKnobControl::setValueTextOverride (
    std::function<juce::String(double)> formatter)
{
    valuePill.setTextOverride (std::move (formatter));
    resized();
}

void MxLavaKnobControl::refreshValue()
{
    refreshValuePill();
    resized();
}

void MxLavaKnobControl::resized()
{
    const auto knobHeight = commonKnobComponentHeight > 0
        ? commonKnobComponentHeight : knob.getPreferredHeight();
    knob.setBounds (0, 0, getWidth(), knobHeight);

    const auto capDiameter = static_cast<float> (MxLavaKnob::diameterFor (size))
                           * MxSkin::lavaKnobCapDiameterRatio;
    const auto pillWidth = MxValuePill::preferredWidth (
        capDiameter, valuePill.getFormattedText());
    const auto pillHeight = MxValuePill::preferredHeight (capDiameter);
    valuePill.setBounds ((getWidth() - pillWidth) / 2,
                         knobHeight + 3, pillWidth, pillHeight);
}

void MxLavaKnobControl::sliderValueChanged (juce::Slider*)
{
    refreshValuePill();
    resized();
    if (onValueChange)
        onValueChange();
}

void MxLavaKnobControl::refreshValuePill()
{
    auto& slider = knob.getSlider();
    const auto sliderMinimum = slider.getMinimum();
    const auto sliderMaximum = slider.getMaximum();
    const auto rangeMatches = std::abs (sliderMinimum - minimumValue) < 0.0001
                           && std::abs (sliderMaximum - maximumValue) < 0.0001;
    if (rangeMatches)
    {
        valuePill.setValue (slider.getValue());
        return;
    }

    const auto proportion = slider.valueToProportionOfLength (slider.getValue());
    valuePill.setValue (minimumValue + proportion * (maximumValue - minimumValue));
}
}
