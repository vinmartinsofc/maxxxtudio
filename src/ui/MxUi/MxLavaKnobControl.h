#pragma once

#include "MxKnob.h"
#include "MxValuePill.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>

namespace mx
{
class MxLavaKnobControl final : public juce::Component,
                                private juce::Slider::Listener
{
public:
    MxLavaKnobControl (juce::AudioProcessorValueTreeState&,
                       const juce::String& parameterId, const juce::String& label,
                       MxPluginKnobSize, MxValuePill::Unit,
                       double minimumValue, double maximumValue);
    MxLavaKnobControl (juce::AudioProcessorValueTreeState&,
                       const juce::String& parameterId, const juce::String& label,
                       KnobSize, MxValuePill::Unit,
                       double minimumValue, double maximumValue);
    MxLavaKnobControl (const juce::String& parameterId, const juce::String& label,
                       MxPluginKnobSize, MxValuePill::Unit,
                       double minimumValue, double maximumValue);
    MxLavaKnobControl (const juce::String& parameterId, const juce::String& label,
                       KnobSize, MxValuePill::Unit,
                       double minimumValue, double maximumValue);
    ~MxLavaKnobControl() override;

    void setSkin (MxSkin);
    void setParameterAttachment (juce::AudioProcessorValueTreeState&,
                                 const juce::String& parameterId);
    MxLavaKnob& getKnob() noexcept { return knob; }
    juce::Slider& getSlider() noexcept { return knob.getSlider(); }
    int getPreferredHeight() const noexcept;
    void setCommonRowLayout (int knobComponentHeight, int knobCentreY);
    void setValueTextOverride (std::function<juce::String(double)>);
    void refreshValue();
    std::function<void()> onValueChange;

    void resized() override;

private:
    void sliderValueChanged (juce::Slider*) override;
    void refreshValuePill();
    void initialise();

    MxLavaKnob knob;
    MxValuePill valuePill;
    MxPluginKnobSize size;
    double minimumValue;
    double maximumValue;
    int commonKnobComponentHeight = 0;
};
}
