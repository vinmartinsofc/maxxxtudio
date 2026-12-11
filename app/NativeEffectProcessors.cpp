#include "NativeEffectProcessors.h"
#include "NativePluginUi.h"
#include "PanMasterProcessor.h"
#include "HarmonicMasterProcessor.h"
#include "ChorusMasterProcessor.h"
#include "DelayMasterProcessor.h"
#include "EchoMasterProcessor.h"
#include "ScopeMasterProcessor.h"
#include "FilterMasterProcessor.h"
#include "MxComboBox.h"
#include "MxAssets.h"
#include "MxButton.h"
#include "MxGlassDisplay.h"
#include "MxLavaKnobControl.h"
#include "MxLayoutTokens.h"
#include "MxMeterBar.h"
#include "MxPanel.h"
#include "MxPluginShell.h"
#include "MxSkin.h"
#include "MxToggle.h"
#include "MxValueField.h"
#include "MxVuMeter.h"
#include "StereoLevelMeter.h"
#include "ThemeKnobSlider.h"
#include "Theme.h"
#include "WaveformDisplay.h"
#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <limits>

namespace
{
class EffectParameter final : public juce::AudioProcessorParameterWithID
{
public:
    enum class Kind
    {
        Decibels, Width, Balance, Percent, Rate, Degrees, Toggle, Shape, ChannelMode,
        Threshold, Ratio, Attack, Release, Knee, Makeup, OutputGain, Frequency, EqGain, Quality,
        FilterType, FilterSlope, MidSide
    };

    EffectParameter (const juce::String& id, const juce::String& name,
                     float initialValue, float defaultValue, Kind kind)
        : juce::AudioProcessorParameterWithID (juce::ParameterID (id, 1), name),
          value (initialValue), defaultValue (defaultValue), kind (kind)
    {
    }

    float getValue() const override { return value.load (std::memory_order_relaxed); }
    void setValue (float newValue) override
    {
        newValue = std::clamp (newValue, 0.0f, 1.0f);
        if (kind == Kind::Toggle)
            newValue = newValue >= 0.5f ? 1.0f : 0.0f;
        else if (kind == Kind::ChannelMode)
            newValue = std::round (newValue * 4.0f) / 4.0f;
        else if (kind == Kind::FilterType)
            newValue = std::round (newValue * 4.0f) / 4.0f;
        else if (kind == Kind::FilterSlope)
            newValue = std::round (newValue * 2.0f) / 2.0f;
        else if (kind == Kind::MidSide)
            newValue = std::round (newValue * 2.0f) / 2.0f;
        value.store (newValue, std::memory_order_relaxed);
    }
    float getDefaultValue() const override { return defaultValue; }
    juce::String getText (float normalized, int) const override
    {
        switch (kind)
        {
            case Kind::Decibels:
            {
                const auto decibels = decibelsFromNormalized (normalized);
                return juce::String (std::abs (decibels) < 0.05f ? 0.0f : decibels, 1) + " dB";
            }
            case Kind::Width: return juce::String (normalized * 200.0f, 0) + "%";
            case Kind::Balance: return juce::String (normalized * 200.0f - 100.0f, 0);
            case Kind::Percent: return juce::String (normalized * 100.0f, 0) + "%";
            case Kind::Rate:
            {
                const auto rate = UtilityProcessor::rateFromNormalized (normalized);
                return juce::String (rate, rate >= 10.0f ? 1 : 2) + " Hz";
            }
            case Kind::Degrees: return juce::String (normalized * 360.0f, 0) + "\u00b0";
            case Kind::Toggle: return normalized >= 0.5f ? "On" : "Off";
            case Kind::Shape:
                return juce::String (normalized * 100.0f, 0) + "%";
            case Kind::ChannelMode:
            {
                static constexpr std::array<const char*, 4> names { "Stereo", "Left", "Right", "Swap" };
                return names[static_cast<std::size_t> (std::clamp (static_cast<int> (std::round (normalized * 3.0f)),
                                                                    0, 3))];
            }
            case Kind::Threshold: return juce::String (normalized * 60.0f - 60.0f, 1) + " dB";
            case Kind::Ratio: return juce::String (1.0f + normalized * 19.0f, 1) + ":1";
            case Kind::Attack:
                return juce::String (0.1f * std::pow (2000.0f, normalized), 1) + " ms";
            case Kind::Release:
                return juce::String (1.0f * std::pow (1000.0f, normalized), 1) + " ms";
            case Kind::Knee: return juce::String (normalized * 24.0f, 1) + " dB";
            case Kind::Makeup: return juce::String (normalized * 24.0f, 1) + " dB";
            case Kind::OutputGain: return juce::String (normalized * 48.0f - 24.0f, 1) + " dB";
            case Kind::Frequency:
                return juce::String (20.0f * std::pow (1000.0f, normalized), 0) + " Hz";
            case Kind::EqGain: return juce::String (normalized * 36.0f - 18.0f, 1) + " dB";
            case Kind::Quality: return juce::String (0.1f * std::pow (100.0f, normalized), 2);
            case Kind::FilterType:
            {
                static constexpr std::array<const char*, 5> names {
                    "Bell", "Low Shelf", "High Shelf", "HPF", "LPF"
                };
                return names[static_cast<std::size_t> (
                    std::clamp (static_cast<int> (std::round (normalized * 4.0f)), 0, 4))];
            }
            case Kind::FilterSlope:
            {
                static constexpr std::array<const char*, 3> names {
                    "12 dB/oct", "24 dB/oct", "48 dB/oct"
                };
                return names[static_cast<std::size_t> (
                    std::clamp (static_cast<int> (std::round (normalized * 2.0f)), 0, 2))];
            }
            case Kind::MidSide:
            {
                static constexpr std::array<const char*, 3> names { "Stereo", "Mid", "Side" };
                return names[static_cast<std::size_t> (
                    std::clamp (static_cast<int> (std::round (normalized * 2.0f)), 0, 2))];
            }
        }
        jassertfalse;
        return {};
    }
    float getValueForText (const juce::String& text) const override
    {
        const auto number = text.getFloatValue();
        switch (kind)
        {
            case Kind::Decibels: return normalizedFromDecibels (number);
            case Kind::Width: return std::clamp (number / 200.0f, 0.0f, 1.0f);
            case Kind::Balance: return std::clamp ((number + 100.0f) / 200.0f, 0.0f, 1.0f);
            case Kind::Percent: return std::clamp (number / 100.0f, 0.0f, 1.0f);
            case Kind::Rate: return UtilityProcessor::normalizedFromRate (number);
            case Kind::Degrees: return std::clamp (number / 360.0f, 0.0f, 1.0f);
            case Kind::Toggle: return text.equalsIgnoreCase ("On") ? 1.0f : 0.0f;
            case Kind::Shape: return std::clamp (number / 100.0f, 0.0f, 1.0f);
            case Kind::ChannelMode:
                for (int index = 0; index < 4; ++index)
                    if (getText (static_cast<float> (index) / 3.0f, 32)
                            .equalsIgnoreCase (text))
                        return static_cast<float> (index) / 3.0f;
                return 0.0f;
            case Kind::Threshold: return std::clamp ((number + 60.0f) / 60.0f, 0.0f, 1.0f);
            case Kind::Ratio: return std::clamp ((number - 1.0f) / 19.0f, 0.0f, 1.0f);
            case Kind::Attack:
                return std::clamp (std::log (std::max (number, 0.1f) / 0.1f)
                                   / std::log (2000.0f), 0.0f, 1.0f);
            case Kind::Release:
                return std::clamp (std::log (std::max (number, 1.0f))
                                   / std::log (1000.0f), 0.0f, 1.0f);
            case Kind::Knee: return std::clamp (number / 24.0f, 0.0f, 1.0f);
            case Kind::Makeup: return std::clamp (number / 24.0f, 0.0f, 1.0f);
            case Kind::OutputGain: return std::clamp ((number + 24.0f) / 48.0f, 0.0f, 1.0f);
            case Kind::Frequency:
                return std::clamp (std::log (std::max (number, 20.0f) / 20.0f)
                                   / std::log (1000.0f), 0.0f, 1.0f);
            case Kind::EqGain: return std::clamp ((number + 18.0f) / 36.0f, 0.0f, 1.0f);
            case Kind::Quality:
                return std::clamp (std::log (std::max (number, 0.1f) / 0.1f)
                                   / std::log (100.0f), 0.0f, 1.0f);
            case Kind::FilterType:
                for (int index = 0; index < 5; ++index)
                    if (getText (static_cast<float> (index) / 4.0f, 32).equalsIgnoreCase (text))
                        return static_cast<float> (index) / 4.0f;
                return 0.0f;
            case Kind::FilterSlope:
                for (int index = 0; index < 3; ++index)
                    if (getText (static_cast<float> (index) * 0.5f, 32).equalsIgnoreCase (text))
                        return static_cast<float> (index) * 0.5f;
                return 0.0f;
            case Kind::MidSide:
                for (int index = 0; index < 3; ++index)
                    if (getText (static_cast<float> (index) * 0.5f, 32).equalsIgnoreCase (text))
                        return static_cast<float> (index) * 0.5f;
                return 0.0f;
        }
        jassertfalse;
        return 0.0f;
    }

    Kind getKind() const { return kind; }
    static float decibelsFromNormalized (float normalized)
    {
        return normalized * 84.0f - 60.0f;
    }

    static float normalizedFromDecibels (float decibels)
    {
        return std::clamp ((decibels + 60.0f) / 84.0f, 0.0f, 1.0f);
    }

private:
    std::atomic<float> value;
    float defaultValue;
    Kind kind;
};

float autoPanWaveform (float phase, float shape)
{
    const float sine = std::sin (phase);
    return std::copysign (std::pow (std::abs (sine), 1.0f - shape), sine);
}

class ParameterButton final : public juce::TextButton
{
public:
    std::function<void()> onDoubleClick;
    void mouseDoubleClick (const juce::MouseEvent& event) override
    {
        if (onDoubleClick != nullptr)
            onDoubleClick();
        else
            juce::TextButton::mouseDoubleClick (event);
    }
};

class ParameterComboBox final : public juce::ComboBox
{
public:
    std::function<void()> onDoubleClick;
    void mouseDoubleClick (const juce::MouseEvent& event) override
    {
        if (onDoubleClick != nullptr)
            onDoubleClick();
        else
            juce::ComboBox::mouseDoubleClick (event);
    }
};

juce::AudioProcessorParameter& utilityParameter (UtilityProcessor& processor,
                                                 const juce::String& parameterId)
{
    for (auto* parameter : processor.getParameters())
        if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
            identified != nullptr && identified->paramID == parameterId)
            return *parameter;

    jassertfalse;
    std::abort();
}

class UtilityParameterKnob final : public juce::Component
{
public:
    UtilityParameterKnob (juce::AudioProcessorParameter& parameter,
                          const juce::String& parameterId, const juce::String& label,
                          mx::MxValuePill::Unit unit, double minimum, double maximum,
                          std::function<double (float)> toDisplay,
                          std::function<float (double)> toNormalized,
                          mx::MxSkin skin)
        : parameter (parameter),
          toDisplayValue (std::move (toDisplay)),
          toNormalizedValue (std::move (toNormalized)),
          knob (parameterId, label, mx::MxPluginKnobSize::Main, unit, minimum, maximum)
    {
        knob.setSkin (std::move (skin));
        if (parameterId == "gain")
        {
            knob.setValueTextOverride ([] (double value)
            {
                return mx::MxValuePill::formatValue (
                    std::abs (value) < 0.05 ? 0.0 : value,
                    mx::MxValuePill::Unit::decibels);
            });
        }
        else if (parameterId == "pan_phase")
        {
            knob.setValueTextOverride ([] (double value)
            {
                return juce::String (static_cast<int> (std::round (value))) + juce::String::charToString (0x00b0);
            });
        }
        else if (parameterId == "pan_rate")
        {
            knob.setValueTextOverride ([] (double normalized)
            {
                return mx::MxValuePill::formatValue (
                    UtilityProcessor::rateFromNormalized (static_cast<float> (normalized)),
                    mx::MxValuePill::Unit::hertz);
            });
        }
        auto& slider = knob.getSlider();
        slider.setRange (minimum, maximum, (maximum - minimum) / 1000.0);
        slider.setDoubleClickReturnValue (true, toDisplayValue (parameter.getDefaultValue()));
        slider.onDragStart = [this] { this->parameter.beginChangeGesture(); };
        slider.onDragEnd = [this] { this->parameter.endChangeGesture(); };
        knob.onValueChange = [this] { updateParameterFromControl(); };
        refresh();
        addAndMakeVisible (knob);
    }

    ~UtilityParameterKnob() override
    {
        auto& slider = knob.getSlider();
        slider.onDragStart = {};
        slider.onDragEnd = {};
        knob.onValueChange = {};
    }

    void refresh()
    {
        knob.getSlider().setValue (toDisplayValue (parameter.getValue()),
                                   juce::dontSendNotification);
        knob.refreshValue();
    }

    mx::MxLavaKnob& getKnob() noexcept { return knob.getKnob(); }
    int getPreferredHeight() const noexcept { return knob.getPreferredHeight(); }

    void resized() override
    {
        knob.setBounds (getLocalBounds());
    }

private:
    void updateParameterFromControl()
    {
        auto normalized = juce::jlimit (0.0f, 1.0f,
            toNormalizedValue (knob.getSlider().getValue()));
        normalized = std::round (normalized * 1000.0f) / 1000.0f;
        parameter.setValue (normalized);
        const auto snappedValue = toDisplayValue (parameter.getValue());
        if (std::abs (knob.getSlider().getValue() - snappedValue) > 0.000001)
        {
            knob.getSlider().setValue (snappedValue, juce::dontSendNotification);
            knob.refreshValue();
        }
    }

    juce::AudioProcessorParameter& parameter;
    std::function<double (float)> toDisplayValue;
    std::function<float (double)> toNormalizedValue;
    mx::MxLavaKnobControl knob;
};

class UtilityKnobGroup final : public juce::Component
{
public:
    void addKnob (UtilityParameterKnob& knob)
    {
        addAndMakeVisible (knob);
        knobs.push_back (&knob);
    }

    void resized() override
    {
        if (knobs.empty())
            return;

        auto area = getLocalBounds().reduced (2, 0);
        const auto controlHeight = knobs.front()->getPreferredHeight();
        const auto y = juce::jmax (0, (area.getHeight() - controlHeight) / 2);
        const auto count = static_cast<int> (knobs.size());
        for (int index = 0; index < count; ++index)
        {
            const auto left = juce::roundToInt (
                static_cast<float> (area.getWidth()) * static_cast<float> (index)
                / static_cast<float> (count));
            const auto right = juce::roundToInt (
                static_cast<float> (area.getWidth()) * static_cast<float> (index + 1)
                / static_cast<float> (count));
            knobs[static_cast<std::size_t> (index)]->setBounds (
                area.getX() + left, y, right - left, controlHeight);
        }
    }

private:
    std::vector<UtilityParameterKnob*> knobs;
};

class UtilityOutputMeters final : public juce::Component
{
public:
    UtilityOutputMeters()
    {
        meter.setName ("output_level_meter");
        addAndMakeVisible (meter);
    }

    int getPreferredWidth() const noexcept
    {
        return 42 + 2 + mx::MxLayoutTokens::meterWidth
             + mx::MxLayoutTokens::gap + mx::MxLayoutTokens::meterWidth;
    }

    void setPeaks (float leftPeak, float rightPeak)
    {
        meter.setLevels (leftPeak, rightPeak);
    }

    void resized() override
    {
        meter.setBounds (getLocalBounds());
    }

private:
    StereoLevelMeter meter { StereoLevelMeter::Density::Scope, true };
};

class UtilityControlPanel final : public juce::Component
{
public:
    UtilityControlPanel (UtilityProcessor& processor, mx::MxSkin skin)
        : skin (std::move (skin)),
          stereoPanel ("STEREO"),
          modulationPanel ("MODULATION"),
          gain (utilityParameter (processor, "gain"), "gain", "GAIN",
                mx::MxValuePill::Unit::decibels, -60.0, 24.0,
                [] (float value) { return -60.0 + value * 84.0; },
                [] (double value) { return static_cast<float> ((value + 60.0) / 84.0); }, this->skin),
          width (utilityParameter (processor, "width"), "width", "WIDTH",
                 mx::MxValuePill::Unit::percent, 0.0, 200.0,
                 [] (float value) { return static_cast<double> (value) * 200.0; },
                 [] (double value) { return static_cast<float> (value / 200.0); }, this->skin),
          balance (utilityParameter (processor, "balance"), "balance", "BALANCE",
                   mx::MxValuePill::Unit::percent, -100.0, 100.0,
                   [] (float value) { return static_cast<double> (value) * 200.0 - 100.0; },
                   [] (double value) { return static_cast<float> ((value + 100.0) / 200.0); }, this->skin),
          amount (utilityParameter (processor, "pan_amount"), "pan_amount", "AMOUNT",
                  mx::MxValuePill::Unit::percent, 0.0, 100.0,
                  [] (float value) { return static_cast<double> (value) * 100.0; },
                  [] (double value) { return static_cast<float> (value / 100.0); }, this->skin),
          rate (utilityParameter (processor, "pan_rate"), "pan_rate", "RATE",
                mx::MxValuePill::Unit::hertz, 0.0, 1.0,
                [] (float value) { return static_cast<double> (value); },
                [] (double value) { return static_cast<float> (value); }, this->skin),
          phase (utilityParameter (processor, "pan_phase"), "pan_phase", "PHASE",
                 mx::MxValuePill::Unit::number, 0.0, 360.0,
                 [] (float value) { return static_cast<double> (value) * 360.0; },
                 [] (double value) { return static_cast<float> (value / 360.0); }, this->skin),
          shape (utilityParameter (processor, "pan_shape"), "pan_shape", "SHAPE",
                 mx::MxValuePill::Unit::percent, 0.0, 100.0,
                 [] (float value) { return static_cast<double> (value) * 100.0; },
                 [] (double value) { return static_cast<float> (value / 100.0); }, this->skin)
    {
        stereoPanel.setSkin (this->skin);
        modulationPanel.setSkin (this->skin);
        stereoDivider.setSkin (this->skin);
        modulationDivider.setSkin (this->skin);
        stereoPanel.addAndMakeVisible (stereoGroup);
        modulationPanel.addAndMakeVisible (modulationGroup);
        stereoGroup.addKnob (gain);
        stereoGroup.addKnob (width);
        stereoGroup.addKnob (balance);
        balance.getKnob().setBipolarValueArcVisible (true);
        balance.getKnob().setOriginMarkerVisible (true);
        modulationGroup.addKnob (amount);
        modulationGroup.addKnob (rate);
        modulationGroup.addKnob (phase);
        modulationGroup.addKnob (shape);
        addAndMakeVisible (stereoPanel);
        addAndMakeVisible (modulationPanel);
        addAndMakeVisible (meters);
        addAndMakeVisible (stereoDivider);
        addAndMakeVisible (modulationDivider);
    }

