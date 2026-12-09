#pragma once

#include "MxSkin.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace mx
{
class MxValuePill final : public juce::Component,
                          private juce::ChangeListener
{
public:
    enum class Unit
    {
        percent,
        number,
        decibels,
        milliseconds,
        hertz
    };

    explicit MxValuePill (Unit, double initialValue = 0.0);
    ~MxValuePill() override;

    void setSkin (MxSkin);
    void setValue (double);
    void setTextOverride (std::function<juce::String(double)>);
    double getValue() const noexcept { return value; }
    juce::String getFormattedText() const;
    static juce::String formatValue (double, Unit);
    static int preferredWidth (float capDiameter) noexcept;
    static int preferredWidth (float capDiameter, const juce::String& text);
    static int preferredHeight (float capDiameter) noexcept;

    void paint (juce::Graphics&) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    Unit unit;
    double value;
    std::function<juce::String(double)> textOverride;
    MxSkin skin;
};
}