    void refreshParameters()
    {
        for (auto* knob : { &gain, &width, &balance, &amount, &rate, &phase, &shape })
            knob->refresh();
    }

    void setOutputPeaks (float leftPeak, float rightPeak)
    {
        meters.setPeaks (leftPeak, rightPeak);
    }

    void resized() override
    {
        auto area = getLocalBounds();
        area.removeFromRight (mx::MxLayoutTokens::outerMargin);
        const int meterWidth = meters.getPreferredWidth();
        auto meterBounds = area.removeFromRight (meterWidth);
        area.removeFromRight (mx::MxLayoutTokens::gap);
        const int stereoWidth = juce::roundToInt (area.getWidth() * 0.43f);
        auto stereoBounds = area.removeFromLeft (stereoWidth);
        stereoPanel.setBounds (stereoBounds);
        stereoDivider.setBounds (stereoBounds.withY (stereoBounds.getY() + 29)
                                     .withHeight (4).reduced (12, 0));
        area.removeFromLeft (mx::MxLayoutTokens::gap);
        modulationPanel.setBounds (area);
        modulationDivider.setBounds (area.withY (area.getY() + 29)
                                         .withHeight (4).reduced (12, 0));
        meters.setBounds (meterBounds);
    }

private:
    mx::MxSkin skin;
    mx::MxPanel stereoPanel;
    mx::MxPanel modulationPanel;
    mx::MxInsetSection stereoDivider, modulationDivider;
    UtilityKnobGroup stereoGroup, modulationGroup;
    UtilityOutputMeters meters;
    UtilityParameterKnob gain, width, balance, amount, rate, phase, shape;
};

class UtilityFooterControls final : public juce::Component
{
public:
    explicit UtilityFooterControls (UtilityProcessor& processor)
        : channelMode (utilityParameter (processor, "channel_mode")),
          monoParameter (utilityParameter (processor, "mono")),
          phaseParameter (utilityParameter (processor, "invert_phase"))
    {
        const auto skin = mx::MxSkin::current();
        inputLabel.setSkin (skin);
        inputLabel.setTextRole (mx::MxValueField::TextRole::Secondary);
        inputLabel.setTransparentBackground (true);
        inputLabel.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (inputLabel);

        inputMode.setSkin (skin);
        inputMode.addItemList ({ "Stereo", "Left", "Right", "Swap" }, 1);
        inputMode.getComboBox().setTooltip ("Input channel mode");
        inputMode.getComboBox().onChange = [this]
        {
            setParameter (channelMode, static_cast<float> (inputMode.getSelectedId() - 1) / 3.0f);
        };
        inputMode.onDoubleClick = [this]
        {
            resetParameter (channelMode);
            syncFromParameters();
        };
        addAndMakeVisible (inputMode);

        mono.setSkin (skin);
        mono.onStateChange = [this] (bool enabled)
        {
            setParameter (monoParameter, enabled ? 1.0f : 0.0f);
        };
        mono.onDoubleClick = [this]
        {
            resetParameter (monoParameter);
            syncFromParameters();
        };
        addAndMakeVisible (mono);

        invert.setSkin (skin);
        invert.setTooltip ("Invert phase");
        invert.onStateChange = [this] (bool enabled)
        {
            setParameter (phaseParameter, enabled ? 1.0f : 0.0f);
        };
        invert.onDoubleClick = [this]
        {
            resetParameter (phaseParameter);
            syncFromParameters();
        };
        addAndMakeVisible (invert);
        syncFromParameters();
    }

    void syncFromParameters()
    {
        inputMode.setSelectedId (
            static_cast<int> (std::round (channelMode.getValue() * 3.0f)) + 1,
            juce::dontSendNotification);
        mono.setToggleState (monoParameter.getValue() >= 0.5f,
                             juce::dontSendNotification);
        invert.setToggleState (phaseParameter.getValue() >= 0.5f,
                               juce::dontSendNotification);
    }

    void resized() override
    {
        auto row = getLocalBounds().reduced (12, 2);
        constexpr int gap = mx::MxLayoutTokens::gap;
        constexpr int labelWidth = 44;
        const bool compact = row.getWidth() < 500;
        const int comboWidth = compact ? 136 : 150;
        const int monoWidth = compact ? 112 : 116;
        constexpr int invertWidth = 152;
        const int totalWidth = labelWidth + gap + comboWidth + gap
                             + monoWidth + gap + invertWidth;
        row.removeFromLeft (juce::jmax (0, (row.getWidth() - totalWidth) / 2));
        inputLabel.setBounds (row.removeFromLeft (labelWidth));
        row.removeFromLeft (gap);
        inputMode.setBounds (row.removeFromLeft (comboWidth).reduced (0, 1));
        row.removeFromLeft (gap);
        mono.setBounds (row.removeFromLeft (monoWidth));
        row.removeFromLeft (gap);
        invert.setBounds (row.removeFromLeft (invertWidth));
    }

private:
    static void setParameter (juce::AudioProcessorParameter& parameter, float value)
    {
        parameter.beginChangeGesture();
        parameter.setValue (value);
        parameter.endChangeGesture();
    }

    static void resetParameter (juce::AudioProcessorParameter& parameter)
    {
        setParameter (parameter, parameter.getDefaultValue());
    }

    juce::AudioProcessorParameter& channelMode;
    juce::AudioProcessorParameter& monoParameter;
    juce::AudioProcessorParameter& phaseParameter;
    mx::MxValueField inputLabel { "INPUT" };
    mx::MxComboBox inputMode { "channel_mode" };
    mx::MxToggle mono { "MONO" };
    mx::MxToggle invert { "INVERT" };
};

class NativeEffectEditor final : public juce::AudioProcessorEditor,
                                 private juce::Timer
{
public:
    explicit NativeEffectEditor (UtilityProcessor& processor)
        : juce::AudioProcessorEditor (processor),
          utility (processor),
          controls (processor, mx::MxSkin::current()),
          footer (processor)
    {
        const auto skin = mx::MxSkin::current();
        display.setSkin (skin);
        display.setContentPainter ([this] (juce::Graphics& g, juce::Rectangle<float> area)
        {
            drawPanVisualization (g, area, display.getSkin());
        });

        shell.setSizeClass (mx::MxSizeClass::M);
        shell.setDisplayHeightOverride (96);
        shell.setDisplay (&display);
        shell.setBody (controls);
        shell.setFooter (&footer);
        shell.setPresetControlsVisible (false);
        shell.setResetControlVisible (false);
        shell.setSkin (skin);
        addAndMakeVisible (shell);
        setResizable (false, false);
        const auto standardSize = mx::MxPluginShell::sizeForClass (mx::MxSizeClass::M);
        setSize (standardSize.x, standardSize.y);
        startTimerHz (60);
    }

    ~NativeEffectEditor() override { stopTimer(); }

    void resized() override
    {
        shell.setBounds (getLocalBounds());
    }

private:
    void timerCallback() override
    {
        controls.refreshParameters();
        controls.setOutputPeaks (utility.outputPeak (0), utility.outputPeak (1));
        footer.syncFromParameters();
        display.repaint();
    }

    float parameterValue (const juce::String& identifier) const
    {
        for (auto* parameter : utility.getParameters())
            if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
                identified != nullptr && identified->paramID == identifier)
                return parameter->getValue();
        return 0.0f;
    }

    void drawPanVisualization (juce::Graphics& g, juce::Rectangle<float> bounds,
                               const mx::MxSkin& skin)
    {
        const auto waveformHeight = juce::jmin (
            56.0f, juce::jmax (32.0f, bounds.getHeight() - 36.0f));
        auto waveform = bounds.removeFromTop (waveformHeight).reduced (28.0f, 0.0f);
        const float centreY = waveform.getCentreY();
        const float amplitude = std::max (2.0f, waveform.getHeight() * 0.44f);
        g.setColour (skin.meterScale);
        g.drawLine (waveform.getX(), centreY, waveform.getRight(), centreY, 1.0f);

        juce::Path leftPath, rightPath;
        const float amount = parameterValue ("pan_amount");
        const float phaseOffset = parameterValue ("pan_phase")
                                * juce::MathConstants<float>::twoPi;
        const float shape = parameterValue ("pan_shape");
        constexpr int points = 180;
        for (int index = 0; index <= points; ++index)
        {
            const float proportion = static_cast<float> (index) / static_cast<float> (points);
            const float phase = proportion * juce::MathConstants<float>::twoPi
                              + static_cast<float> (utility.modulationPhase());
            const float leftModulation = autoPanWaveform (phase, shape);
            const float rightModulation = autoPanWaveform (phase + phaseOffset, shape);
            const auto x = waveform.getX() + proportion * waveform.getWidth();
            const auto leftY = centreY - leftModulation * amount * amplitude;
            const auto rightY = centreY - rightModulation * amount * amplitude;
            if (index == 0)
            {
                leftPath.startNewSubPath (x, leftY);
                rightPath.startNewSubPath (x, rightY);
            }
            else
            {
                leftPath.lineTo (x, leftY);
                rightPath.lineTo (x, rightY);
            }
        }
        g.setColour (skin.accentStart);
        g.strokePath (leftPath, juce::PathStrokeType (2.0f));
        g.setColour (skin.accentWarning);
        g.strokePath (rightPath, juce::PathStrokeType (2.0f));
        const float phasePosition = static_cast<float> (utility.modulationPhase())
                                  / juce::MathConstants<float>::twoPi;
        const float phaseMarkerX = waveform.getX()
                                 + phasePosition * waveform.getWidth();
        g.setColour (skin.accent);
        g.drawLine (phaseMarkerX, waveform.getY() + 1.0f, phaseMarkerX,
                    waveform.getBottom() - 1.0f, 1.0f);

        auto directionLabels = bounds.removeFromBottom (20.0f);
        const auto panField = directionLabels.reduced (26.0f, 0.0f);
        const float panCentreY = panField.getCentreY();
        g.setColour (skin.meterScale);
        g.drawLine (panField.getX(), panCentreY,
                    panField.getRight(), panCentreY, 2.0f);
        g.drawLine (panField.getCentreX(), panCentreY - 4.0f,
                    panField.getCentreX(), panCentreY + 4.0f, 1.0f);

        const float balance = parameterValue ("balance") * 2.0f - 1.0f;
        const float balanceAngle = (balance + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        const float leftBalanceGain = std::cos (balanceAngle) * juce::MathConstants<float>::sqrt2;
        const float rightBalanceGain = std::sin (balanceAngle) * juce::MathConstants<float>::sqrt2;
        const float currentPhase = static_cast<float> (utility.modulationPhase());
        const float leftModulation = autoPanWaveform (currentPhase, shape);
        const float rightModulation = autoPanWaveform (currentPhase + phaseOffset, shape);
        const float leftGain = leftBalanceGain * (1.0f - amount * 0.5f * (1.0f - leftModulation));
        const float rightGain = rightBalanceGain * (1.0f - amount * 0.5f * (1.0f - rightModulation));
        const float totalGain = leftGain + rightGain;
        const float panPosition = totalGain > 0.000001f
                                ? juce::jlimit (-1.0f, 1.0f, (rightGain - leftGain) / totalGain)
                                : 0.0f;
        const float markerX = panField.getCentreX()
                            + panPosition * panField.getWidth() * 0.5f;
        g.setColour (skin.accent);
        g.fillEllipse (juce::Rectangle<float> (markerX - 4.0f, panCentreY - 4.0f, 8.0f, 8.0f));

        const float labelWidth = directionLabels.getWidth() / 3.0f;
        g.setFont (Fonts::label (mx::MxLayoutTokens::labelFontSize));
        g.setColour (skin.accentStart);
        g.drawText ("L", directionLabels.withWidth (labelWidth).toNearestInt(),
                    juce::Justification::centred);
        g.setColour (skin.accentWarning);
        g.drawText ("R", directionLabels.withX (directionLabels.getX() + labelWidth * 2.0f)
                        .withWidth (directionLabels.getWidth() - labelWidth * 2.0f).toNearestInt(),
                    juce::Justification::centred);
    }

    UtilityProcessor& utility;
    mx::MxGlassDisplay display;
    UtilityControlPanel controls;
    UtilityFooterControls footer;
    mx::MxPluginShell shell { {}, {}, mx::MxSizeClass::M };
};

juce::AudioProcessorEditor* makeNativeEditor (UtilityProcessor& processor)
{
    return new NativeEffectEditor (processor);
}
}

UtilityProcessor::UtilityProcessor()
    : juce::AudioProcessor (BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    addParameter (new EffectParameter ("gain", "Gain", 5.0f / 7.0f, 5.0f / 7.0f,
                                       EffectParameter::Kind::Decibels));
    addParameter (new EffectParameter ("width", "Width", 0.5f, 0.5f,
                                       EffectParameter::Kind::Width));
    addParameter (new EffectParameter ("balance", "Balance", 0.5f, 0.5f,
                                       EffectParameter::Kind::Balance));
    addParameter (new EffectParameter ("channel_mode", "Input", 0.0f, 0.0f,
                                       EffectParameter::Kind::ChannelMode));
    addParameter (new EffectParameter ("mono", "Mono", 0.0f, 0.0f,
                                       EffectParameter::Kind::Toggle));
    addParameter (new EffectParameter ("invert_phase", "Invert Phase", 0.0f, 0.0f,
                                       EffectParameter::Kind::Toggle));
    addParameter (new EffectParameter ("pan_amount", "Amount", 0.0f, 0.0f,
                                       EffectParameter::Kind::Percent));
    addParameter (new EffectParameter ("pan_rate", "Rate", 0.5f, 0.5f,
                                       EffectParameter::Kind::Rate));
    addParameter (new EffectParameter ("pan_phase", "Phase", 0.5f, 0.5f,
                                       EffectParameter::Kind::Degrees));
    addParameter (new EffectParameter ("pan_shape", "Shape", 0.0f, 0.0f,
                                       EffectParameter::Kind::Shape));
    addParameter (new EffectParameter ("bass_mono", "Bass Mono", 0.0f, 0.0f,
                                       EffectParameter::Kind::Toggle));
    addParameter (new EffectParameter ("mute", "Mute", 0.0f, 0.0f,
                                       EffectParameter::Kind::Toggle));
    addParameter (new EffectParameter ("dc", "DC", 0.0f, 0.0f,
                                       EffectParameter::Kind::Toggle));
}

void UtilityProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = std::max (newSampleRate, 1.0);
    std::fill (std::begin (dcPreviousInput), std::end (dcPreviousInput), 0.0f);
    std::fill (std::begin (dcPreviousOutput), std::end (dcPreviousOutput), 0.0f);
    std::fill (std::begin (bassLowpass), std::end (bassLowpass), 0.0f);
    currentLfoPhase.store (0.0, std::memory_order_relaxed);
    for (auto& peak : outputPeaks)
        peak.store (0.0f, std::memory_order_relaxed);
}

void UtilityProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    if (buffer.getNumChannels() < 2)
        return;

    const auto parameterValue = [this] (const juce::String& id)
    {
        for (auto* parameter : getParameters())
            if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
                identified != nullptr && identified->paramID == id)
                return parameter->getValue();
        return 0.0f;
    };

    const float gain = std::pow (10.0f, EffectParameter::decibelsFromNormalized (
                                     parameterValue ("gain")) / 20.0f);
    const float width = parameterValue ("width") * 2.0f;
    const float balance = parameterValue ("balance") * 2.0f - 1.0f;
    const int channelMode = static_cast<int> (std::round (parameterValue ("channel_mode") * 3.0f));
    const bool mono = parameterValue ("mono") >= 0.5f;
    const float phaseSign = parameterValue ("invert_phase") >= 0.5f ? -1.0f : 1.0f;
    const float panAmount = parameterValue ("pan_amount");
    const float panRate = rateFromNormalized (parameterValue ("pan_rate"));
    const float panPhase = parameterValue ("pan_phase") * juce::MathConstants<float>::twoPi;
    const float panShape = parameterValue ("pan_shape");
    const bool bassMonoEnabled = parameterValue ("bass_mono") >= 0.5f;
    const bool muted = parameterValue ("mute") >= 0.5f;
    const bool removeDc = parameterValue ("dc") >= 0.5f;
    const float balanceAngle = (balance + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
    const float leftBalanceGain = std::cos (balanceAngle) * juce::MathConstants<float>::sqrt2;
    const float rightBalanceGain = std::sin (balanceAngle) * juce::MathConstants<float>::sqrt2;
    const float dcCoefficient = std::exp (-juce::MathConstants<float>::twoPi * 10.0f
                                          / static_cast<float> (sampleRate));
    const float bassCoefficient = 1.0f - std::exp (-juce::MathConstants<float>::twoPi
                                                   * 100.0f / static_cast<float> (sampleRate));
    double phase = currentLfoPhase.load (std::memory_order_relaxed);
    float blockPeakLeft = 0.0f;
    float blockPeakRight = 0.0f;
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (1);

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        float l = left[sample];
        float r = right[sample];
        if (channelMode == 1)
            r = l;
        else if (channelMode == 2)
            l = r;
        else if (channelMode == 3)
            std::swap (l, r);

        const float filteredLeft = l - dcPreviousInput[0] + dcCoefficient * dcPreviousOutput[0];
        const float filteredRight = r - dcPreviousInput[1] + dcCoefficient * dcPreviousOutput[1];
        dcPreviousInput[0] = l;
        dcPreviousInput[1] = r;
        dcPreviousOutput[0] = filteredLeft;
        dcPreviousOutput[1] = filteredRight;
        if (removeDc)
        {
            l = filteredLeft;
            r = filteredRight;
        }

        bassLowpass[0] += bassCoefficient * (l - bassLowpass[0]);
        bassLowpass[1] += bassCoefficient * (r - bassLowpass[1]);
        if (bassMonoEnabled)
        {
            const float sharedBass = (bassLowpass[0] + bassLowpass[1]) * 0.5f;
            l += sharedBass - bassLowpass[0];
            r += sharedBass - bassLowpass[1];
        }

        const float mid = (l + r) * 0.5f;
        const float side = (l - r) * 0.5f * width;
        l = mid + side;
        r = mid - side;
        if (mono)
            l = r = mid;

        const float phaseAtSample = static_cast<float> (phase);
        const float leftModulation = autoPanWaveform (phaseAtSample, panShape);
        const float rightModulation = autoPanWaveform (phaseAtSample + panPhase, panShape);
        const float leftAutoPanGain = 1.0f - panAmount * 0.5f * (1.0f - leftModulation);
        const float rightAutoPanGain = 1.0f - panAmount * 0.5f * (1.0f - rightModulation);

        left[sample] = muted ? 0.0f : l * leftBalanceGain * leftAutoPanGain * gain * phaseSign;
        right[sample] = muted ? 0.0f : r * rightBalanceGain * rightAutoPanGain * gain * phaseSign;
        blockPeakLeft = std::max (blockPeakLeft, std::abs (left[sample]));
        blockPeakRight = std::max (blockPeakRight, std::abs (right[sample]));

        phase += juce::MathConstants<double>::twoPi * panRate / sampleRate;
        if (phase >= juce::MathConstants<double>::twoPi)
            phase = std::fmod (phase, juce::MathConstants<double>::twoPi);
    }
    currentLfoPhase.store (phase, std::memory_order_relaxed);
    outputPeaks[0].store (blockPeakLeft, std::memory_order_relaxed);
    outputPeaks[1].store (blockPeakRight, std::memory_order_relaxed);
}

juce::AudioProcessorEditor* UtilityProcessor::createEditor() { return makeNativeEditor (*this); }

AutoPanProcessor::AutoPanProcessor()
    : juce::AudioProcessor (BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    addParameter (new EffectParameter ("rate", "Rate", 0.5f, 0.5f,
                                       EffectParameter::Kind::Rate));
    addParameter (new EffectParameter ("depth", "Depth", 0.5f, 0.5f,
                                       EffectParameter::Kind::Percent));
    addParameter (new EffectParameter ("phase", "Phase", 0.0f, 0.0f,
                                       EffectParameter::Kind::Degrees));
}

void AutoPanProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    if (buffer.getNumChannels() < 2)
        return;
    float rate = 0.05f;
    float depth = 0.5f;
    float offset = 0.0f;
    for (auto* parameter : getParameters())
        if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter))
        {
            if (identified->paramID == "rate")
                rate = UtilityProcessor::rateFromNormalized (parameter->getValue());
            else if (identified->paramID == "depth")
                depth = parameter->getValue();
            else if (identified->paramID == "phase")
                offset = parameter->getValue() * juce::MathConstants<float>::twoPi;
        }
    const double advance = juce::MathConstants<double>::twoPi * rate / std::max (sampleRate, 1.0);
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const float pan = std::sin (static_cast<float> (phase) + static_cast<float> (offset)) * depth;
        buffer.applyGain (0, sample, 1, juce::jlimit (0.0f, 1.0f, 1.0f - pan * 0.5f));
        buffer.applyGain (1, sample, 1, juce::jlimit (0.0f, 1.0f, 1.0f + pan * 0.5f));
        phase += advance;
        if (phase > juce::MathConstants<double>::twoPi)
            phase -= juce::MathConstants<double>::twoPi;
    }
}

juce::AudioProcessorEditor* AutoPanProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor (*this);
}

namespace
{
void storeNativeParameterState (juce::AudioProcessor& processor, juce::MemoryBlock& destination)
{
    juce::XmlElement xml ("NativeEffect");
    xml.setAttribute ("gainRangeVersion", 3);
    xml.setAttribute ("rateRangeVersion", 1);
    for (int index = 0; index < static_cast<int> (processor.getParameters().size()); ++index)
    {
        auto* parameter = processor.getParameters()[static_cast<std::size_t> (index)];
        if (parameter == nullptr)
            continue;
        auto* node = xml.createNewChildElement ("Parameter");
        if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter))
            node->setAttribute ("id", identified->paramID);
        node->setAttribute ("value", static_cast<double> (parameter->getValue()));
    }
    juce::MemoryOutputStream stream;
    xml.writeTo (stream);
    destination.replaceAll (stream.getData(), stream.getDataSize());
}

void restoreNativeParameterState (juce::AudioProcessor& processor, const void* data, int size)
{
    if (data == nullptr || size <= 0)
        return;
    const auto text = juce::String::fromUTF8 (static_cast<const char*> (data), size);
    auto xml = juce::XmlDocument::parse (text);
    if (xml == nullptr || ! xml->hasTagName ("NativeEffect"))
        return;
    const int gainRangeVersion = xml->getIntAttribute ("gainRangeVersion", 0);
    bool containsUnifiedAutoPanParameters = false;
    for (auto* node = xml->getFirstChildElement(); node != nullptr; node = node->getNextElement())
        containsUnifiedAutoPanParameters = containsUnifiedAutoPanParameters
                                        || node->getStringAttribute ("id") == "pan_rate";

    for (auto* node = xml->getFirstChildElement(); node != nullptr; node = node->getNextElement())
    {
        auto id = node->getStringAttribute ("id");
        float value = static_cast<float> (node->getDoubleAttribute ("value", 0.0));
        if (id == "gain")
        {
            if (gainRangeVersion < 2)
                value = (2.0f + value) / 3.0f;
            if (gainRangeVersion < 3)
                value *= 6.0f / 7.0f;
        }
        else if (id == "pan_rate" || id == "rate")
        {
            if (xml->getIntAttribute ("rateRangeVersion", 0) < 1)
                value = UtilityProcessor::migrateLegacyRate (value);
            if (id == "rate" && dynamic_cast<UtilityProcessor*> (&processor) != nullptr)
                id = "pan_rate";
        }
        else if (id == "invert_left" || id == "invert_right")
        {
            id = "invert_phase";
            for (auto* candidate : processor.getParameters())
                if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (candidate);
                    identified != nullptr && identified->paramID == id)
                    value = std::max (value, candidate->getValue());
        }
        else if (id == "width" && ! containsUnifiedAutoPanParameters)
            value *= 0.5f;
        else if (id == "rate")
            id = "pan_rate";
        else if (id == "depth")
        {
            id = "pan_amount";
        }
        else if (id == "phase")
            id = "pan_phase";
        for (int index = 0; index < static_cast<int> (processor.getParameters().size()); ++index)
        {
            auto* parameter = processor.getParameters()[static_cast<std::size_t> (index)];
            auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
            if (identified != nullptr && identified->paramID == id)
            {
                parameter->setValue (value);
                break;
            }
        }
    }
}

template <std::size_t ParameterCount>
void captureABState (juce::AudioProcessor& processor,
                     std::array<std::array<float, ParameterCount>, 2>& states, int active)
{
    const auto parameters = processor.getParameters();
    for (std::size_t index = 0; index < ParameterCount && index < parameters.size(); ++index)
        states[static_cast<std::size_t> (active)][index] =
            parameters[static_cast<int> (index)]->getValue();
}

template <std::size_t ParameterCount>
void initializeABState (juce::AudioProcessor& processor,
                        std::array<std::array<float, ParameterCount>, 2>& states)
{
    const auto parameters = processor.getParameters();
    for (std::size_t index = 0; index < ParameterCount && index < parameters.size(); ++index)
        states[0][index] = states[1][index] = parameters[static_cast<int> (index)]->getValue();
}

template <std::size_t ParameterCount>
void selectABState (juce::AudioProcessor& processor,
                    std::array<std::array<float, ParameterCount>, 2>& states,
                    int& active, int slot)
{
    slot = std::clamp (slot, 0, 1);
    if (slot == active)
        return;
    captureABState (processor, states, active);
    active = slot;
    const auto parameters = processor.getParameters();
    for (std::size_t index = 0; index < ParameterCount && index < parameters.size(); ++index)
    {
        auto* parameter = parameters[static_cast<int> (index)];
        parameter->beginChangeGesture();
        parameter->setValue (states[static_cast<std::size_t> (active)][index]);
        parameter->endChangeGesture();
    }
}

template <std::size_t ParameterCount>
void saveABState (juce::XmlElement& xml,
                  const std::array<std::array<float, ParameterCount>, 2>& states, int active)
{
    xml.setAttribute ("abActive", active);
    for (int slot = 0; slot < 2; ++slot)
        for (std::size_t index = 0; index < ParameterCount; ++index)
            xml.setAttribute ("ab" + juce::String (slot) + "_" + juce::String (static_cast<int> (index)),
                              static_cast<double> (states[static_cast<std::size_t> (slot)][index]));
}

template <std::size_t ParameterCount>
void restoreABState (juce::AudioProcessor& processor, const juce::XmlElement& xml,
                     std::array<std::array<float, ParameterCount>, 2>& states, int& active)
{
    const juce::String firstAttribute = "ab0_0";
    if (! xml.hasAttribute (firstAttribute))
    {
        initializeABState (processor, states);
        active = 0;
        return;
    }

    active = std::clamp (xml.getIntAttribute ("abActive", 0), 0, 1);
    for (int slot = 0; slot < 2; ++slot)
        for (std::size_t index = 0; index < ParameterCount; ++index)
        {
            const auto attribute = "ab" + juce::String (slot) + "_"
                                 + juce::String (static_cast<int> (index));
            states[static_cast<std::size_t> (slot)][index] = static_cast<float> (
                xml.getDoubleAttribute (attribute,
                    states[static_cast<std::size_t> (slot)][index]));
        }

    const auto parameters = processor.getParameters();
    for (std::size_t index = 0; index < ParameterCount && index < parameters.size(); ++index)
        parameters[static_cast<int> (index)]->setValue (
            states[static_cast<std::size_t> (active)][index]);
}
}

void UtilityProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    storeNativeParameterState (*this, destination);
}

void UtilityProcessor::setStateInformation (const void* data, int size)
{
    restoreNativeParameterState (*this, data, size);
}

void AutoPanProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    storeNativeParameterState (*this, destination);
}

void AutoPanProcessor::setStateInformation (const void* data, int size)
{
    restoreNativeParameterState (*this, data, size);
}

namespace
{
class ParameterKnob final : public juce::Component
{
public:
    explicit ParameterKnob (juce::AudioProcessorParameter& parameter,
                             int knobDiameter = nativePluginUi::kKnobStandard)
        : diameter (knobDiameter)
    {
        nativePluginUi::styleParameterLabel (label);
        nativePluginUi::styleParameterValue (value);
        label.setFont (theme::fontOptions (11.5f));
        addAndMakeVisible (label);

        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        nativePluginUi::styleRotarySlider (slider);
        slider.setRange (0.0, 1.0, 0.001);
        slider.onDragStart = [this]
        {
            if (onGestureStarted != nullptr)
                onGestureStarted();
            else if (target != nullptr)
                target->beginChangeGesture();
        };
        slider.onDragEnd = [this]
        {
            if (onGestureEnded != nullptr)
                onGestureEnded();
            else if (target != nullptr)
                target->endChangeGesture();
        };
        slider.onValueChange = [this]
        {
            if (onValueChanged != nullptr)
                onValueChanged (static_cast<float> (slider.getValue()));
            else if (target != nullptr)
                target->setValue (static_cast<float> (slider.getValue()));
        };
        addAndMakeVisible (slider);
        addAndMakeVisible (value);
        setParameter (parameter);
    }

    void setParameter (juce::AudioProcessorParameter& parameter)
    {
        target = &parameter;
        label.setText (target->getName (48), juce::dontSendNotification);
        slider.setName (target->getName (48));
        slider.setDoubleClickReturnValue (true, target->getDefaultValue());
        refresh();
    }

    void refresh()
    {
        if (target != nullptr)
        {
            slider.setValue (target->getValue(), juce::dontSendNotification);
            value.setText (target->getText (target->getValue(), 24),
                           juce::dontSendNotification);
        }
    }

    std::function<void (float)> onValueChanged;
    std::function<void()> onGestureStarted, onGestureEnded;

    void resized() override
    {
        auto area = getLocalBounds();
        label.setBounds (area.removeFromTop (18).reduced (4, 0));
        value.setBounds (area.removeFromBottom (16).reduced (4, 0));
        auto dialArea = area.reduced (6, 0);
        const int dialDiameter = std::min ({ diameter, dialArea.getWidth(), dialArea.getHeight() });
        slider.setBounds (dialArea.withSizeKeepingCentre (dialDiameter, dialDiameter));
    }

private:
    juce::AudioProcessorParameter* target = nullptr;
    juce::Label label, value;
    ThemeKnobSlider slider;
    int diameter;
};

class ParameterStrip final : public juce::Component
{
public:
    explicit ParameterStrip (juce::AudioProcessorParameter& parameter)
        : target (parameter)
    {
        nativePluginUi::styleParameterLabel (label);
        nativePluginUi::styleParameterValue (value);
        label.setFont (Fonts::label (Fonts::TextTokens::controlLabel));
        value.setFont (Fonts::mono (Fonts::TextTokens::valueText));
        label.setJustificationType (juce::Justification::centredLeft);
        value.setJustificationType (juce::Justification::centredRight);
        label.setText (parameter.getName (32), juce::dontSendNotification);
        slider.setSliderStyle (juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRange (0.0, 1.0, 0.001);
        slider.setColour (juce::Slider::trackColourId, nativePluginUi::wellBorder);
        slider.setColour (juce::Slider::thumbColourId, theme::accent());
        slider.setValue (parameter.getValue(), juce::dontSendNotification);
        slider.onDragStart = [this] { target.beginChangeGesture(); };
        slider.onDragEnd = [this] { target.endChangeGesture(); };
        slider.onValueChange = [this]
        {
            target.setValue (static_cast<float> (slider.getValue()));
            refresh();
        };
        addAndMakeVisible (label);
        addAndMakeVisible (value);
        addAndMakeVisible (slider);
        refresh();
    }

    void refresh()
    {
        slider.setValue (target.getValue(), juce::dontSendNotification);
        value.setText (target.getText (target.getValue(), 24), juce::dontSendNotification);
    }

    void resized() override
    {
        auto area = getLocalBounds();
        auto labels = area.removeFromTop (13);
        label.setBounds (labels.removeFromLeft (labels.getWidth() / 2));
        value.setBounds (labels);
        slider.setBounds (area.reduced (0, 2));
    }

private:
    juce::AudioProcessorParameter& target;
    juce::Label label, value;
    juce::Slider slider;
};

struct BiquadCoefficients
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

BiquadCoefficients makePeakingCoefficients (double frequency, double gainDb,
                                             double quality, double rate)
{
    const double safeRate = std::max (rate, 100.0);
    const double omega = juce::MathConstants<double>::twoPi
                       * std::clamp (frequency, 10.0, safeRate * 0.45) / safeRate;
    const double gain = std::pow (10.0, gainDb / 40.0);
    const double alpha = std::sin (omega) / (2.0 * std::clamp (quality, 0.1, 10.0));
    const double a0 = 1.0 + alpha / gain;
    const double cosine = std::cos (omega);
    return {
        (1.0 + alpha * gain) / a0,
        (-2.0 * cosine) / a0,
        (1.0 - alpha * gain) / a0,
        (-2.0 * cosine) / a0,
        (1.0 - alpha / gain) / a0
    };
}

BiquadCoefficients makeLowPassCoefficients (double frequency, double quality, double rate)
{
    const double safeRate = std::max (rate, 100.0);
    const double omega = juce::MathConstants<double>::twoPi
                       * std::clamp (frequency, 10.0, safeRate * 0.45) / safeRate;
    const double cosine = std::cos (omega);
    const double alpha = std::sin (omega) / (2.0 * std::clamp (quality, 0.1, 10.0));
    const double a0 = 1.0 + alpha;
    return { (1.0 - cosine) * 0.5 / a0, (1.0 - cosine) / a0,
             (1.0 - cosine) * 0.5 / a0, -2.0 * cosine / a0,
             (1.0 - alpha) / a0 };
}

BiquadCoefficients makeHighPassCoefficients (double frequency, double quality, double rate)
{
    const double safeRate = std::max (rate, 100.0);
    const double omega = juce::MathConstants<double>::twoPi
                       * std::clamp (frequency, 10.0, safeRate * 0.45) / safeRate;
    const double cosine = std::cos (omega);
    const double alpha = std::sin (omega) / (2.0 * std::clamp (quality, 0.1, 10.0));
    const double a0 = 1.0 + alpha;
    return { (1.0 + cosine) * 0.5 / a0, -(1.0 + cosine) / a0,
             (1.0 + cosine) * 0.5 / a0, -2.0 * cosine / a0,
             (1.0 - alpha) / a0 };
}

std::array<double, 4> butterworthStageQualities (int slope, int& count)
{
    static constexpr std::array<double, 1> twelveDb { 0.70710678 };
    static constexpr std::array<double, 2> twentyFourDb { 0.54119610, 1.30656296 };
    static constexpr std::array<double, 4> fortyEightDb {
        0.50979558, 0.60134489, 0.89997622, 2.56291545
    };
    std::array<double, 4> result {};
    if (slope <= 0)
    {
        count = 1;
        std::copy (twelveDb.begin(), twelveDb.end(), result.begin());
    }
    else if (slope == 1)
    {
        count = 2;
        std::copy (twentyFourDb.begin(), twentyFourDb.end(), result.begin());
    }
    else
    {
        count = 4;
        std::copy (fortyEightDb.begin(), fortyEightDb.end(), result.begin());
    }
    return result;
}

std::array<BiquadCoefficients, 4> makeBandCoefficients (int type, int slope,
    double frequency, double gain, double quality, double rate, int& stageCount)
{
    std::array<BiquadCoefficients, 4> result {};
    if (type == 0)
    {
        stageCount = 1;
        result[0] = makePeakingCoefficients (frequency, gain, quality, rate);
    }
    else if (type == 1 || type == 2)
    {
        stageCount = 1;
        const double safeRate = std::max (rate, 100.0);
        const double omega = juce::MathConstants<double>::twoPi
                          * std::clamp (frequency, 10.0, safeRate * 0.45) / safeRate;
        const double cosine = std::cos (omega);
        const double sine = std::sin (omega);
        const double amplitude = std::pow (10.0, gain / 40.0);
        const double alpha = sine * 0.5 * std::sqrt (2.0);
        const double beta = 2.0 * std::sqrt (amplitude) * alpha;
        const double a0 = type == 1
            ? (amplitude + 1.0) + (amplitude - 1.0) * cosine + beta
            : (amplitude + 1.0) - (amplitude - 1.0) * cosine + beta;
        if (type == 1)
            result[0] = {
                amplitude * ((amplitude + 1.0) - (amplitude - 1.0) * cosine + beta) / a0,
                2.0 * amplitude * ((amplitude - 1.0) - (amplitude + 1.0) * cosine) / a0,
                amplitude * ((amplitude + 1.0) - (amplitude - 1.0) * cosine - beta) / a0,
                -2.0 * ((amplitude - 1.0) + (amplitude + 1.0) * cosine) / a0,
                ((amplitude + 1.0) + (amplitude - 1.0) * cosine - beta) / a0
            };
        else
            result[0] = {
                amplitude * ((amplitude + 1.0) + (amplitude - 1.0) * cosine + beta) / a0,
                -2.0 * amplitude * ((amplitude - 1.0) + (amplitude + 1.0) * cosine) / a0,
                amplitude * ((amplitude + 1.0) + (amplitude - 1.0) * cosine - beta) / a0,
                2.0 * ((amplitude - 1.0) - (amplitude + 1.0) * cosine) / a0,
                ((amplitude + 1.0) - (amplitude - 1.0) * cosine - beta) / a0
            };
    }
    else
    {
        const auto qualities = butterworthStageQualities (slope, stageCount);
        for (int stage = 0; stage < stageCount; ++stage)
            result[static_cast<std::size_t> (stage)] = type == 3
                ? makeHighPassCoefficients (frequency, qualities[static_cast<std::size_t> (stage)], rate)
                : makeLowPassCoefficients (frequency, qualities[static_cast<std::size_t> (stage)], rate);
    }
    return result;
}

double responseDb (const BiquadCoefficients& c, double frequency, double rate)
{
    const double omega = juce::MathConstants<double>::twoPi * frequency / std::max (rate, 100.0);
    const double cosine = std::cos (omega);
    const double sine = std::sin (omega);
    const double cosine2 = std::cos (omega * 2.0);
    const double sine2 = std::sin (omega * 2.0);
    const double numeratorReal = c.b0 + c.b1 * cosine + c.b2 * cosine2;
    const double numeratorImaginary = -c.b1 * sine - c.b2 * sine2;
    const double denominatorReal = 1.0 + c.a1 * cosine + c.a2 * cosine2;
    const double denominatorImaginary = -c.a1 * sine - c.a2 * sine2;
    const double magnitude = std::hypot (numeratorReal, numeratorImaginary)
                           / std::max (std::hypot (denominatorReal, denominatorImaginary), 1.0e-12);
    return 20.0 * std::log10 (std::max (magnitude, 1.0e-12));
}

juce::AudioProcessorParameter* parameterWithId (juce::AudioProcessor& processor,
                                                 const juce::String& id)
{
    for (auto* parameter : processor.getParameters())
        if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
            identified != nullptr && identified->paramID == id)
            return parameter;
    return nullptr;
}

juce::PropertiesFile& compMasterEditorPreferences()
{
    static juce::PropertiesFile preferences ([] {
        juce::PropertiesFile::Options options;
        options.applicationName = "MaXXXtudio";
        options.filenameSuffix = ".comp-master-ui";
        options.folderName = "MaXXXtudio";
        options.osxLibrarySubFolder = "Application Support";
        return options;
    }());
    return preferences;
}

class CompMasterDisplay final : public juce::Component
{
public:
    explicit CompMasterDisplay (CompMasterProcessor& processor)
        : compressor (processor)
    {
        setName ("comp_display");
        vuInput.setName ("comp_vu_input");
        vuOutput.setName ("comp_vu_output");
        vuInput.setTitle ("VU INPUT");
        vuOutput.setTitle ("VU OUTPUT");
        grLeft.setName ("comp_gr_left");
        grRight.setName ("comp_gr_right");
        grLeft.setDbRange (20.0f);
        grRight.setDbRange (20.0f);
        grLeft.setDbScaleVisible (true);
        grRight.setDbScaleVisible (true);
        grLeft.setPeakHoldEnabled (true);
        grRight.setPeakHoldEnabled (true);
        grLabel.setName ("comp_gr_label");
        grLabel.setText ("GAIN REDUCTION", juce::dontSendNotification);
        grLabel.setTextRole (mx::MxValueField::TextRole::Secondary);
        grLabel.setFont (Fonts::label (mx::MxLayoutTokens::labelFontSize));
        grLabel.setJustificationType (juce::Justification::centred);
        grLabel.setTransparentBackground (true);
        grUnit.setName ("comp_gr_unit");
        grUnit.setText ("dB", juce::dontSendNotification);
        grUnit.setTextRole (mx::MxValueField::TextRole::Secondary);
        grUnit.setFont (Fonts::mono (10.0f));
        grUnit.setJustificationType (juce::Justification::centred);
        grUnit.setTransparentBackground (true);
        curveDisplay.setName ("comp_transfer_display");
        curveDisplay.setContentPainter (
            [this] (juce::Graphics& graphics, juce::Rectangle<float> bounds)
            {
                drawTransferCurve (graphics, bounds);
            });
        curveDisplay.onMouseDown = [this] (const juce::MouseEvent& event)
        {
            thresholdFromMouse (event);
        };
        curveDisplay.onMouseDrag = [this] (const juce::MouseEvent& event)
        {
            thresholdFromMouse (event);
        };
        curveDisplay.onMouseUp = [this] (const juce::MouseEvent&)
        {
            if (auto* threshold = compressor.getParameters()[0])
                threshold->endChangeGesture();
            draggingThreshold = false;
        };

        modeButton.setButtonText ("VU | CURVA");
        modeButton.setName ("comp_display_mode");
        modeButton.setPluginStandardStyle (true);
        modeButton.setLavaModePillStyle (true);
        modeButton.setTooltip ("Switch between VU meters and transfer curve");
        modeButton.onClick = [this]
        {
            setMode (mode == DisplayMode::Vu
                     ? DisplayMode::Curve : DisplayMode::Vu);
        };

        addAndMakeVisible (vuInput);
        addAndMakeVisible (vuOutput);
        addAndMakeVisible (grLeft);
        addAndMakeVisible (grRight);
        addAndMakeVisible (grLabel);
        addAndMakeVisible (grUnit);
        addAndMakeVisible (curveDisplay);
        addAndMakeVisible (modeButton);
        const bool curve = compMasterEditorPreferences().getBoolValue (
            "comp_master.display_mode_curve", false);
        setMode (curve ? DisplayMode::Curve : DisplayMode::Vu);
    }

    void setSkin (mx::MxSkin skin)
    {
        vuInput.setSkin (skin);
        vuOutput.setSkin (skin);
        grLeft.setSkin (skin);
        grRight.setSkin (skin);
        grLabel.setSkin (skin);
        grUnit.setSkin (skin);
        curveDisplay.setSkin (skin);
        modeButton.setSkin (skin);
        refresh();
    }

    void refresh()
    {
        const auto reductionDb = compressor.gainReductionDb();
        vuInput.setValue (juce::jmax (compressor.inputPeak (0),
                                      compressor.inputPeak (1)));
        vuOutput.setValue (juce::jmax (compressor.outputPeak (0),
                                       compressor.outputPeak (1)));
        grLeft.setValue (juce::jlimit (0.0f, 1.0f, reductionDb / 20.0f));
        grRight.setValue (juce::jlimit (0.0f, 1.0f, reductionDb / 20.0f));
        curveDisplay.repaint();
    }

    void resized() override
    {
        auto bounds = getLocalBounds();
        const int buttonWidth = juce::jlimit (64, 82, bounds.getWidth() / 7);
        modeButton.setBounds (bounds.getRight() - buttonWidth - 5,
                              bounds.getY() + 4, buttonWidth, 18);

        const bool wide = bounds.getWidth() >= 640;
        const int sideWidth = wide ? juce::jlimit (92, 118, bounds.getWidth() / 5)
                                   : juce::jlimit (72, 96, bounds.getWidth() / 6);
        const int centreWidth = juce::jlimit (78, 112, bounds.getWidth() / 5);
        const int insetY = modeButton.getBottom() - bounds.getY() + 2;
        auto area = bounds.withTrimmedTop (insetY).reduced (4, 3);
        vuInput.setBounds (area.removeFromLeft (sideWidth)
                              .withSizeKeepingCentre (sideWidth,
                                                      juce::jmax (54, area.getHeight())));
        area.removeFromLeft (8);
        auto rightArea = bounds.withTrimmedTop (insetY).reduced (4, 3)
                               .removeFromRight (sideWidth);
        vuOutput.setBounds (rightArea.withSizeKeepingCentre (
            sideWidth, juce::jmax (54, rightArea.getHeight())));
        const int remaining = bounds.getWidth()
                            - (sideWidth * 2 + 16 + centreWidth);
        if (remaining > 0)
        {
            vuInput.setBounds (juce::Rectangle<int> (
                bounds.getX() + 4, bounds.getY() + insetY,
                sideWidth, juce::jmax (54, bounds.getHeight() - insetY - 6)));
            vuOutput.setBounds (juce::Rectangle<int> (
                bounds.getRight() - sideWidth - 4, bounds.getY() + insetY,
                sideWidth, juce::jmax (54, bounds.getHeight() - insetY - 6)));
        }

        const int centreX = bounds.getCentreX() - centreWidth / 2;
        grLeft.setBounds (centreX, bounds.getY() + insetY,
                          centreWidth / 2 - 4,
                          juce::jmax (54, bounds.getHeight() - insetY - 6));
        grRight.setBounds (grLeft.getRight() + 8, grLeft.getY(),
                           centreWidth / 2 - 4, grLeft.getHeight());
        grLabel.setBounds (centreX - 8, grLeft.getY() + 3,
                           centreWidth + 16, 14);
        grUnit.setBounds (centreX, grLeft.getBottom() - 14,
                          centreWidth, 12);
        curveDisplay.setBounds (bounds.withTrimmedTop (insetY).reduced (8, 3));

        vuInput.setVisible (mode == DisplayMode::Vu);
        vuOutput.setVisible (mode == DisplayMode::Vu);
        grLeft.setVisible (mode == DisplayMode::Vu);
        grRight.setVisible (mode == DisplayMode::Vu);
        grLabel.setVisible (mode == DisplayMode::Vu);
        grUnit.setVisible (mode == DisplayMode::Vu);
        curveDisplay.setVisible (mode == DisplayMode::Curve);
    }

private:
    enum class DisplayMode
    {
        Vu,
        Curve
    };

    void setMode (DisplayMode newMode)
    {
        mode = newMode;
        modeButton.setToggleState (mode == DisplayMode::Curve,
                                   juce::dontSendNotification);
        compMasterEditorPreferences().setValue (
            "comp_master.display_mode_curve",
            mode == DisplayMode::Curve);
        compMasterEditorPreferences().saveIfNeeded();
        resized();
        repaint();
    }

    void thresholdFromMouse (const juce::MouseEvent& event)
    {
        if (lastGraphBounds.isEmpty())
            return;

        if (! draggingThreshold)
        {
            if (auto* threshold = compressor.getParameters()[0])
                threshold->beginChangeGesture();
            draggingThreshold = true;
        }

        const float thresholdDb = juce::jlimit (
            -60.0f, 0.0f,
            juce::jmap (static_cast<float> (event.position.x),
                        lastGraphBounds.getX(), lastGraphBounds.getRight(),
                        -60.0f, 0.0f));
        if (auto* threshold = compressor.getParameters()[0])
            threshold->setValueNotifyingHost ((thresholdDb + 60.0f) / 60.0f);
    }

    void drawTransferCurve (juce::Graphics& graphics,
                            juce::Rectangle<float> bounds)
    {
        const auto& skin = curveDisplay.getSkin();
        auto title = bounds.removeFromTop (mx::MxLayoutTokens::controlLabelHeight);
        graphics.setColour (skin.textSecondary);
        graphics.setFont (Fonts::label (mx::MxLayoutTokens::labelFontSize));
        graphics.drawText ("TRANSFER CURVE", title.toNearestInt(),
                           juce::Justification::centredLeft, true);

        bounds = bounds.reduced (10.0f, 3.0f);
        auto labels = bounds.removeFromBottom (
            static_cast<float> (mx::MxLayoutTokens::transferCurveLabelHeight));
        const auto graph = bounds;
        if (graph.getWidth() < 20.0f || graph.getHeight() < 20.0f)
            return;
        lastGraphBounds = graph;

        const auto threshold = compressor.getParameters()[0]->getValue() * 60.0f - 60.0f;
        const auto ratio = 1.0f + compressor.getParameters()[1]->getValue() * 19.0f;
        const auto knee = compressor.getParameters()[4]->getValue() * 24.0f;
        const auto mapPoint = [&graph] (float inputDb, float outputDb)
        {
            return juce::Point<float> (
                graph.getX() + (inputDb + 60.0f) / 60.0f * graph.getWidth(),
                graph.getBottom() - (outputDb + 60.0f) / 60.0f * graph.getHeight());
        };
        const auto outputFor = [threshold, ratio, knee] (float inputDb)
        {
            if (knee <= 0.01f)
                return inputDb <= threshold ? inputDb : threshold + (inputDb - threshold) / ratio;

            const auto lower = threshold - knee * 0.5f;
            const auto upper = threshold + knee * 0.5f;
            if (inputDb <= lower)
                return inputDb;
            if (inputDb >= upper)
                return threshold + (inputDb - threshold) / ratio;

            const auto offset = inputDb - lower;
            return inputDb + (1.0f / ratio - 1.0f) * offset * offset / (2.0f * knee);
        };

        for (const int db : { -60, -40, -20, 0 })
        {
            const auto point = mapPoint (static_cast<float> (db), static_cast<float> (db));
            graphics.setColour (skin.meterScale.withAlpha (
                db == 0 ? 0.42f : 0.22f));
            graphics.drawLine (point.x, graph.getY(), point.x, graph.getBottom(), 1.0f);
            graphics.drawLine (graph.getX(), point.y, graph.getRight(), point.y, 1.0f);
            graphics.setColour (skin.textSecondary);
            graphics.setFont (Fonts::mono (mx::MxLayoutTokens::filterGraphLabelFontSize));
            const auto labelBounds = labels.toNearestInt();
            graphics.drawText (juce::String (db),
                juce::Rectangle<int> (juce::roundToInt (point.x - 13.0f),
                                       labelBounds.getY(), 26, labelBounds.getHeight()),
                juce::Justification::centred, false);
        }

        graphics.setColour (skin.textSecondary.withAlpha (0.55f));
        graphics.drawLine (mapPoint (-60.0f, -60.0f).x, mapPoint (-60.0f, -60.0f).y,
                           mapPoint (0.0f, 0.0f).x, mapPoint (0.0f, 0.0f).y, 1.0f);

        juce::Path curve;
        constexpr int points = 128;
        for (int index = 0; index <= points; ++index)
        {
            const auto inputDb = -60.0f + 60.0f * static_cast<float> (index)
                                           / static_cast<float> (points);
            const auto point = mapPoint (inputDb, outputFor (inputDb));
            if (index == 0)
                curve.startNewSubPath (point);
            else
                curve.lineTo (point);
        }
        auto fill = curve;
        fill.lineTo (graph.getRight(), graph.getBottom());
        fill.lineTo (graph.getX(), graph.getBottom());
        fill.closeSubPath();
        juce::ColourGradient fillGradient (
            skin.accentStart.withAlpha (0.16f), graph.getCentreX(), graph.getY(),
            skin.meterWell.withAlpha (0.0f), graph.getCentreX(), graph.getBottom(), false);
        graphics.setGradientFill (fillGradient);
        graphics.fillPath (fill);

        juce::Path kneeArea;
        if (knee > 0.01f)
        {
            const auto lower = mapPoint (threshold - knee * 0.5f,
                                         outputFor (threshold - knee * 0.5f));
            const auto upper = mapPoint (threshold + knee * 0.5f,
                                         outputFor (threshold + knee * 0.5f));
            kneeArea.addRectangle (juce::jmin (lower.x, upper.x),
                                   graph.getY(),
                                   juce::jmax (1.0f, std::abs (upper.x - lower.x)),
                                   graph.getHeight());
            graphics.setColour (skin.lavaAmberToken.withAlpha (0.07f));
            graphics.fillPath (kneeArea);
        }
        juce::ColourGradient curveGradient (
            skin.accentStart, graph.getX(), graph.getCentreY(),
            skin.accentEnd, graph.getRight(), graph.getCentreY(), false);
        graphics.setGradientFill (curveGradient);
        graphics.strokePath (curve, juce::PathStrokeType (
            mx::MxLayoutTokens::transferCurveStroke));

        const auto thresholdPoint = mapPoint (threshold, outputFor (threshold));
        graphics.setColour (skin.accentWarning);
        graphics.drawVerticalLine (juce::roundToInt (thresholdPoint.x),
                                   graph.getY(), graph.getBottom());
        graphics.fillEllipse (thresholdPoint.x - 4.0f, thresholdPoint.y - 4.0f,
                              8.0f, 8.0f);

        const float inputDb = juce::jlimit (
            -60.0f, 0.0f,
            juce::Decibels::gainToDecibels (
                juce::jmax (compressor.inputPeak (0),
                            compressor.inputPeak (1))));
        const float liveOutputDb = juce::jlimit (
            -60.0f, 0.0f,
            juce::Decibels::gainToDecibels (
                juce::jmax (compressor.outputPeak (0),
                            compressor.outputPeak (1))));
        const auto inputPoint = mapPoint (inputDb,
                                          juce::jlimit (-60.0f, 0.0f,
                                                        outputFor (inputDb)));
        const auto outputPoint = mapPoint (inputDb, liveOutputDb);
        graphics.setColour (skin.lavaCoreToken);
        graphics.fillEllipse (inputPoint.x - 3.0f, inputPoint.y - 3.0f,
                              6.0f, 6.0f);
        graphics.setColour (skin.lavaOrangeToken);
        graphics.drawLine (inputPoint.x, inputPoint.y,
                           outputPoint.x, outputPoint.y, 1.2f);
    }

    CompMasterProcessor& compressor;
    mx::MxVuMeter vuInput, vuOutput;
    mx::MxMeterBar grLeft, grRight;
    mx::MxValueField grLabel, grUnit;
    mx::MxGlassDisplay curveDisplay;
    mx::MxButton modeButton { "VU | CURVA" };
    juce::Rectangle<float> lastGraphBounds;
    DisplayMode mode = DisplayMode::Vu;
    bool draggingThreshold = false;
};

class CompMasterControlRow final : public juce::Component
{
public:
    explicit CompMasterControlRow (CompMasterProcessor& processor)
        : compressor (processor)
    {
        setName ("comp_controls");
        constexpr std::array<int, 8> parameterIndexes { 0, 1, 2, 3, 4, 5, 7, 8 };
        constexpr std::array<const char*, 8> parameterIds {
            "threshold", "ratio", "attack", "release",
            "knee", "makeup", "mix", "output_gain"
        };
        constexpr std::array<const char*, 8> labels {
            "Threshold", "Ratio", "Attack", "Release",
            "Knee", "Makeup", "Mix", "Out Gain"
        };
        constexpr std::array<mx::MxValuePill::Unit, 8> units {
            mx::MxValuePill::Unit::decibels,
            mx::MxValuePill::Unit::number,
            mx::MxValuePill::Unit::milliseconds,
            mx::MxValuePill::Unit::milliseconds,
            mx::MxValuePill::Unit::decibels,
            mx::MxValuePill::Unit::decibels,
            mx::MxValuePill::Unit::percent,
            mx::MxValuePill::Unit::decibels
        };

        for (std::size_t index = 0; index < controls.size(); ++index)
        {
            auto* parameter = compressor.getParameters()[parameterIndexes[index]];
            const auto size = index < 2 ? mx::KnobSize::L : mx::KnobSize::M;
            auto control = std::make_unique<mx::MxLavaKnobControl> (
                parameterIds[index], labels[index], size, units[index], 0.0, 1.0);
            auto& slider = control->getSlider();
            slider.setName (labels[index]);
            slider.setRange (0.0, 1.0, 0.001);
            slider.setDoubleClickReturnValue (true, parameter->getDefaultValue());
            slider.onDragStart = [parameter] { parameter->beginChangeGesture(); };
            slider.onDragEnd = [parameter] { parameter->endChangeGesture(); };
            control->setValueTextOverride ([parameter] (double value)
            {
                return parameter->getText (static_cast<float> (value), 24);
            });
            control->onValueChange = [parameter, sliderPointer = &slider]
            {
                parameter->setValueNotifyingHost (
                    static_cast<float> (sliderPointer->getValue()));
            };
            slider.setValue (parameter->getValue(), juce::dontSendNotification);
            control->refreshValue();
            addAndMakeVisible (*control);
            controls[index] = std::move (control);
        }
    }

    void setSkin (mx::MxSkin skin)
    {
        for (auto& control : controls)
            control->setSkin (skin);
    }

    void refresh()
    {
        constexpr std::array<int, 8> parameterIndexes { 0, 1, 2, 3, 4, 5, 7, 8 };
        for (std::size_t index = 0; index < controls.size(); ++index)
        {
            controls[index]->getSlider().setValue (
                compressor.getParameters()[parameterIndexes[index]]->getValue(),
                juce::dontSendNotification);
            controls[index]->refreshValue();
        }
    }

    void resized() override
    {
        constexpr int largeWidth = 80;
        constexpr int mediumWidth = 72;
        constexpr int controlGap = 3;
        constexpr int contentWidth = largeWidth * 2 + mediumWidth * 6
                                   + controlGap * 7;
        auto x = (getWidth() - contentWidth) / 2;
        for (std::size_t index = 0; index < controls.size(); ++index)
        {
            const auto width = index < 2 ? largeWidth : mediumWidth;
            const auto height = controls[index]->getPreferredHeight();
            controls[index]->setBounds (x, (getHeight() - height) / 2, width, height);
            x += width + controlGap;
        }
    }

private:
    CompMasterProcessor& compressor;
    std::array<std::unique_ptr<mx::MxLavaKnobControl>, 8> controls;
};

class CompMasterEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit CompMasterEditor (CompMasterProcessor& processor)
        : juce::AudioProcessorEditor (processor),
          compressor (processor),
          controls (processor),
          display (processor),
          shell ("COMP MASTER", "COMPRESSOR", mx::MxSizeClass::M)
    {
        const auto skin = mx::MxSkin::current();
        controls.setSkin (skin);
        display.setSkin (skin);
        shell.setSkin (skin);
        shell.setPresetControlsVisible (false);
        shell.setResetControlVisible (false);
        shell.setDisplay (&display);
        shell.setBody (controls);
        addAndMakeVisible (shell);

        setResizable (true, true);
        getConstrainer()->setMinimumSize (520, 300);
        getConstrainer()->setMaximumSize (760, 440);
        const auto size = mx::MxPluginShell::sizeForClass (mx::MxSizeClass::M);
        setSize (size.x, size.y);
        resized();
        startTimerHz (30);
    }

    ~CompMasterEditor() override { stopTimer(); }

    void resized() override
    {
        mx::MxSizeClass sizeClass = mx::MxSizeClass::S;
        if (getWidth() >= 720 && getHeight() >= 410)
            sizeClass = mx::MxSizeClass::L;
        else if (getWidth() >= 600 && getHeight() >= 340)
            sizeClass = mx::MxSizeClass::M;

        shell.setSizeClass (sizeClass);
        shell.setDisplayHeightOverride (
            sizeClass == mx::MxSizeClass::S ? 88
            : sizeClass == mx::MxSizeClass::M ? 120 : 180);
        if (sizeClass == mx::MxSizeClass::L)
            shell.setSideFrameTexture (
                mx::MxAssets::getOriginalImage (mx::Asset::lavaCarbonWeave), 10);
        else
            shell.setSideFrameTexture ({}, 0);
        shell.setBounds (getLocalBounds());
    }

private:
    void timerCallback() override
    {
        controls.refresh();
        display.refresh();
    }

    CompMasterProcessor& compressor;
    CompMasterControlRow controls;
    CompMasterDisplay display;
    mx::MxPluginShell shell;
};

class EqMasterEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit EqMasterEditor (EqMasterProcessor& processor)
        : juce::AudioProcessorEditor (processor), equalizer (processor), fft (11)
    {
        setSize (640, 452);
        setResizable (false, false);
        selectedBands[0] = true;

        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
        {
            auto& button = bandButtons[static_cast<std::size_t> (band)];
            button.setButtonText (juce::String (band + 1));
            nativePluginUi::styleButton (button);
            button.setClickingTogglesState (true);
            button.setRadioGroupId (9814);
            button.setToggleState (band == 0, juce::dontSendNotification);
            button.setTooltip ("Toggle this band; select its graph node to edit");
            button.onClick = [this, band]
            {
                selectedBand = band;
                selectedBands.fill (false);
                if (auto* parameter = bandParameter (band, 0))
                {
                    parameter->beginChangeGesture();
                    const bool active = parameter->getValue() < 0.5f;
                    parameter->setValue (active ? 1.0f : 0.0f);
                    parameter->endChangeGesture();
                    selectedBands[static_cast<std::size_t> (band)] = active;
                }
                refreshSelectedBand();
                refreshBandPads();
                repaint();
            };
            button.onDoubleClick = [this, band] { resetBand (band); };
            addAndMakeVisible (button);
        }

        type.setTextWhenNothingSelected ("Filter");
        type.addItem ("Bell", 1);
        type.addItem ("Low Shelf", 2);
        type.addItem ("High Shelf", 3);
        type.addItem ("HPF", 4);
        type.addItem ("LPF", 5);
        type.onChange = [this] { setSelectedParameter (4, (type.getSelectedId() - 1) / 4.0f); };
        type.onDoubleClick = [this] { resetSelectedParameter (4); };
        addAndMakeVisible (type);

        slope.setTextWhenNothingSelected ("Slope");
        slope.addItem ("12 dB/oct", 1);
        slope.addItem ("24 dB/oct", 2);
        slope.addItem ("48 dB/oct", 3);
        slope.onChange = [this] { setSelectedParameter (5, (slope.getSelectedId() - 1) * 0.5f); };
        slope.onDoubleClick = [this] { resetSelectedParameter (5); };
        nativePluginUi::styleComboBox (type);
        nativePluginUi::styleComboBox (slope);
        addAndMakeVisible (slope);

        channelMode.addItem ("Stereo", 1);
        channelMode.addItem ("Mid", 2);
        channelMode.addItem ("Side", 3);
        channelMode.onChange = [this]
        {
            auto* parameter = parameterWithId (equalizer, "mode");
            if (parameter != nullptr)
            {
                parameter->beginChangeGesture();
                parameter->setValue (static_cast<float> (channelMode.getSelectedId() - 1) * 0.5f);
                parameter->endChangeGesture();
            }
        };
        nativePluginUi::styleComboBox (channelMode);
        addAndMakeVisible (channelMode);

        analyzerMode.addItem ("Analyzer: Pre", 1);
        analyzerMode.addItem ("Analyzer: Post", 2);
        analyzerMode.onChange = [this]
        {
            if (auto* parameter = parameterWithId (equalizer, "analyzer_mode"))
            {
                parameter->beginChangeGesture();
                parameter->setValue (static_cast<float> (analyzerMode.getSelectedId() - 1));
                parameter->endChangeGesture();
            }
        };
        nativePluginUi::styleComboBox (analyzerMode);
        addAndMakeVisible (analyzerMode);

        resetAnalyzerButton.setButtonText ("Reset");
        resetAnalyzerButton.setTooltip ("Reset the spectrum peak hold");
        nativePluginUi::styleButton (resetAnalyzerButton);
        resetAnalyzerButton.onClick = [this]
        {
            equalizer.resetAnalyzer();
            analyzerPeakMagnitudes.fill (0.0f);
            repaint();
        };
        addAndMakeVisible (resetAnalyzerButton);
        preset.addItem ("< Preset >", 1);
        preset.addItem ("Flat", 2);
        preset.addItem ("Smile", 3);
        preset.setSelectedId (2, juce::dontSendNotification);
        nativePluginUi::styleComboBox (preset);
        preset.onChange = [this] { applyPreset (preset.getSelectedId()); };
        addAndMakeVisible (preset);

        bypass.setVisible (false);
        ab.setVisible (false);

        for (int offset = 1; offset <= 3; ++offset)
        {
            auto control = std::make_unique<ParameterKnob> (*selectedParameter (offset));
            addAndMakeVisible (*control);
            controls.push_back (std::move (control));
        }
        controls.front()->onGestureStarted = [this]
        {
            const bool hasSelection = hasEnabledSelection();
            for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
                if (isBandEnabled (band)
                    && (selectedBands[static_cast<std::size_t> (band)]
                        || (! hasSelection && band == selectedBand)))
                    if (auto* frequency = bandParameter (band, 1))
                        frequency->beginChangeGesture();
        };
        controls.front()->onGestureEnded = [this]
        {
            const bool hasSelection = hasEnabledSelection();
            for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
                if (isBandEnabled (band)
                    && (selectedBands[static_cast<std::size_t> (band)]
                        || (! hasSelection && band == selectedBand)))
                    if (auto* frequency = bandParameter (band, 1))
                        frequency->endChangeGesture();
        };
        controls.front()->onValueChanged = [this] (float value)
        {
            setSelectedFrequenciesFromKnob (value);
        };
        refreshSelectedBand();
        refreshBandPads();
        resized();
        startTimerHz (30);
    }

    ~EqMasterEditor() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        nativePluginUi::drawChassis (g, getLocalBounds());
        nativePluginUi::drawHeader (g, { 12, 8, 200, 32 }, "EQ MASTER", "8-BAND EQUALIZER");
        nativePluginUi::drawWell (g, graphBounds.toNearestInt());
        drawResponseGraph (g, graphBounds.reduced (4.0f, 4.0f).withTrimmedBottom (14.0f));
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (16);
        preset.setBounds (getWidth() - 136, 10, 120, 26);
        area.removeFromTop (40);
        graphBounds = area.removeFromTop (188).toFloat();
        area.removeFromTop (8);
        auto leftColumn = area.removeFromLeft (250);
        area.removeFromLeft (12);
        auto rightColumn = area;

        leftColumn.removeFromTop (16);
        auto selectors = leftColumn.removeFromTop (24);
        constexpr int bandGap = 4;
        const int buttonWidth = (selectors.getWidth()
                                 - bandGap * (EqMasterProcessor::bandCount - 1))
                              / EqMasterProcessor::bandCount;
        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
        {
            const int x = selectors.getX() + band * (buttonWidth + bandGap);
            const int width = band + 1 == EqMasterProcessor::bandCount
                ? selectors.getRight() - x : buttonWidth;
            bandButtons[static_cast<std::size_t> (band)].setBounds (
                x, selectors.getY(), width, selectors.getHeight());
        }
        leftColumn.removeFromTop (6);
        auto filterRow = leftColumn.removeFromTop (24);
        type.setBounds (filterRow.removeFromLeft (122));
        filterRow.removeFromLeft (6);
        slope.setBounds (filterRow.removeFromLeft (122));
        leftColumn.removeFromTop (6);
        auto modeRow = leftColumn.removeFromTop (24);
        channelMode.setBounds (modeRow.removeFromLeft (72));
        modeRow.removeFromLeft (4);
        analyzerMode.setBounds (modeRow.removeFromLeft (120));
        modeRow.removeFromLeft (6);
        resetAnalyzerButton.setBounds (modeRow.removeFromLeft (48));

        auto knobsArea = rightColumn.withHeight (108).withY (
            rightColumn.getY() + (rightColumn.getHeight() - 108) / 2);
        const int knobCellWidth = knobsArea.getWidth() / 3;
        for (std::size_t index = 0; index < controls.size(); ++index)
        {
            const auto cell = knobsArea.withX (knobsArea.getX()
                + static_cast<int> (index) * knobCellWidth)
                .withWidth (index == 2 ? knobsArea.getRight()
                    - (knobsArea.getX() + static_cast<int> (index) * knobCellWidth)
                    : knobCellWidth);
            controls[index]->setBounds (cell.reduced (4, 0));
        }
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        const auto graph = responseGraphBounds();
        if (! graph.contains (event.position))
            return;

        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
            if (! isBandEnabled (band))
                selectedBands[static_cast<std::size_t> (band)] = false;

        const auto point = event.position;
        float nearestDistance = 18.0f;
        int nearestBand = -1;
        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
        {
            if (! isBandEnabled (band))
                continue;
            const auto frequency = parameterPhysicalValue (band, 1);
            const auto typeIndex = std::clamp (static_cast<int> (std::round (
                parameterWithId (equalizer, "band" + juce::String (band + 1)
                                 + "_type")->getValue() * 4.0f)), 0, 4);
            const auto gain = typeIndex <= 2 ? parameterPhysicalValue (band, 2) : 0.0;
            const auto x = graphXForFrequency (graph, frequency);
            const auto y = graphYForGain (graph, gain);
            const float distance = point.getDistanceFrom (juce::Point<float> (x, y));
            if (distance < nearestDistance)
            {
                nearestDistance = distance;
                nearestBand = band;
            }
        }
        if (nearestBand < 0)
        {
            marqueeFrom = point;
            marqueeTo = point;
            selectingMarquee = true;
            if (! event.mods.isShiftDown())
                selectedBands.fill (false);
            return;
        }

        if (event.mods.isShiftDown())
        {
            selectedBands[static_cast<std::size_t> (nearestBand)] =
                ! selectedBands[static_cast<std::size_t> (nearestBand)];
        }
        else if (! selectedBands[static_cast<std::size_t> (nearestBand)])
        {
            selectedBands.fill (false);
            selectedBands[static_cast<std::size_t> (nearestBand)] = true;
        }

        selectedBand = nearestBand;
        int selectedCount = 0;
        for (const bool selected : selectedBands)
            if (selected)
                ++selectedCount;
        if (selectedCount == 1)
            bandButtons[static_cast<std::size_t> (selectedBand)].setToggleState (
                true, juce::dontSendNotification);
        refreshSelectedBand();
        draggingNode = true;
        dragStart = point;
        dragStartFrequency.fill (0.0f);
        dragStartGain.fill (0.0f);
        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
            if (selectedBands[static_cast<std::size_t> (band)])
            {
                if (! isBandEnabled (band))
                    continue;
                dragStartFrequency[static_cast<std::size_t> (band)] =
                    static_cast<float> (parameterPhysicalValue (band, 1));
                dragStartGain[static_cast<std::size_t> (band)] =
                    static_cast<float> (parameterPhysicalValue (band, 2));
                if (auto* frequency = bandParameter (band, 1))
                    frequency->beginChangeGesture();
                if (auto* gain = bandParameter (band, 2))
                    gain->beginChangeGesture();
            }
        updateSelectedNodes (point, graph);
    }

    void mouseDrag (const juce::MouseEvent& event) override
    {
        const auto graph = responseGraphBounds();
        if (selectingMarquee)
        {
            marqueeTo = event.position;
            updateMarqueeSelection (graph);
            repaint();
        }
        else if (draggingNode)
            updateSelectedNodes (event.position, graph);
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (draggingNode)
        {
            for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
                if (selectedBands[static_cast<std::size_t> (band)])
                {
                    if (! isBandEnabled (band))
                        continue;
                    if (auto* frequency = bandParameter (band, 1))
                        frequency->endChangeGesture();
                    if (auto* gain = bandParameter (band, 2))
                        gain->endChangeGesture();
                }
        }
        draggingNode = false;
        selectingMarquee = false;
        marqueeFrom = {};
        marqueeTo = {};
        repaint();
    }

private:
    juce::Rectangle<float> marqueeRectangle() const
    {
        return juce::Rectangle<float>::leftTopRightBottom (
            std::min (marqueeFrom.x, marqueeTo.x),
            std::min (marqueeFrom.y, marqueeTo.y),
            std::max (marqueeFrom.x, marqueeTo.x),
            std::max (marqueeFrom.y, marqueeTo.y));
    }

    void updateMarqueeSelection (juce::Rectangle<float> graph)
    {
        const auto rectangle = marqueeRectangle();
        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
        {
            if (! isBandEnabled (band))
            {
                selectedBands[static_cast<std::size_t> (band)] = false;
                continue;
            }
            const auto frequency = parameterPhysicalValue (band, 1);
            const auto typeIndex = std::clamp (static_cast<int> (std::round (
                parameterWithId (equalizer, "band" + juce::String (band + 1)
                                 + "_type")->getValue() * 4.0f)), 0, 4);
            const auto gain = typeIndex <= 2 ? parameterPhysicalValue (band, 2) : 0.0;
            const juce::Point<float> point (
                graphXForFrequency (graph, frequency), graphYForGain (graph, gain));
            selectedBands[static_cast<std::size_t> (band)] = rectangle.contains (point);
        }
        int firstSelected = -1;
        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
            if (selectedBands[static_cast<std::size_t> (band)])
            {
                firstSelected = band;
                break;
            }
        if (firstSelected >= 0)
        {
            selectedBand = firstSelected;
            refreshSelectedBand();
        }
    }

    juce::AudioProcessorParameter* selectedParameter (int offset) const
    {
        return bandParameter (selectedBand, offset);
    }

    bool isBandEnabled (int band) const
    {
        const auto* parameter = bandParameter (band, 0);
        return parameter != nullptr && parameter->getValue() >= 0.5f;
    }

    bool hasEnabledSelection() const
    {
        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
            if (selectedBands[static_cast<std::size_t> (band)] && isBandEnabled (band))
                return true;
        return false;
    }

    double parameterPhysicalValue (int band, int offset) const
    {
        const auto id = "band" + juce::String (band + 1) + "_"
                      + (offset == 1 ? "frequency" : offset == 2 ? "gain" : "quality");
        if (auto* parameter = parameterWithId (equalizer, id))
        {
            const auto value = parameter->getValue();
            if (offset == 1)
                return 20.0 * std::pow (1000.0, value);
            if (offset == 2)
                return value * 36.0 - 18.0;
            return 0.1 * std::pow (100.0, value);
        }
        return 0.0;
    }

    void refreshSelectedBand()
    {
        const int filterType = currentFilterType();
        for (std::size_t index = 0; index < controls.size(); ++index)
        {
            if (auto* parameter = selectedParameter (static_cast<int> (index) + 1))
                controls[index]->setParameter (*parameter);
            controls[index]->setVisible (index != 1 || filterType <= 2);
            controls[index]->refresh();
        }
        type.setSelectedId (filterType + 1, juce::dontSendNotification);
        slope.setSelectedId (static_cast<int> (std::round (
            selectedParameter (5)->getValue() * 2.0f)) + 1, juce::dontSendNotification);
        slope.setEnabled (filterType >= 3);
    }

    void refreshBandPads()
    {
        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
        {
            const auto number = juce::String (band + 1);
            auto& button = bandButtons[static_cast<std::size_t> (band)];
            const auto text = isBandEnabled (band) ? number : number + " OFF";
            if (button.getButtonText() != text)
                button.setButtonText (text);
        }
    }

    void setSelectedFrequenciesFromKnob (float normalizedFrequency)
    {
        const double targetFrequency = 20.0 * std::pow (1000.0,
            static_cast<double> (normalizedFrequency));
        const double currentFrequency = parameterPhysicalValue (selectedBand, 1);
        if (currentFrequency <= 0.0)
            return;

        const double ratio = targetFrequency / currentFrequency;
        const bool hasEnabledBands = hasEnabledSelection();
        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
        {
            if (! isBandEnabled (band)
                || (! selectedBands[static_cast<std::size_t> (band)]
                    && (hasEnabledBands || band != selectedBand)))
                continue;
            const double frequency = juce::jlimit (
                20.0, 20000.0, parameterPhysicalValue (band, 1) * ratio);
            if (auto* parameter = bandParameter (band, 1))
                parameter->setValue (static_cast<float> (
                    std::log (frequency / 20.0) / std::log (1000.0)));
        }
        refreshSelectedBand();
        repaint();
    }

    int currentFilterType() const
    {
        return std::clamp (static_cast<int> (std::round (
            selectedParameter (4)->getValue() * 4.0f)), 0, 4);
    }

    void setSelectedParameter (int offset, float value)
    {
        if (auto* parameter = selectedParameter (offset))
        {
            parameter->beginChangeGesture();
            parameter->setValue (value);
            parameter->endChangeGesture();
            refreshSelectedBand();
            repaint();
        }
    }

    void resetSelectedParameter (int offset)
    {
        if (auto* parameter = selectedParameter (offset))
            setSelectedParameter (offset, parameter->getDefaultValue());
    }

    void resetBand (int band)
    {
        for (int offset = 0; offset < 6; ++offset)
            if (auto* parameter = bandParameter (band, offset))
            {
                parameter->beginChangeGesture();
                parameter->setValue (parameter->getDefaultValue());
                parameter->endChangeGesture();
            }
        if (selectedBand == band)
            refreshSelectedBand();
        refreshBandPads();
        repaint();
    }

    juce::AudioProcessorParameter* bandParameter (int band, int offset) const
    {
        static constexpr std::array<const char*, 6> suffixes {
            "enabled", "frequency", "gain", "quality", "type", "slope"
        };
        return parameterWithId (equalizer,
            "band" + juce::String (band + 1) + "_" + suffixes[static_cast<std::size_t> (offset)]);
    }

    juce::Rectangle<float> responseGraphBounds() const
    {
        return graphBounds;
    }

    static float graphXForFrequency (juce::Rectangle<float> graph, double frequency)
    {
        const double normalized = std::log (std::clamp (frequency, 20.0, 20000.0) / 20.0)
                                / std::log (1000.0);
        return graph.getX() + static_cast<float> (normalized) * graph.getWidth();
    }

    static float graphYForGain (juce::Rectangle<float> graph, double gain)
    {
        return graph.getCentreY() - static_cast<float> (gain / 12.0) * graph.getHeight() * 0.5f;
    }

    void updateSelectedNode (juce::Point<float> point, juce::Rectangle<float> graph)
    {
        const float x = juce::jlimit (graph.getX(), graph.getRight(), point.x);
        const float y = juce::jlimit (graph.getY(), graph.getBottom(), point.y);
        const float normalizedFrequency = (x - graph.getX()) / graph.getWidth();
        const float frequency = 20.0f * std::pow (1000.0f, normalizedFrequency);
        if (auto* parameter = selectedParameter (1))
            parameter->setValue (static_cast<float> (
                std::log (frequency / 20.0f) / std::log (1000.0f)));
        const int filterType = std::clamp (static_cast<int> (std::round (
            selectedParameter (4)->getValue() * 4.0f)), 0, 4);
        if (filterType <= 2)
        {
            const float gain = (graph.getCentreY() - y) / (graph.getHeight() * 0.5f) * 12.0f;
            if (auto* parameter = selectedParameter (2))
                parameter->setValue ((gain + 18.0f) / 36.0f);
        }
        for (auto& control : controls)
            control->refresh();
        repaint();
    }

    void updateSelectedNodes (juce::Point<float> point, juce::Rectangle<float> graph)
    {
        const float deltaX = (point.x - dragStart.x) / graph.getWidth();
        const float deltaY = (point.y - dragStart.y) / (graph.getHeight() * 0.5f);
        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
        {
            if (! selectedBands[static_cast<std::size_t> (band)] || ! isBandEnabled (band))
                continue;

            const double initialFrequency = juce::jlimit (
                20.0, 20000.0,
                static_cast<double> (dragStartFrequency[static_cast<std::size_t> (band)]));
            const double frequency = juce::jlimit (
                20.0, 20000.0,
                initialFrequency * std::pow (1000.0, deltaX));
            if (auto* frequencyParameter = bandParameter (band, 1))
                frequencyParameter->setValue (static_cast<float> (
                    std::log (frequency / 20.0) / std::log (1000.0)));

            if (currentFilterType() <= 2)
            {
                const float gain = juce::jlimit (
                    -12.0f, 12.0f,
                    dragStartGain[static_cast<std::size_t> (band)] - deltaY * 12.0f);
                if (auto* gainParameter = bandParameter (band, 2))
                    gainParameter->setValue ((gain + 18.0f) / 36.0f);
            }
        }
        refreshSelectedBand();
        for (auto& control : controls)
            control->refresh();
        repaint();
    }

    void drawResponseGraph (juce::Graphics& g, juce::Rectangle<float> graph)
    {
        g.setColour (nativePluginUi::well);
        g.fillRoundedRectangle (graph, 5.0f);
        g.setColour (nativePluginUi::wellBorder);
        g.drawRoundedRectangle (graph.reduced (0.5f), 5.0f, 1.0f);

        constexpr std::array<double, 10> frequencies {
            20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0
        };
        for (const auto frequency : frequencies)
        {
            const auto x = graphXForFrequency (graph, frequency);
            g.setColour (theme::border().withAlpha (0.42f));
            g.drawVerticalLine (juce::roundToInt (x), graph.getY(), graph.getBottom());
            g.setColour (theme::textDim());
            g.setFont (Fonts::mono (Fonts::TextTokens::valueText));
            const auto label = frequency >= 1000.0
                ? juce::String (frequency / 1000.0, frequency >= 10000.0 ? 0 : 1) + "k"
                : juce::String (static_cast<int> (frequency));
            g.drawText (label,             juce::Rectangle<float> (x - 20.0f, graph.getBottom() - 17.0f,
                                           40.0f, 14.0f),
                        juce::Justification::centred);
        }
        for (int db = -12; db <= 12; db += 6)
        {
            const auto y = graphYForGain (graph, db);
            g.setColour (db == 0 ? theme::textDim().withAlpha (0.8f)
                                 : theme::border().withAlpha (0.42f));
            g.drawHorizontalLine (juce::roundToInt (y), graph.getX(), graph.getRight());
            g.setColour (theme::textDim());
            g.setFont (Fonts::mono (Fonts::TextTokens::valueText));
            g.drawText (juce::String (db),
                        juce::Rectangle<int> (juce::roundToInt (graph.getX() + 2.0f),
                                               juce::roundToInt (y - 7.0f), 28, 14),
                        juce::Justification::centredLeft);
        }

        juce::Path response;
        constexpr int points = 240;
        for (int point = 0; point <= points; ++point)
        {
            const double frequency = 20.0 * std::pow (1000.0, static_cast<double> (point) / points);
            double totalGain = 0.0;
            for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
            {
                auto* enabledParameter = parameterWithId (
                    equalizer, "band" + juce::String (band + 1) + "_enabled");
                if (enabledParameter == nullptr || enabledParameter->getValue() < 0.5f)
                    continue;
                const double centre = parameterPhysicalValue (band, 1);
                const double gain = parameterPhysicalValue (band, 2);
                const double quality = parameterPhysicalValue (band, 3);
                const int typeIndex = std::clamp (static_cast<int> (std::round (
                    parameterWithId (equalizer, "band" + juce::String (band + 1)
                                     + "_type")->getValue() * 4.0f)), 0, 4);
                const int slopeIndex = std::clamp (static_cast<int> (std::round (
                    parameterWithId (equalizer, "band" + juce::String (band + 1)
                                     + "_slope")->getValue() * 2.0f)), 0, 2);
                if (typeIndex <= 2 && std::abs (gain) < 0.001)
                    continue;
                int stageCount = 0;
                const auto stages = makeBandCoefficients (typeIndex, slopeIndex, centre, gain,
                    quality, equalizer.getSampleRate(), stageCount);
                for (int stage = 0; stage < stageCount; ++stage)
                    totalGain += responseDb (stages[static_cast<std::size_t> (stage)], frequency,
                                             equalizer.getSampleRate());
            }
            const float x = graph.getX() + graph.getWidth()
                          * static_cast<float> (point) / static_cast<float> (points);
            const float y = graphYForGain (graph, juce::jlimit (-12.0, 12.0, totalGain));
            if (point == 0)
                response.startNewSubPath (x, y);
            else
                response.lineTo (x, y);
        }
        g.setColour (theme::accent());
        drawAnalyzer (g, graph);
        g.strokePath (response, juce::PathStrokeType (2.0f));

        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
        {
            if (! isBandEnabled (band))
                continue;
            const auto frequency = parameterPhysicalValue (band, 1);
            const auto* filterType = parameterWithId (
                equalizer, "band" + juce::String (band + 1) + "_type");
            const auto gain = filterType != nullptr
                && static_cast<int> (std::round (filterType->getValue() * 4.0f)) <= 2
                ? parameterPhysicalValue (band, 2) : 0.0;
            const auto centre = juce::Point<float> (
                graphXForFrequency (graph, frequency), graphYForGain (graph, gain));
            const bool isSelected = selectedBands[static_cast<std::size_t> (band)];
            static const std::array<juce::Colour, EqMasterProcessor::bandCount> nodeColours {
                juce::Colour (0xfff06c6c), juce::Colour (0xfff09b5f),
                juce::Colour (0xffe3c85b), juce::Colour (0xff8fc86b),
                juce::Colour (0xff53c8a4), juce::Colour (0xff58b9dc),
                juce::Colour (0xff7d8fe6), juce::Colour (0xffbd7fd4)
            };
            g.setColour (nodeColours[static_cast<std::size_t> (band)]);
            g.fillEllipse (juce::Rectangle<float> (centre.x - (isSelected ? 6.0f : 4.0f),
                                                   centre.y - (isSelected ? 6.0f : 4.0f),
                                                   isSelected ? 12.0f : 8.0f,
                                                   isSelected ? 12.0f : 8.0f));
            if (isSelected)
            {
                g.setColour (theme::text().withAlpha (0.85f));
                g.drawEllipse (juce::Rectangle<float> (centre.x - 9.0f, centre.y - 9.0f, 18.0f, 18.0f), 1.5f);
            }
            g.setColour (theme::text());
            g.setFont (Fonts::mono (Fonts::TextTokens::valueText));
            g.drawText (juce::String (band + 1),
                        juce::Rectangle<int> (juce::roundToInt (centre.x + 5.0f),
                                               juce::roundToInt (centre.y - 17.0f), 18, 14),
                        juce::Justification::centred);
        }
        if (selectingMarquee)
        {
            g.setColour (theme::accent().withAlpha (0.12f));
            g.fillRect (marqueeRectangle());
            g.setColour (theme::accent());
            g.drawRect (marqueeRectangle(), 1.0f);
        }
    }

    void applyPreset (int presetId)
    {
        if (presetId <= 1)
            return;
        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
        {
            const auto prefix = "band" + juce::String (band + 1) + "_";
            const bool enabledBand = presetId == 3 && (band == 0 || band == 7);
            if (auto* enabledParameter = parameterWithId (equalizer, prefix + "enabled"))
                enabledParameter->setValue (enabledBand ? 1.0f : 0.0f);
            if (auto* typeParameter = parameterWithId (equalizer, prefix + "type"))
                typeParameter->setValue (presetId == 3 ? (band == 0 ? 0.25f : 0.5f) : 0.0f);
            if (auto* gainParameter = parameterWithId (equalizer, prefix + "gain"))
                gainParameter->setValue (presetId == 3
                    ? (band == 0 ? 0.62f : 0.38f) : 0.5f);
        }
        selectedBand = 0;
        selectedBands.fill (false);
        selectedBands[0] = true;
        refreshSelectedBand();
        repaint();
    }

    void timerCallback() override
    {
        refreshSelectedBand();
        refreshBandPads();
        if (auto* mode = parameterWithId (equalizer, "mode"))
            channelMode.setSelectedId (static_cast<int> (std::round (mode->getValue() * 2.0f)) + 1,
                                       juce::dontSendNotification);
        if (auto* analyzer = parameterWithId (equalizer, "analyzer_mode"))
            analyzerMode.setSelectedId (static_cast<int> (std::round (analyzer->getValue())) + 1,
                                        juce::dontSendNotification);
        bypass.setVisible (false);
        ab.setVisible (false);
        updateAnalyzer();
        repaint();
    }

    void updateAnalyzer()
    {
        const bool postEq = parameterWithId (equalizer, "analyzer_mode")->getValue() >= 0.5f;
        const int count = equalizer.copyAnalyzerSnapshot (
            postEq, analyzerSamples.data(), static_cast<int> (analyzerSamples.size()));
        fftData.fill (0.0f);
        const int start = static_cast<int> (analyzerSamples.size()) - count;
        for (int index = 0; index < count; ++index)
        {
            const int position = start + index;
            const float window = 0.5f - 0.5f * std::cos (
                juce::MathConstants<float>::twoPi * static_cast<float> (position)
                / static_cast<float> (EqMasterProcessor::analyzerBufferSize - 1));
            fftData[static_cast<std::size_t> (position)] =
                analyzerSamples[static_cast<std::size_t> (index)] * window;
        }
        fft.performFrequencyOnlyForwardTransform (fftData.data());
        for (int bin = 0; bin <= EqMasterProcessor::analyzerBufferSize / 2; ++bin)
        {
            const auto index = static_cast<std::size_t> (bin);
            analyzerMagnitudes[index] =
                fftData[static_cast<std::size_t> (bin)]
                / static_cast<float> (EqMasterProcessor::analyzerBufferSize / 2);
            analyzerPeakMagnitudes[index] = std::max (
                analyzerMagnitudes[index], analyzerPeakMagnitudes[index] * 0.995f);
        }
    }

    void drawAnalyzer (juce::Graphics& g, juce::Rectangle<float> graph)
    {
        auto* mode = parameterWithId (equalizer, "mode");
        const int modeIndex = mode != nullptr
            ? std::clamp (static_cast<int> (std::round (mode->getValue() * 2.0f)), 0, 2)
            : 0;
        const juce::Colour analyzerColour = modeIndex == 1
            ? theme::cyan()
            : modeIndex == 2
                ? theme::magenta()
                : theme::accent();
        juce::Path path;
        juce::Path peakPath;
        constexpr int points = 240;
        const double rate = std::max (equalizer.getSampleRate(), 1.0);
        for (int point = 0; point <= points; ++point)
        {
            const double frequency = 20.0 * std::pow (
                1000.0, static_cast<double> (point) / points);
            const int bin = std::clamp (juce::roundToInt (
                frequency * EqMasterProcessor::analyzerBufferSize / rate),
                0, EqMasterProcessor::analyzerBufferSize / 2);
            const float magnitude = analyzerMagnitudes[static_cast<std::size_t> (bin)];
            const float db = juce::Decibels::gainToDecibels (magnitude, -90.0f);
            const float normalized = juce::jlimit (0.0f, 1.0f, (db + 90.0f) / 90.0f);
            const float x = graph.getX() + graph.getWidth()
                          * static_cast<float> (point) / static_cast<float> (points);
            const float y = graph.getBottom() - normalized * graph.getHeight();
            if (point == 0)
            {
                path.startNewSubPath (x, y);
                peakPath.startNewSubPath (x, y);
            }
            else
            {
                path.lineTo (x, y);
                const int peakBin = std::clamp (juce::roundToInt (
                    frequency * EqMasterProcessor::analyzerBufferSize / rate),
                    0, EqMasterProcessor::analyzerBufferSize / 2);
                const float peakDb = juce::Decibels::gainToDecibels (
                    analyzerPeakMagnitudes[static_cast<std::size_t> (peakBin)], -90.0f);
                const float peakNormalized = juce::jlimit (0.0f, 1.0f, (peakDb + 90.0f) / 90.0f);
                peakPath.lineTo (x, graph.getBottom() - peakNormalized * graph.getHeight());
            }
        }
        g.setColour (analyzerColour.withAlpha (0.18f));
        auto filled = path;
        filled.lineTo (graph.getRight(), graph.getBottom());
        filled.lineTo (graph.getX(), graph.getBottom());
        filled.closeSubPath();
        g.fillPath (filled);
        g.setColour (analyzerColour.withAlpha (0.75f));
        g.strokePath (path, juce::PathStrokeType (1.0f));
        g.setColour (theme::warning().withAlpha (0.7f));
        g.strokePath (peakPath, juce::PathStrokeType (1.0f));
    }

    EqMasterProcessor& equalizer;
    std::array<ParameterButton, EqMasterProcessor::bandCount> bandButtons;
    juce::ComboBox preset;
    ParameterComboBox type, slope;
    juce::ComboBox channelMode, analyzerMode;
    juce::TextButton bypass, ab, resetAnalyzerButton;
    juce::dsp::FFT fft;
    std::array<float, EqMasterProcessor::analyzerBufferSize * 2> fftData {};
    std::array<float, EqMasterProcessor::analyzerBufferSize> analyzerSamples {};
    std::array<float, EqMasterProcessor::analyzerBufferSize / 2 + 1> analyzerMagnitudes {};
    std::array<float, EqMasterProcessor::analyzerBufferSize / 2 + 1> analyzerPeakMagnitudes {};
    std::vector<std::unique_ptr<ParameterKnob>> controls;
    juce::Rectangle<float> graphBounds;
    int selectedBand = 0;
    bool draggingNode = false;
    bool selectingMarquee = false;
    juce::Point<float> marqueeFrom, marqueeTo, dragStart;
    std::array<bool, EqMasterProcessor::bandCount> selectedBands {};
    std::array<float, EqMasterProcessor::bandCount> dragStartFrequency {};
    std::array<float, EqMasterProcessor::bandCount> dragStartGain {};
};
}

CompMasterProcessor::CompMasterProcessor()
    : juce::AudioProcessor (BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
    , scopeMinimums (std::make_unique<std::atomic<float>[]> (scopeBufferSize))
    , scopeMaximums (std::make_unique<std::atomic<float>[]> (scopeBufferSize))
    , scopeGainReductions (std::make_unique<std::atomic<float>[]> (scopeBufferSize))
{
    addParameter (new EffectParameter ("threshold", "Threshold", 1.0f, 1.0f,
                                       EffectParameter::Kind::Threshold));
    addParameter (new EffectParameter ("ratio", "Ratio", 3.0f / 19.0f, 3.0f / 19.0f,
                                       EffectParameter::Kind::Ratio));
    addParameter (new EffectParameter ("attack", "Attack",
        std::log (10.0f / 0.1f) / std::log (2000.0f),
        std::log (10.0f / 0.1f) / std::log (2000.0f), EffectParameter::Kind::Attack));
    addParameter (new EffectParameter ("release", "Release",
        std::log (100.0f) / std::log (1000.0f),
        std::log (100.0f) / std::log (1000.0f), EffectParameter::Kind::Release));
    addParameter (new EffectParameter ("knee", "Knee", 0.25f, 0.25f,
                                       EffectParameter::Kind::Knee));
    addParameter (new EffectParameter ("makeup", "Makeup", 0.0f, 0.0f,
                                       EffectParameter::Kind::Makeup));
    addParameter (new EffectParameter ("bypass", "Bypass", 0.0f, 0.0f,
                                       EffectParameter::Kind::Toggle));
    addParameter (new EffectParameter ("mix", "Mix", 0.5f, 0.5f,
                                       EffectParameter::Kind::Percent));
    addParameter (new EffectParameter ("output_gain", "Out Gain", 0.5f, 0.5f,
                                       EffectParameter::Kind::OutputGain));
    for (int index = 0; index < scopeBufferSize; ++index)
    {
        scopeMinimums[static_cast<std::size_t> (index)].store (0.0f);
        scopeMaximums[static_cast<std::size_t> (index)].store (0.0f);
        scopeGainReductions[static_cast<std::size_t> (index)].store (0.0f);
    }
    initializeABState (*this, abState);
}

void CompMasterProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = std::max (newSampleRate, 1.0);
    scopeDivider = std::max (1, static_cast<int> (sampleRate / 120.0));
    scopeCounter = 0;
    scopeWritePosition.store (0, std::memory_order_relaxed);
    scopeAvailable.store (0, std::memory_order_relaxed);
    envelope = 0.0f;
    scopeMinimum = std::numeric_limits<float>::max();
    scopeMaximum = std::numeric_limits<float>::lowest();
    scopeGainReduction = 0.0f;
    scopeResetCompleted.store (scopeResetRequested.load (std::memory_order_relaxed),
                               std::memory_order_release);
    gainReduction.store (0.0f, std::memory_order_relaxed);
    outputPeakHoldValue.store (0.0f, std::memory_order_relaxed);
    for (auto& peak : outputPeaks)
        peak.store (0.0f, std::memory_order_relaxed);
    for (auto& peak : inputPeaks)
        peak.store (0.0f, std::memory_order_relaxed);
    for (auto& rms : inputRmsValues)
        rms.store (0.0f, std::memory_order_relaxed);
    for (auto& rms : outputRmsValues)
        rms.store (0.0f, std::memory_order_relaxed);
}

void CompMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    auto input = getBusBuffer (buffer, true, 0);
    auto output = getBusBuffer (buffer, false, 0);
    if (input.getNumChannels() == 0 || output.getNumChannels() == 0)
        return;

    const auto resetGeneration = scopeResetRequested.load (std::memory_order_acquire);
    if (resetGeneration != scopeResetCompleted.load (std::memory_order_relaxed))
    {
        scopeCounter = 0;
        scopeMinimum = std::numeric_limits<float>::max();
        scopeMaximum = std::numeric_limits<float>::lowest();
        scopeGainReduction = 0.0f;
        scopeWritePosition.store (0, std::memory_order_relaxed);
        scopeAvailable.store (0, std::memory_order_relaxed);
        scopeResetCompleted.store (resetGeneration, std::memory_order_release);
    }

    const auto parameters = getParameters();
    const float thresholdDb = parameters[0]->getValue() * 60.0f - 60.0f;
    const float ratio = 1.0f + parameters[1]->getValue() * 19.0f;
    const float attackMs = 0.1f * std::pow (2000.0f, parameters[2]->getValue());
    const float releaseMs = std::pow (1000.0f, parameters[3]->getValue());
    const float kneeDb = parameters[4]->getValue() * 24.0f;
    const float makeupDb = parameters[5]->getValue() * 24.0f;
    const bool bypass = parameters[6]->getValue() >= 0.5f;
    const float mix = parameters[7]->getValue();
    const float outputGain = juce::Decibels::decibelsToGain (
        parameters[8]->getValue() * 48.0f - 24.0f);
    const float attackCoefficient = std::exp (-1.0f / (static_cast<float> (sampleRate)
                                                    * attackMs * 0.001f));
    const float releaseCoefficient = std::exp (-1.0f / (static_cast<float> (sampleRate)
                                                     * releaseMs * 0.001f));
    float blockPeakLeft = 0.0f, blockPeakRight = 0.0f, blockReduction = 0.0f;
    const auto* inputLeft = input.getReadPointer (0);
    const auto* inputRight = input.getNumChannels() > 1 ? input.getReadPointer (1) : inputLeft;
    auto* outputLeft = output.getWritePointer (0);
    auto* outputRight = output.getNumChannels() > 1 ? output.getWritePointer (1) : outputLeft;
    const bool captureScope = std::max (input.getMagnitude (0, 0, input.getNumSamples()),
        input.getNumChannels() > 1 ? input.getMagnitude (1, 0, input.getNumSamples()) : 0.0f) > 1.0e-6f;
    float blockInputPeakLeft = 0.0f, blockInputPeakRight = 0.0f;
    float blockInputRmsLeft = 0.0f, blockInputRmsRight = 0.0f;
    float blockOutputRmsLeft = 0.0f, blockOutputRmsRight = 0.0f;

    for (int sample = 0; sample < input.getNumSamples(); ++sample)
    {
        const float dryLeft = inputLeft[sample];
        const float dryRight = inputRight[sample];
        blockInputPeakLeft = std::max (blockInputPeakLeft, std::abs (dryLeft));
        blockInputPeakRight = std::max (blockInputPeakRight, std::abs (dryRight));
        blockInputRmsLeft += dryLeft * dryLeft;
        blockInputRmsRight += dryRight * dryRight;
        float detectorLeft = dryLeft;
        float detectorRight = dryRight;
        const float detector = std::max (std::abs (detectorLeft), std::abs (detectorRight));
        const float coefficient = detector > envelope ? attackCoefficient : releaseCoefficient;
        envelope = coefficient * envelope + (1.0f - coefficient) * detector;
        const float levelDb = juce::Decibels::gainToDecibels (std::max (envelope, 1.0e-9f));
        float reductionDb = 0.0f;
        if (kneeDb > 0.0f && levelDb > thresholdDb - kneeDb * 0.5f
            && levelDb < thresholdDb + kneeDb * 0.5f)
        {
            const float distance = levelDb - thresholdDb + kneeDb * 0.5f;
            reductionDb = (1.0f / ratio - 1.0f) * distance * distance / (2.0f * kneeDb);
        }
        else if (levelDb >= thresholdDb + kneeDb * 0.5f)
        {
            reductionDb = (thresholdDb - levelDb) * (1.0f - 1.0f / ratio);
        }
        blockReduction = std::max (blockReduction, -reductionDb);
        const float gain = bypass ? 1.0f
            : juce::Decibels::decibelsToGain (reductionDb + makeupDb);
        const float blendedGain = 1.0f + (gain - 1.0f) * mix;
        outputLeft[sample] = dryLeft * blendedGain * outputGain;
        if (output.getNumChannels() > 1)
            outputRight[sample] = dryRight * blendedGain * outputGain;

        blockPeakLeft = std::max (blockPeakLeft, std::abs (outputLeft[sample]));
        blockPeakRight = std::max (blockPeakRight, std::abs (output.getNumChannels() > 1
                                                              ? outputRight[sample] : outputLeft[sample]));
        blockOutputRmsLeft += outputLeft[sample] * outputLeft[sample];
        blockOutputRmsRight += (output.getNumChannels() > 1
                              ? outputRight[sample] : outputLeft[sample])
                             * (output.getNumChannels() > 1
                              ? outputRight[sample] : outputLeft[sample]);
        if (captureScope)
        {
            scopeMinimum = std::min (scopeMinimum, std::min (outputLeft[sample], outputRight[sample]));
            scopeMaximum = std::max (scopeMaximum, std::max (outputLeft[sample], outputRight[sample]));
            scopeGainReduction = std::max (scopeGainReduction, -reductionDb);
            if (++scopeCounter >= scopeDivider)
            {
                scopeCounter = 0;
                const int position = scopeWritePosition.load (std::memory_order_relaxed);
                scopeMinimums[static_cast<std::size_t> (position)].store (scopeMinimum,
                                                                           std::memory_order_relaxed);
                scopeMaximums[static_cast<std::size_t> (position)].store (scopeMaximum,
                                                                           std::memory_order_relaxed);
                scopeGainReductions[static_cast<std::size_t> (position)].store (scopeGainReduction,
                                                                                 std::memory_order_relaxed);
                const int next = (position + 1) % scopeBufferSize;
                scopeWritePosition.store (next, std::memory_order_release);
                scopeAvailable.store (std::min (scopeBufferSize,
                    scopeAvailable.load (std::memory_order_relaxed) + 1), std::memory_order_release);
                scopeMinimum = std::numeric_limits<float>::max();
                scopeMaximum = std::numeric_limits<float>::lowest();
                scopeGainReduction = 0.0f;
            }
        }
    }

    inputPeaks[0].store (std::max (blockInputPeakLeft,
        inputPeaks[0].load (std::memory_order_relaxed) * 0.92f), std::memory_order_relaxed);
    inputPeaks[1].store (std::max (blockInputPeakRight,
        inputPeaks[1].load (std::memory_order_relaxed) * 0.92f), std::memory_order_relaxed);
    outputPeaks[0].store (std::max (blockPeakLeft,
        outputPeaks[0].load (std::memory_order_relaxed) * 0.92f), std::memory_order_relaxed);
    outputPeaks[1].store (std::max (blockPeakRight,
        outputPeaks[1].load (std::memory_order_relaxed) * 0.92f), std::memory_order_relaxed);
    const float sampleCount = static_cast<float> (
        juce::jmax (1, input.getNumSamples()));
    inputRmsValues[0].store (std::sqrt (blockInputRmsLeft / sampleCount),
                             std::memory_order_relaxed);
    inputRmsValues[1].store (std::sqrt (blockInputRmsRight / sampleCount),
                             std::memory_order_relaxed);
    outputRmsValues[0].store (std::sqrt (blockOutputRmsLeft / sampleCount),
                              std::memory_order_relaxed);
    outputRmsValues[1].store (std::sqrt (blockOutputRmsRight / sampleCount),
                              std::memory_order_relaxed);
    const float blockPeak = std::max (blockPeakLeft, blockPeakRight);
    float peakHold = outputPeakHoldValue.load (std::memory_order_relaxed);
    while (blockPeak > peakHold
           && ! outputPeakHoldValue.compare_exchange_weak (
               peakHold, blockPeak, std::memory_order_relaxed))
    {
    }
    gainReduction.store (blockReduction, std::memory_order_relaxed);
}

void CompMasterProcessor::resetVisualization()
{
    scopeResetRequested.fetch_add (1, std::memory_order_acq_rel);
    outputPeakHoldValue.store (0.0f, std::memory_order_relaxed);
}

int CompMasterProcessor::copyScopeSnapshot (ScopeColumn* destination, int capacity) const
{
    if (destination == nullptr || capacity <= 0)
        return 0;
    const auto resetGeneration = scopeResetRequested.load (std::memory_order_acquire);
    if (resetGeneration != scopeResetCompleted.load (std::memory_order_acquire))
        return 0;
    const int count = std::min (capacity, scopeAvailable.load (std::memory_order_acquire));
    const int writePosition = scopeWritePosition.load (std::memory_order_acquire);
    const int start = (writePosition - count + scopeBufferSize) % scopeBufferSize;
    for (int index = 0; index < count; ++index)
    {
        const int position = (start + index) % scopeBufferSize;
        destination[index] = {
            scopeMinimums[static_cast<std::size_t> (position)].load (std::memory_order_relaxed),
            scopeMaximums[static_cast<std::size_t> (position)].load (std::memory_order_relaxed),
            scopeGainReductions[static_cast<std::size_t> (position)].load (std::memory_order_relaxed)
        };
    }
    return resetGeneration == scopeResetRequested.load (std::memory_order_acquire)
        && resetGeneration == scopeResetCompleted.load (std::memory_order_acquire)
        ? count : 0;
}

float CompMasterProcessor::inputPeak (int channel) const
{
    return inputPeaks[static_cast<std::size_t> (std::clamp (channel, 0, 1))]
        .load (std::memory_order_relaxed);
}

float CompMasterProcessor::outputPeak (int channel) const
{
    return outputPeaks[static_cast<std::size_t> (std::clamp (channel, 0, 1))]
        .load (std::memory_order_relaxed);
}

float CompMasterProcessor::inputRms (int channel) const
{
    return inputRmsValues[static_cast<std::size_t> (std::clamp (channel, 0, 1))]
        .load (std::memory_order_relaxed);
}

float CompMasterProcessor::outputRms (int channel) const
{
    return outputRmsValues[static_cast<std::size_t> (std::clamp (channel, 0, 1))]
        .load (std::memory_order_relaxed);
}

juce::AudioProcessorEditor* CompMasterProcessor::createEditor()
{
    return new CompMasterEditor (*this);
}

void CompMasterProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    captureABState (*this, abState, activeAB);
    storeNativeParameterState (*this, destination);
    auto xml = juce::XmlDocument::parse (juce::String::fromUTF8 (
        static_cast<const char*> (destination.getData()), static_cast<int> (destination.getSize())));
    if (xml != nullptr)
    {
        saveABState (*xml, abState, activeAB);
        juce::MemoryOutputStream stream;
        xml->writeTo (stream);
        destination.replaceAll (stream.getData(), stream.getDataSize());
    }
}

void CompMasterProcessor::setStateInformation (const void* data, int size)
{
    restoreNativeParameterState (*this, data, size);
    if (data != nullptr && size > 0)
    {
        auto xml = juce::XmlDocument::parse (juce::String::fromUTF8 (
            static_cast<const char*> (data), size));
        if (xml != nullptr)
        {
            restoreABState (*this, *xml, abState, activeAB);
        }
    }
}

void CompMasterProcessor::selectABState (int slot)
{
    ::selectABState (*this, abState, activeAB, slot);
}


EqMasterProcessor::EqMasterProcessor()
    : juce::AudioProcessor (BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    constexpr std::array<float, bandCount> initialFrequencies {
        60.0f, 150.0f, 350.0f, 800.0f, 1800.0f, 4000.0f, 8000.0f, 14000.0f
    };
    for (int band = 0; band < bandCount; ++band)
    {
        const auto prefix = "band" + juce::String (band + 1) + "_";
        const float normalizedFrequency = std::log (initialFrequencies[static_cast<std::size_t> (band)] / 20.0f)
                                        / std::log (1000.0f);
        addParameter (new EffectParameter (prefix + "enabled", "Band Enabled", 1.0f, 1.0f,
                                           EffectParameter::Kind::Toggle));
        addParameter (new EffectParameter (prefix + "frequency", "Frequency",
                                           normalizedFrequency, normalizedFrequency,
                                           EffectParameter::Kind::Frequency));
        addParameter (new EffectParameter (prefix + "gain", "Gain", 0.5f, 0.5f,
                                           EffectParameter::Kind::EqGain));
        addParameter (new EffectParameter (prefix + "quality", "Q", 0.5f, 0.5f,
                                           EffectParameter::Kind::Quality));
        addParameter (new EffectParameter (prefix + "type", "Filter Type", 0.0f, 0.0f,
                                           EffectParameter::Kind::FilterType));
        addParameter (new EffectParameter (prefix + "slope", "Slope", 0.0f, 0.0f,
                                           EffectParameter::Kind::FilterSlope));
    }
    addParameter (new EffectParameter ("mode", "Processing Mode", 0.0f, 0.0f,
                                       EffectParameter::Kind::MidSide));
    addParameter (new EffectParameter ("bypass", "Bypass", 0.0f, 0.0f,
                                       EffectParameter::Kind::Toggle));
    addParameter (new EffectParameter ("analyzer_mode", "Analyzer", 0.0f, 0.0f,
                                       EffectParameter::Kind::Toggle));
    initializeABState (*this, abState);
}

void EqMasterProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = std::max (newSampleRate, 1.0);
    states = {};
    lastFilterTypes.fill (-1);
    lastFilterSlopes.fill (-1);
    analyzerWritePosition.store (0, std::memory_order_relaxed);
    for (auto& sample : analyzerPre)
        sample.store (0.0f, std::memory_order_relaxed);
    for (auto& sample : analyzerPost)
        sample.store (0.0f, std::memory_order_relaxed);
}

void EqMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    std::array<std::array<BiquadCoefficients, 4>, bandCount> coefficients {};
    std::array<int, bandCount> stageCounts {};
    std::array<bool, bandCount> enabledBands {};
    const auto parameters = getParameters();
    const int mode = std::clamp (static_cast<int> (std::round (
        parameters[bandCount * 6]->getValue() * 2.0f)), 0, 2);
    const bool bypass = parameters[bandCount * 6 + 1]->getValue() >= 0.5f;
    for (int band = 0; band < bandCount; ++band)
    {
        const int offset = band * 6;
        enabledBands[static_cast<std::size_t> (band)] = parameters[offset]->getValue() >= 0.5f;
        const double frequency = 20.0 * std::pow (1000.0, parameters[offset + 1]->getValue());
        const double gain = parameters[offset + 2]->getValue() * 36.0 - 18.0;
        const double quality = 0.1 * std::pow (100.0, parameters[offset + 3]->getValue());
        const int type = std::clamp (static_cast<int> (std::round (
            parameters[offset + 4]->getValue() * 4.0f)), 0, 4);
        const int slope = std::clamp (static_cast<int> (std::round (
            parameters[offset + 5]->getValue() * 2.0f)), 0, 2);
        if (type != lastFilterTypes[static_cast<std::size_t> (band)]
            || slope != lastFilterSlopes[static_cast<std::size_t> (band)])
        {
            states[static_cast<std::size_t> (band)] = {};
            lastFilterTypes[static_cast<std::size_t> (band)] = type;
            lastFilterSlopes[static_cast<std::size_t> (band)] = slope;
        }
        coefficients[static_cast<std::size_t> (band)] = makeBandCoefficients (
            type, slope, frequency, gain, quality, sampleRate,
            stageCounts[static_cast<std::size_t> (band)]);
        enabledBands[static_cast<std::size_t> (band)] = enabledBands[static_cast<std::size_t> (band)]
            && (type > 2 || std::abs (gain) > 0.0001);
    }

    if (buffer.getNumChannels() == 0)
        return;

    auto processChannel = [&] (double value, int channel)
    {
        for (int band = 0; band < bandCount; ++band)
        {
            if (! enabledBands[static_cast<std::size_t> (band)])
                continue;
            for (int stage = 0; stage < stageCounts[static_cast<std::size_t> (band)]; ++stage)
            {
                const auto& c = coefficients[static_cast<std::size_t> (band)]
                                              [static_cast<std::size_t> (stage)];
                auto& state = states[static_cast<std::size_t> (band)]
                                     [static_cast<std::size_t> (stage)]
                                     [static_cast<std::size_t> (channel)];
                const double output = c.b0 * value + c.b1 * state.x1 + c.b2 * state.x2
                                    - c.a1 * state.y1 - c.a2 * state.y2;
                state.x2 = state.x1;
                state.x1 = value;
                state.y2 = state.y1;
                state.y1 = output;
                value = output;
            }
        }
        return value;
    };

    const int channels = std::min (2, buffer.getNumChannels());
    auto* left = buffer.getWritePointer (0);
    auto* right = channels > 1 ? buffer.getWritePointer (1) : left;
    int writePosition = analyzerWritePosition.load (std::memory_order_relaxed);
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const double inputLeft = left[sample];
        const double inputRight = channels > 1 ? right[sample] : inputLeft;
        const float preEq = static_cast<float> (mode == 0 ? inputLeft
            : mode == 1 ? (inputLeft + inputRight) * 0.5
                        : (inputLeft - inputRight) * 0.5);
        double outputLeft = inputLeft;
        double outputRight = inputRight;
        if (! bypass)
        {
            if (mode == 0)
            {
                outputLeft = processChannel (inputLeft, 0);
                outputRight = channels > 1 ? processChannel (inputRight, 1) : outputLeft;
            }
            else
            {
                double mid = (inputLeft + inputRight) * 0.5;
                double side = (inputLeft - inputRight) * 0.5;
                if (mode == 1)
                    mid = processChannel (mid, 0);
                else
                    side = processChannel (side, 1);
                outputLeft = mid + side;
                outputRight = mid - side;
            }
        }
        left[sample] = static_cast<float> (outputLeft);
        if (channels > 1)
            right[sample] = static_cast<float> (outputRight);
        analyzerPre[static_cast<std::size_t> (writePosition)].store (preEq,
                                                                     std::memory_order_relaxed);
        analyzerPost[static_cast<std::size_t> (writePosition)].store (
            static_cast<float> (mode == 0 ? outputLeft
                : mode == 1 ? (outputLeft + outputRight) * 0.5
                            : (outputLeft - outputRight) * 0.5),
            std::memory_order_relaxed);
        writePosition = (writePosition + 1) % analyzerBufferSize;
    }
    analyzerWritePosition.store (writePosition, std::memory_order_release);
}

int EqMasterProcessor::copyAnalyzerSnapshot (bool postEq, float* destination, int capacity) const
{
    if (destination == nullptr || capacity <= 0)
        return 0;
    const int count = std::min (capacity, analyzerBufferSize);
    const int writePosition = analyzerWritePosition.load (std::memory_order_acquire);
    const int start = (writePosition - count + analyzerBufferSize) % analyzerBufferSize;
    const auto& source = postEq ? analyzerPost : analyzerPre;
    for (int index = 0; index < count; ++index)
        destination[index] = source[static_cast<std::size_t> (
            (start + index) % analyzerBufferSize)].load (std::memory_order_relaxed);
    return count;
}

void EqMasterProcessor::resetAnalyzer()
{
    analyzerWritePosition.store (0, std::memory_order_release);
    for (auto& sample : analyzerPre)
        sample.store (0.0f, std::memory_order_relaxed);
    for (auto& sample : analyzerPost)
        sample.store (0.0f, std::memory_order_relaxed);
}

juce::AudioProcessorEditor* EqMasterProcessor::createEditor()
{
    return new EqMasterEditor (*this);
}

void EqMasterProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    captureABState (*this, abState, activeAB);
    storeNativeParameterState (*this, destination);
    auto xml = juce::XmlDocument::parse (juce::String::fromUTF8 (
        static_cast<const char*> (destination.getData()), static_cast<int> (destination.getSize())));
    if (xml != nullptr)
    {
        saveABState (*xml, abState, activeAB);
        juce::MemoryOutputStream stream;
        xml->writeTo (stream);
        destination.replaceAll (stream.getData(), stream.getDataSize());
    }
}

void EqMasterProcessor::setStateInformation (const void* data, int size)
{
    restoreNativeParameterState (*this, data, size);
    if (data != nullptr && size > 0)
    {
        auto xml = juce::XmlDocument::parse (juce::String::fromUTF8 (
            static_cast<const char*> (data), size));
        if (xml != nullptr)
            restoreABState (*this, *xml, abState, activeAB);
    }
}

void EqMasterProcessor::selectABState (int slot)
{
    ::selectABState (*this, abState, activeAB, slot);
}

std::unique_ptr<juce::AudioProcessor> createNativeAudioEffectProcessor (
    const juce::String& identifier)
{
    if (identifier == UtilityProcessor::pluginIdentifier)
        return std::make_unique<UtilityProcessor>();
    if (identifier == PanMasterProcessor::pluginIdentifier)
        return std::make_unique<PanMasterProcessor>();
    if (identifier == HarmonicMasterProcessor::pluginIdentifier)
        return std::make_unique<HarmonicMasterProcessor>();
    if (identifier == CompMasterProcessor::pluginIdentifier)
        return std::make_unique<CompMasterProcessor>();
    if (identifier == ChainMasterProcessor::pluginIdentifier)
        return std::make_unique<ChainMasterProcessor>();
    if (identifier == ChorusMasterProcessor::pluginIdentifier)
        return std::make_unique<ChorusMasterProcessor>();
    if (identifier == EqMasterProcessor::pluginIdentifier)
        return std::make_unique<EqMasterProcessor>();
    if (identifier == DelayMasterProcessor::pluginIdentifier)
        return std::make_unique<DelayMasterProcessor>();
    if (identifier == EchoMasterProcessor::pluginIdentifier)
        return std::make_unique<EchoMasterProcessor>();
    if (identifier == ScopeMasterProcessor::pluginIdentifier)
        return std::make_unique<ScopeMasterProcessor>();
    if (identifier == FilterMasterProcessor::pluginIdentifier)
        return std::make_unique<FilterMasterProcessor>();
    return {};
}

juce::PluginDescription createNativeAudioEffectDescription (
    const juce::String& identifier, const juce::AudioProcessor& processor)
{
    juce::PluginDescription description;
    description.name = processor.getName();
    description.descriptiveName = description.name;
    description.pluginFormatName = nativePadEffectFormatName;
    description.category = "Effect";
    description.manufacturerName = "MaXXXtudio";
    description.version = "1";
    description.fileOrIdentifier = identifier;
    description.uniqueId = identifier.hashCode();
    description.numInputChannels = processor.getTotalNumInputChannels();
    description.numOutputChannels = processor.getTotalNumOutputChannels();
    return description;
}
