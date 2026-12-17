#include "NativeEffectProcessors.h"
#include "CompStage2aDisplay.h"
#include "NativePluginUi.h"
#include "HarmonicMasterProcessor.h"
#include "ChorusMasterProcessor.h"
#include "DelayMasterProcessor.h"
#include "EchoMasterProcessor.h"
#include "ReverbMasterProcessor.h"
#include "ScopeMasterProcessor.h"
#include "FilterMasterProcessor.h"
#include "MxComboBox.h"
#include "MxAssets.h"
#include "MxButton.h"
#include "MxEqBandButtonAccent.h"
#include "MxEqSpectrum.h"
#include "MxGlassDisplay.h"
#include "MxGrRing.h"
#include "MxKnob.h"
#include "MxLavaKnobControl.h"
#include "MxLayoutTokens.h"
#include "MxMeterBar.h"
#include "MxPanel.h"
#include "MxPluginShell.h"
#include "MxABStateHelper.h"
#include "MxPresetController.h"
#include "MxPresetManager.h"
#include "MxSkinManager.h"
#include "NativePluginPresets.h"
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
#include <chrono>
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
    void setSkin (const mx::MxSkin& newSkin) { knob.setSkin (newSkin); }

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

    void setSkin (const mx::MxSkin& skin)
    {
        for (auto* knob : knobs)
            knob->setSkin (skin);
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

    void setSkin (mx::MxSkin newSkin)
    {
        skin = newSkin;
        stereoPanel.setSkin (skin);
        modulationPanel.setSkin (skin);
        stereoDivider.setSkin (skin);
        modulationDivider.setSkin (skin);
        stereoGroup.setSkin (skin);
        modulationGroup.setSkin (skin);
        repaint();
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

    void setSkin (const mx::MxSkin& skin)
    {
        inputLabel.setSkin (skin);
        inputMode.setSkin (mx::MxSkin (skin));
        mono.setSkin (skin);
        invert.setSkin (skin);
        repaint();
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
                                 private juce::Timer,
                                 private juce::ChangeListener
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
        shell.setPresetControlsVisible (true);
        shell.setResetControlVisible (false);
        shell.setABControlVisible (true);
        abState.initialise (utility);
        shell.onABToggled = [this] (bool toB)
        {
            abState.swapTo (utility, toB);
            controls.refreshParameters();
            footer.syncFromParameters();
            display.repaint();
        };
        shell.setSkin (skin);
        std::vector<mx::MxFactoryPreset> presets;
        presets.push_back (mx::makeNativeFactoryPreset (utility, "Init"));
        presets.push_back (mx::makeNativeFactoryPreset (utility, "Wide Stereo", {
            { "width", "160%" }, { "balance", "0%" }, { "bass_mono", "On" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (utility, "Mono Low End", {
            { "width", "100%" }, { "balance", "0%" }, { "bass_mono", "On" },
            { "pan_amount", "0%" }, { "mono", "Off" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (utility, "Slow Auto Pan", {
            { "width", "120%" }, { "pan_amount", "45%" }, { "pan_rate", "0.25 Hz" },
            { "pan_phase", "90 degrees" }, { "pan_shape", "20%" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (utility, "Wide Motion", {
            { "width", "150%" }, { "pan_amount", "70%" }, { "pan_rate", "0.8 Hz" },
            { "pan_phase", "90 degrees" }, { "pan_shape", "75%" }
        }));
        presetManager = std::make_unique<mx::MxPresetManager> (
            utility, "Volume Master", std::move (presets),
            utility.getPresetName().isEmpty() ? "Init" : utility.getPresetName(),
            [this] (const juce::String& name) { utility.setPresetName (name); });
        presetController = std::make_unique<mx::MxPresetController> (shell, *presetManager);
        presetController->onPresetLoaded = [this]
        {
            controls.refreshParameters();
            footer.syncFromParameters();
            display.repaint();
        };
        addAndMakeVisible (shell);
        mx::MxSkinManager::getInstance().addChangeListener (this);
        setResizable (false, false);
        const auto standardSize = mx::MxPluginShell::sizeForClass (mx::MxSizeClass::M);
        setSize (standardSize.x, standardSize.y);
        startTimerHz (60);
    }

    ~NativeEffectEditor() override
    {
        stopTimer();
        mx::MxSkinManager::getInstance().removeChangeListener (this);
    }

    void resized() override
    {
        shell.setBounds (getLocalBounds());
    }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        const auto skin = mx::MxSkin::current (getWidth(), getHeight(),
                                               getDesktopScaleFactor());
        controls.setSkin (skin);
        footer.setSkin (skin);
        display.setSkin (skin);
        shell.setSkin (skin);
        repaint();
    }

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
    mx::MxPluginShell shell { "Volume Master", "GAIN / STEREO & AUTO PAN",
                              mx::MxSizeClass::M };
    MxAudioProcessorABState abState;
    std::unique_ptr<mx::MxPresetManager> presetManager;
    std::unique_ptr<mx::MxPresetController> presetController;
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

namespace
{
void storeNativeParameterState (juce::AudioProcessor& processor, juce::MemoryBlock& destination)
{
    juce::XmlElement xml ("NativeEffect");
    xml.setAttribute ("gainRangeVersion", 3);
    xml.setAttribute ("rateRangeVersion", 1);
    if (const auto* utility = dynamic_cast<const UtilityProcessor*> (&processor))
        xml.setAttribute ("presetName", utility->getPresetName());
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
    if (auto* utility = dynamic_cast<UtilityProcessor*> (&processor))
        utility->setPresetName (xml->getStringAttribute ("presetName"));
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

namespace
{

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
#if MAXXXTUDIO_COMP_STAGE2A_UI
            const auto size = index == 0 ? mx::KnobSize::L : mx::KnobSize::S;
#else
            const auto size = index < 2 ? mx::KnobSize::L : mx::KnobSize::M;
#endif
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
#if MAXXXTUDIO_COMP_STAGE2A_UI
        const auto heroExtent = juce::roundToInt (
            72.0f * mx::MxLayoutTokens::pluginKnobVisualScale);
        constexpr int knobRowClearance = 13;
        const auto commonKnobHeight =
            controls.front()->getKnob().getPreferredHeight() + knobRowClearance;
        const auto commonKnobCentreY =
            mx::MxLayoutTokens::pluginKnobLabelHeight + heroExtent / 2
            + knobRowClearance;
        for (auto& control : controls)
            control->setCommonRowLayout (commonKnobHeight, commonKnobCentreY);
        grRing.setSkin (mx::MxSkin::current());
        addAndMakeVisible (grRing);
        grRing.toFront (false);
#endif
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
#if MAXXXTUDIO_COMP_STAGE2A_UI
        grRing.setGainReductionDb (compressor.gainReductionDb());
#endif
    }

    void resized() override
    {
#if MAXXXTUDIO_COMP_STAGE2A_UI
        constexpr int heroWidth = 80;
        constexpr int smallWidth = 64;
        constexpr int controlGap = 8;
        constexpr int contentWidth = heroWidth + smallWidth * 7 + controlGap * 7;
#else
        constexpr int heroWidth = 80;
        constexpr int smallWidth = 72;
        constexpr int controlGap = 3;
        constexpr int contentWidth = heroWidth * 2 + smallWidth * 6 + controlGap * 7;
#endif
        auto x = (getWidth() - contentWidth) / 2;
        for (std::size_t index = 0; index < controls.size(); ++index)
        {
#if MAXXXTUDIO_COMP_STAGE2A_UI
            const auto width = index == 0 ? heroWidth : smallWidth;
#else
            const auto width = index < 2 ? heroWidth : smallWidth;
#endif
            const auto height = controls[index]->getPreferredHeight();
            controls[index]->setBounds (x, (getHeight() - height) / 2, width, height);
            x += width + controlGap;
        }
#if MAXXXTUDIO_COMP_STAGE2A_UI
        const auto sliderBounds = controls.front()->getKnob().getSlider().getBounds();
        grRing.setBounds (controls.front()->getX() + sliderBounds.getX() - 6,
                          controls.front()->getY() + sliderBounds.getY() - 6,
                          sliderBounds.getWidth() + 12,
                          sliderBounds.getHeight() + 12);
#endif
    }

private:
    CompMasterProcessor& compressor;
    std::array<std::unique_ptr<mx::MxLavaKnobControl>, 8> controls;
    mx::MxGrRing grRing;
};

class CompMasterEditor final : public juce::AudioProcessorEditor,
                               private juce::Timer,
                               private juce::ChangeListener
{
public:
    explicit CompMasterEditor (CompMasterProcessor& processor)
        : juce::AudioProcessorEditor (processor),
          compressor (processor),
          controls (processor),
          shell ("Comp Master", "DYNAMICS / VCA & GR", mx::MxSizeClass::M)
#if MAXXXTUDIO_COMP_STAGE2A_UI
          , display (processor)
#else
          , display (processor)
#endif
    {
        const auto skin = mx::MxSkin::current();
        effectIn.setSkin (skin);
        effectIn.setTooltip ("Active / Bypass Comp Master");
        effectIn.onStateChange = [this] (bool enabled)
        {
            if (auto* param = bypassParameter())
            {
                param->beginChangeGesture();
                param->setValueNotifyingHost (enabled ? 0.0f : 1.0f);
                param->endChangeGesture();
            }
        };
        syncEffectIn();

        controls.setSkin (skin);
        display.setSkin (skin);
        shell.setSkin (skin);
        shell.setHeaderLeftControl (&effectIn, 34);
        shell.setPresetControlsVisible (true);
        shell.setResetControlVisible (false);
        shell.setABControlVisible (true);
        shell.setABState (compressor.activeABSlot() == 1, juce::dontSendNotification);
        shell.onABToggled = [this] (bool toB)
        {
            compressor.selectABState (toB ? 1 : 0);
            controls.refresh();
            syncEffectIn();
#if MAXXXTUDIO_COMP_STAGE2A_UI
            display.refresh();
#else
            display.repaint();
#endif
        };
#if MAXXXTUDIO_COMP_STAGE2A_UI
        shell.setDisplayHeightOverride (130);
        shell.setDisplay (&display);
#else
        shell.setDisplay (&display);
#endif
        shell.setBody (controls);
        addAndMakeVisible (shell);
        mx::MxSkinManager::getInstance().addChangeListener (this);

        auto makePreset = [&processor] (
            const juce::String& name,
            std::initializer_list<std::pair<juce::String, juce::String>> changes)
        {
            std::vector<mx::MxPresetValue> values;
            for (auto* parameter : processor.getParameters())
                if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter))
                    values.push_back ({ identified->paramID, parameter->getValue() });
            for (const auto& change : changes)
            {
                for (auto& value : values)
                    if (value.parameterId == change.first)
                        for (auto* parameter : processor.getParameters())
                            if (auto* identified =
                                    dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
                                identified != nullptr && identified->paramID == change.first)
                                value.normalizedValue =
                                    parameter->getValueForText (change.second);
            }
            return mx::MxFactoryPreset { name, std::move (values) };
        };
        std::vector<mx::MxFactoryPreset> presets;
        presets.push_back (makePreset ("Init", {
            {"threshold", "-18 dB"} }));
        presets.push_back (makePreset ("Gentle Bus Glue", {
            {"threshold", "-24 dB"}, {"ratio", "2.0:1"}, {"attack", "30 ms"},
            {"release", "250 ms"}, {"knee", "12 dB"}, {"makeup", "3 dB"},
            {"mix", "75 %"}, {"output_gain", "-1 dB"} }));
        presets.push_back (makePreset ("Vocal Leveler", {
            {"threshold", "-22 dB"}, {"ratio", "4.0:1"}, {"attack", "15 ms"},
            {"release", "180 ms"}, {"knee", "8 dB"}, {"makeup", "2 dB"},
            {"mix", "85 %"}, {"output_gain", "0 dB"} }));
        presets.push_back (makePreset ("Drum Punch", {
            {"threshold", "-18 dB"}, {"ratio", "5.0:1"}, {"attack", "5 ms"},
            {"release", "80 ms"}, {"knee", "4 dB"}, {"makeup", "2 dB"},
            {"mix", "100 %"}, {"output_gain", "0 dB"} }));
        presets.push_back (makePreset ("Fast Limiter", {
            {"threshold", "-10 dB"}, {"ratio", "20.0:1"}, {"attack", "1 ms"},
            {"release", "50 ms"}, {"knee", "2 dB"}, {"makeup", "2 dB"},
            {"mix", "100 %"}, {"output_gain", "0 dB"} }));
        presets.push_back (makePreset ("Parallel Smash", {
            {"threshold", "-30 dB"}, {"ratio", "10.0:1"}, {"attack", "20 ms"},
            {"release", "300 ms"}, {"knee", "12 dB"}, {"makeup", "6 dB"},
            {"mix", "35 %"}, {"output_gain", "0 dB"} }));
        presetManager = std::make_unique<mx::MxPresetManager> (
            processor, "Comp Master", std::move (presets),
            processor.getPresetName().isEmpty() ? "Init" : processor.getPresetName(),
            [&processor] (const juce::String& name) { processor.setPresetName (name); });
        presetController = std::make_unique<mx::MxPresetController> (shell, *presetManager);
        presetController->onPresetLoaded = [this]
        {
            controls.refresh();
            syncEffectIn();
        };

        setResizable (false, false);
        const auto size = mx::MxPluginShell::sizeForClass (mx::MxSizeClass::M);
        setSize (size.x, size.y);
        resized();
        startTimerHz (30);
    }

    ~CompMasterEditor() override
    {
        stopTimer();
        mx::MxSkinManager::getInstance().removeChangeListener (this);
    }

    void resized() override
    {
#if MAXXXTUDIO_COMP_STAGE2A_UI
        shell.setBounds (getLocalBounds());
#else
        mx::MxSizeClass sizeClass = mx::MxSizeClass::S;
        if (getWidth() >= 720 && getHeight() >= 410)
            sizeClass = mx::MxSizeClass::L;
        else if (getWidth() >= 600 && getHeight() >= 340)
            sizeClass = mx::MxSizeClass::M;

        shell.setSizeClass (sizeClass);
        shell.setSideFrameTexture ({}, 0);
        shell.setBounds (getLocalBounds());
#endif
    }

#if defined(MAXXXTUDIO_PREVIEW_RENDERER)
    void refreshForPreview() { timerCallback(); }
#endif

private:
    juce::AudioProcessorParameter* bypassParameter() const
    {
        for (auto* parameter : compressor.getParameters())
            if (auto* identified =
                    dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
                identified != nullptr && identified->paramID == "bypass")
                return parameter;
        return nullptr;
    }

    void syncEffectIn()
    {
        if (auto* param = bypassParameter())
            effectIn.setToggleState (param->getValue() < 0.5f, juce::dontSendNotification);
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        const auto skin = mx::MxSkin::current();
        effectIn.setSkin (skin);
        controls.setSkin (skin);
        display.setSkin (skin);
        shell.setSkin (skin);
        repaint();
    }

    void timerCallback() override
    {
        controls.refresh();
        syncEffectIn();
        shell.setABState (compressor.activeABSlot() == 1, juce::dontSendNotification);
#if MAXXXTUDIO_COMP_STAGE2A_UI
        display.refresh();
#endif
    }

    CompMasterProcessor& compressor;
    mx::MxToggle effectIn { juce::String() };
    CompMasterControlRow controls;
    mx::MxPluginShell shell;
#if MAXXXTUDIO_COMP_STAGE2A_UI
    CompStage2aDisplay display;
#else
    CompMasterDisplay display;
#endif
    std::unique_ptr<mx::MxPresetManager> presetManager;
    std::unique_ptr<mx::MxPresetController> presetController;
};

class EqMasterControlsBody final : public juce::Component
{
public:
    std::function<void()> onResize;

    void resized() override
    {
        if (onResize)
            onResize();
    }
};

std::vector<mx::MxFactoryPreset> loadEqMasterFactoryPresets (
    EqMasterProcessor& processor)
{
    const auto json = mx::MxAssets::getTextResource ("eq_master_presets_json");
    const auto root = juce::JSON::parse (json);
    auto* rootObject = root.getDynamicObject();
    const auto* presets = rootObject != nullptr
        ? rootObject->getProperty ("presets").getArray() : nullptr;
    if (rootObject == nullptr
        || rootObject->getProperty ("schemaVersion").toString().getIntValue() != 1
        || presets == nullptr)
    {
        juce::Logger::writeToLog ("EQ Master: invalid factory preset JSON.");
        return {};
    }

    const auto parameterForId = [&processor] (const juce::String& id)
        -> juce::AudioProcessorParameter*
    {
        for (auto* parameter : processor.getParameters())
            if (auto* identified =
                    dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter);
                identified != nullptr && identified->paramID == id)
                return parameter;
        return nullptr;
    };

    const auto addValue = [&] (std::vector<mx::MxPresetValue>& values,
                               const juce::String& id, const juce::String& text)
    {
        auto* parameter = parameterForId (id);
        if (parameter == nullptr)
            return false;
        values.push_back ({ id, parameter->getValueForText (text) });
        return true;
    };

    std::vector<mx::MxFactoryPreset> result;
    result.reserve (static_cast<std::size_t> (presets->size()));
    for (const auto& presetValue : *presets)
    {
        const auto* preset = presetValue.getDynamicObject();
        const auto* bands = preset != nullptr
            ? preset->getProperty ("bands").getArray() : nullptr;
        if (preset == nullptr || bands == nullptr
            || bands->size() != EqMasterProcessor::bandCount)
        {
            juce::Logger::writeToLog ("EQ Master: malformed factory preset entry.");
            return {};
        }

        mx::MxFactoryPreset factory;
        factory.name = preset->getProperty ("name").toString();
        factory.category = preset->getProperty ("category").toString();
        if (factory.name.isEmpty() || factory.category.isEmpty())
        {
            juce::Logger::writeToLog ("EQ Master: factory preset is missing its name or category.");
            return {};
        }

        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
        {
            const auto* values = (*bands)[band].getArray();
            if (values == nullptr || values->size() != 6)
            {
                juce::Logger::writeToLog (
                    "EQ Master: factory preset must specify all six values for every band.");
                return {};
            }

            const auto prefix = "band" + juce::String (band + 1) + "_";
            const auto type = (*values)[1].toString();
            const auto frequency = (*values)[2].toString() + " Hz";
            const auto gain = (*values)[3].toString() + " dB";
            const auto quality = (*values)[4].toString();
            const auto slope = (*values)[5].toString() + " dB/oct";
            if (! addValue (factory.values, prefix + "enabled",
                            static_cast<bool> ((*values)[0]) ? "On" : "Off")
                || ! addValue (factory.values, prefix + "type", type)
                || ! addValue (factory.values, prefix + "frequency", frequency)
                || ! addValue (factory.values, prefix + "gain", gain)
                || ! addValue (factory.values, prefix + "quality", quality)
                || ! addValue (factory.values, prefix + "slope", slope))
            {
                juce::Logger::writeToLog ("EQ Master: factory preset references an unknown parameter.");
                return {};
            }
        }

        const auto mode = preset->getProperty ("mode").toString();
        const auto bypass = static_cast<bool> (preset->getProperty ("bypass"));
        const auto analyzerMode = preset->getProperty ("analyzerMode").toString()
                .equalsIgnoreCase ("Post") ? "On" : "Off";
        const auto outputGain = preset->getProperty ("outputGainDb").toString() + " dB";
        if (! addValue (factory.values, "mode", mode)
            || ! addValue (factory.values, "bypass", bypass ? "On" : "Off")
            || ! addValue (factory.values, "analyzer_mode", analyzerMode)
            || ! addValue (factory.values, "output_gain", outputGain)
            || factory.values.size() != static_cast<std::size_t> (
                processor.getParameters().size()))
        {
            juce::Logger::writeToLog (
                "EQ Master: factory preset does not contain every current parameter.");
            return {};
        }
        result.push_back (std::move (factory));
    }
    return result;
}

class EqAnalyzerWorker final : public juce::Thread
{
public:
    using DisplayMode = mx::MxEqSpectrum::DisplayMode;

    explicit EqAnalyzerWorker (EqMasterProcessor& processor)
        : juce::Thread ("EQ analyzer"), equalizer (processor), fft (13)
    {
        preDb.fill (minimumDb);
        postDb.fill (minimumDb);
        prePeakDb.fill (minimumDb);
        postPeakDb.fill (minimumDb);
        prePeakHold.fill (0.0f);
        postPeakHold.fill (0.0f);
        for (int index = 0; index < EqMasterProcessor::analyzerBufferSize; ++index)
            hannWindow[static_cast<std::size_t> (index)] = 0.5f - 0.5f * std::cos (
                juce::MathConstants<float>::twoPi * static_cast<float> (index)
                / static_cast<float> (EqMasterProcessor::analyzerBufferSize - 1));
    }

    ~EqAnalyzerWorker() override
    {
        stopWorker();
    }

    void startWorker()
    {
        if (! isThreadRunning())
            startThread (juce::Thread::Priority::low);
        equalizer.wakeAnalyzerWorker();
    }

    void stopWorker()
    {
        if (! isThreadRunning())
            return;
        signalThreadShouldExit();
        equalizer.wakeAnalyzerWorker();
        stopThread (1000);
    }

    void setConfiguration (int width, int height, float scale, const mx::MxSkin& skin,
                           DisplayMode mode)
    {
        const auto nextScale = juce::jmax (1.0f, scale);
        const juce::ScopedLock lock (configurationLock);
        const bool same = configuration.width == width && configuration.height == height
            && configuration.scale == nextScale && configuration.mode == mode
            && configuration.skin.lavaAmberToken == skin.lavaAmberToken
            && configuration.skin.lavaCoreToken == skin.lavaCoreToken
            && configuration.skin.textSecondary == skin.textSecondary;
        if (same)
            return;
        configuration.width = width;
        configuration.height = height;
        configuration.scale = nextScale;
        configuration.skin = skin;
        configuration.mode = mode;
        ++configuration.version;
        equalizer.wakeAnalyzerWorker();
    }

    std::shared_ptr<const juce::Image> latestImage() const
    {
        return publishedImage.load (std::memory_order_acquire);
    }

    std::uint64_t imageVersion() const noexcept
    {
        return publishedVersion.load (std::memory_order_acquire);
    }

    float peakMagnitude() const noexcept
    {
        return latestPeakMagnitude.load (std::memory_order_acquire);
    }

private:
    struct Configuration
    {
        int width = 0;
        int height = 0;
        float scale = 1.0f;
        mx::MxSkin skin;
        DisplayMode mode = DisplayMode::pre;
        std::uint64_t version = 0;
    };

    static constexpr int maximumColumns = 512;
    static constexpr float minimumDb = -90.0f;
    static constexpr float maximumDb = 0.0f;
    static constexpr float minimumFrequency = 20.0f;
    static constexpr float maximumFrequency = 20000.0f;
    static constexpr float peakHoldSeconds = 1.0f;
    static constexpr float attackTimeSeconds = 0.25f;
    static constexpr float releaseDbPerSecond = 10.0f;
    static constexpr float peakReleaseDbPerSecond = 6.0f;
    static constexpr float silenceThreshold = 1.0e-4f;
    static constexpr float silenceResetSeconds = 2.5f;
    static constexpr float silenceDecayMultiplier = 6.0f;
    static constexpr float pausedDecayMultiplier = 4.0f;
    static constexpr float pausedSpectrumClearSeconds = 3.0f;

    void run() override
    {
        std::uint64_t lastObservedSamples = 0;
        std::uint64_t lastResetGeneration = 0;
        std::uint64_t lastFrameEnd = 0;
        std::uint64_t renderedConfigurationVersion = 0;
        float mappedSampleRate = 0.0f;
        float continuousSilenceSeconds = 0.0f;
        int mappedWidth = 0;
        auto lastAudioFrameAt = std::chrono::steady_clock::now();
        auto lastDecayAt = lastAudioFrameAt;

        while (! threadShouldExit())
        {
            equalizer.waitForAnalyzerWorkerSignal (33);
            if (threadShouldExit())
                break;

            Configuration current;
            {
                const juce::ScopedLock lock (configurationLock);
                current = configuration;
            }

            const auto samplesWritten = equalizer.analyzerSamplesWritten();
            bool dataChanged = false;
            const auto resetGeneration = equalizer.analyzerResetGeneration();
            if (resetGeneration != lastResetGeneration)
            {
                prePeakDb = preDb;
                postPeakDb = postDb;
                prePeakHold.fill (0.0f);
                postPeakHold.fill (0.0f);
                lastResetGeneration = resetGeneration;
                dataChanged = true;
            }
            if (samplesWritten < lastObservedSamples)
            {
                lastFrameEnd = 0;
                continuousSilenceSeconds = 0.0f;
            }
            lastObservedSamples = samplesWritten;

            const auto sampleRate = equalizer.analyzerSampleRateHz();
            const auto hop = static_cast<std::uint64_t> (EqMasterProcessor::analyzerHopSize);
            const auto firstFrameEnd = static_cast<std::uint64_t> (
                EqMasterProcessor::analyzerBufferSize);
            const auto frameEnd = samplesWritten < firstFrameEnd ? 0
                : firstFrameEnd + ((samplesWritten - firstFrameEnd) / hop) * hop;

            bool processedAudioFrame = false;
            if (frameEnd != 0 && frameEnd > lastFrameEnd)
            {
                const int preCount = equalizer.copyAnalyzerSnapshotAt (
                    false, preSamples.data(), static_cast<int> (preSamples.size()), frameEnd);
                const int postCount = equalizer.copyAnalyzerSnapshotAt (
                    true, postSamples.data(), static_cast<int> (postSamples.size()), frameEnd);
                if (preCount == EqMasterProcessor::analyzerBufferSize
                    && postCount == EqMasterProcessor::analyzerBufferSize)
                {
                    if (mappedWidth != current.width || mappedSampleRate != sampleRate)
                    {
                        updateFrequencyMapping (current.width, sampleRate);
                        mappedWidth = current.width;
                        mappedSampleRate = sampleRate;
                    }

                    transform (preSamples, preMagnitudes);
                    transform (postSamples, postMagnitudes);
                    auto peakMagnitude = 0.0f;
                    for (std::size_t bin = 0; bin < preMagnitudes.size(); ++bin)
                        peakMagnitude = std::max (
                            peakMagnitude, std::max (preMagnitudes[bin], postMagnitudes[bin]));
                    latestPeakMagnitude.store (peakMagnitude, std::memory_order_release);
                    const auto elapsedSamples = lastFrameEnd == 0 ? hop : frameEnd - lastFrameEnd;
                    const auto elapsedSeconds = static_cast<float> (elapsedSamples) / sampleRate;
                    if (peakMagnitude <= silenceThreshold)
                        continuousSilenceSeconds += elapsedSeconds;
                    else
                        continuousSilenceSeconds = 0.0f;
                    const auto spectrumElapsedSeconds = peakMagnitude <= silenceThreshold
                        ? elapsedSeconds * silenceDecayMultiplier : elapsedSeconds;
                    const bool preChanged = updateBand (
                        preMagnitudes, preDb, prePeakDb, prePeakHold,
                        spectrumElapsedSeconds);
                    const bool postChanged = updateBand (
                        postMagnitudes, postDb, postPeakDb, postPeakHold,
                        spectrumElapsedSeconds);
                    dataChanged = dataChanged || preChanged || postChanged;
                    if (continuousSilenceSeconds >= silenceResetSeconds)
                    {
                        const auto hasResidualSpectrum = std::any_of (
                            preDb.begin(), preDb.begin() + columnCount,
                            [] (float value) { return value > minimumDb; })
                            || std::any_of (postDb.begin(), postDb.begin() + columnCount,
                                [] (float value) { return value > minimumDb; })
                            || std::any_of (prePeakDb.begin(), prePeakDb.begin() + columnCount,
                                [] (float value) { return value > minimumDb; })
                            || std::any_of (postPeakDb.begin(), postPeakDb.begin() + columnCount,
                                [] (float value) { return value > minimumDb; });
                        if (hasResidualSpectrum)
                        {
                            preDb.fill (minimumDb);
                            postDb.fill (minimumDb);
                            prePeakDb.fill (minimumDb);
                            postPeakDb.fill (minimumDb);
                            prePeakHold.fill (0.0f);
                            postPeakHold.fill (0.0f);
                            dataChanged = true;
                        }
                    }
                    lastFrameEnd = frameEnd;
                    hasAnalyzerFrame = true;
                    processedAudioFrame = true;
                    lastAudioFrameAt = std::chrono::steady_clock::now();
                    lastDecayAt = lastAudioFrameAt;
                }
            }

            // Some hosts stop calling the processor while transport is paused.
            // Continue releasing the display from wall-clock time so the last
            // spectrum frame cannot remain frozen on screen.
            const auto now = std::chrono::steady_clock::now();
            if (! processedAudioFrame && hasAnalyzerFrame
                && now - lastAudioFrameAt >= std::chrono::milliseconds (60))
            {
                const auto elapsedSeconds = std::clamp (
                    std::chrono::duration<float> (now - lastDecayAt).count(), 0.0f, 0.1f);
                lastDecayAt = now;
                preMagnitudes.fill (0.0f);
                postMagnitudes.fill (0.0f);
                const auto pausedDecaySeconds = elapsedSeconds * pausedDecayMultiplier;
                const bool preChanged = updateBand (
                    preMagnitudes, preDb, prePeakDb, prePeakHold, pausedDecaySeconds);
                const bool postChanged = updateBand (
                    postMagnitudes, postDb, postPeakDb, postPeakHold, pausedDecaySeconds);
                dataChanged = dataChanged || preChanged || postChanged;
                continuousSilenceSeconds += elapsedSeconds;
                latestPeakMagnitude.store (0.0f, std::memory_order_release);

                const auto pausedForSeconds =
                    std::chrono::duration<float> (now - lastAudioFrameAt).count();
                if (continuousSilenceSeconds >= silenceResetSeconds
                    || pausedForSeconds >= pausedSpectrumClearSeconds)
                {
                    const auto hasResidualSpectrum = std::any_of (
                        preDb.begin(), preDb.begin() + columnCount,
                        [] (float value) { return value > minimumDb; })
                        || std::any_of (postDb.begin(), postDb.begin() + columnCount,
                            [] (float value) { return value > minimumDb; })
                        || std::any_of (prePeakDb.begin(), prePeakDb.begin() + columnCount,
                            [] (float value) { return value > minimumDb; })
                        || std::any_of (postPeakDb.begin(), postPeakDb.begin() + columnCount,
                            [] (float value) { return value > minimumDb; });
                    if (hasResidualSpectrum)
                    {
                        preDb.fill (minimumDb);
                        postDb.fill (minimumDb);
                        prePeakDb.fill (minimumDb);
                        postPeakDb.fill (minimumDb);
                        prePeakHold.fill (0.0f);
                        postPeakHold.fill (0.0f);
                        dataChanged = true;
                    }
                }
            }

            const bool configurationChanged =
                current.version != renderedConfigurationVersion;
            if ((dataChanged || configurationChanged) && current.width > 1
                && current.height > 1)
            {
                if (mappedWidth != current.width || mappedSampleRate != sampleRate)
                {
                    updateFrequencyMapping (current.width, sampleRate);
                    mappedWidth = current.width;
                    mappedSampleRate = sampleRate;
                }
                renderImage (current);
                renderedConfigurationVersion = current.version;
            }
        }
    }

    void updateFrequencyMapping (int width, float sampleRate)
    {
        columnCount = juce::jlimit (2, maximumColumns, (width + 1) / 2 + 1);
        const int nyquistBin = EqMasterProcessor::analyzerBufferSize / 2;
        for (int column = 0; column < columnCount; ++column)
        {
            const auto proportion = static_cast<float> (column)
                                 / static_cast<float> (columnCount - 1);
            const auto frequency = minimumFrequency
                * std::pow (maximumFrequency / minimumFrequency, proportion);
            const auto scale = static_cast<float> (nyquistBin * 2) / sampleRate;
            const auto lower = frequency * std::pow (2.0f, -1.0f / 12.0f);
            const auto upper = frequency * std::pow (2.0f, 1.0f / 12.0f);
            firstBins[static_cast<std::size_t> (column)] = juce::jlimit (
                1, nyquistBin, static_cast<int> (std::floor (lower * scale)));
            lastBins[static_cast<std::size_t> (column)] = juce::jlimit (
                firstBins[static_cast<std::size_t> (column)], nyquistBin,
                static_cast<int> (std::ceil (upper * scale)));
            columnFrequencies[static_cast<std::size_t> (column)] = frequency;
        }
    }

    void transform (const std::array<float, EqMasterProcessor::analyzerBufferSize>& samples,
                    std::array<float, EqMasterProcessor::analyzerBufferSize / 2 + 1>& magnitudes)
    {
        fftData.fill (0.0f);
        for (int index = 0; index < EqMasterProcessor::analyzerBufferSize; ++index)
            fftData[static_cast<std::size_t> (index)] =
                samples[static_cast<std::size_t> (index)]
                * hannWindow[static_cast<std::size_t> (index)];
        fft.performFrequencyOnlyForwardTransform (fftData.data());
        for (int bin = 0; bin <= EqMasterProcessor::analyzerBufferSize / 2; ++bin)
            magnitudes[static_cast<std::size_t> (bin)] =
                fftData[static_cast<std::size_t> (bin)]
                / static_cast<float> (EqMasterProcessor::analyzerBufferSize / 2);
    }

    bool updateBand (
        const std::array<float, EqMasterProcessor::analyzerBufferSize / 2 + 1>& bins,
        std::array<float, maximumColumns>& smoothed,
        std::array<float, maximumColumns>& peak,
        std::array<float, maximumColumns>& hold, float elapsedSeconds)
    {
        bool changed = false;
        for (int column = 0; column < columnCount; ++column)
        {
            const auto index = static_cast<std::size_t> (column);
            double power = 0.0;
            int count = 0;
            for (int bin = firstBins[index]; bin <= lastBins[index]; ++bin)
            {
                const auto magnitude = bins[static_cast<std::size_t> (bin)];
                power += static_cast<double> (magnitude) * magnitude;
                ++count;
            }
            const auto magnitude = count > 0
                ? std::sqrt (power / static_cast<double> (count)) : 0.0;
            auto targetDb = magnitude > 0.0
                ? 20.0f * std::log10 (static_cast<float> (magnitude))
                    + 4.5f * std::log2 (columnFrequencies[index] / 1000.0f)
                : minimumDb;
            targetDb = juce::jlimit (minimumDb, maximumDb, targetDb);
            const auto oldSmoothed = smoothed[index];
            const auto oldPeak = peak[index];
            if (targetDb >= smoothed[index])
            {
                const auto attackAlpha = 1.0f - std::exp (
                    -juce::jmax (0.0f, elapsedSeconds) / attackTimeSeconds);
                smoothed[index] += (targetDb - smoothed[index]) * attackAlpha;
            }
            else
                smoothed[index] = juce::jmax (
                    targetDb, smoothed[index] - releaseDbPerSecond
                                          * juce::jmax (0.0f, elapsedSeconds));

            if (smoothed[index] >= peak[index])
            {
                peak[index] = smoothed[index];
                hold[index] = peakHoldSeconds;
            }
            else if (hold[index] > 0.0f)
                hold[index] = juce::jmax (0.0f, hold[index] - elapsedSeconds);
            else
                peak[index] = juce::jmax (
                    smoothed[index], peak[index] - peakReleaseDbPerSecond * elapsedSeconds);
            changed = changed || oldSmoothed != smoothed[index] || oldPeak != peak[index];
        }
        return changed;
    }

    static float yForDb (float db, int height)
    {
        const auto normalized = juce::jlimit (0.0f, 1.0f, (db - minimumDb)
                                                            / (maximumDb - minimumDb));
        return 8.0f + juce::jmax (0.0f, static_cast<float> (height) - 16.0f)
                    * (1.0f - normalized);
    }

    juce::Path buildCurve (const std::array<float, maximumColumns>& values,
                           const Configuration& config, int columns, bool dashed = false) const
    {
        juce::Path curve;
        if (columns < 2)
            return curve;
        const auto plotLeft = juce::jmin (
            mx::MxEqSpectrum::frequencyPlotLeftInset,
            static_cast<float> (config.width - 1));
        const auto plotWidth = static_cast<float> (config.width - 1) - plotLeft;
        const auto pointFor = [&] (int column)
        {
            const auto x = plotLeft + static_cast<float> (column) * plotWidth
                                     / static_cast<float> (columns - 1);
            const auto y = yForDb (values[static_cast<std::size_t> (column)], config.height);
            return juce::Point<float> (x, y);
        };
        if (dashed)
        {
            for (int column = 0; column < columns; column += 2)
            {
                curve.startNewSubPath (pointFor (column));
                curve.lineTo (pointFor (juce::jmin (column + 1, columns - 1)));
            }
            return curve;
        }
        curve.startNewSubPath (pointFor (0));
        for (int column = 1; column < columns - 1; ++column)
        {
            const auto current = pointFor (column);
            const auto next = pointFor (column + 1);
            curve.quadraticTo (current, (current + next) * 0.5f);
        }
        curve.lineTo (pointFor (columns - 1));
        return curve;
    }

    void renderImage (const Configuration& config)
    {
        std::array<float, maximumColumns> combinedPeak {};
        float maximumLevel = minimumDb;
        for (int column = 0; column < columnCount; ++column)
        {
            const auto index = static_cast<std::size_t> (column);
            const auto level = config.mode == DisplayMode::preAndPost
                ? std::max (preDb[index], postDb[index])
                : config.mode == DisplayMode::post ? postDb[index] : preDb[index];
            maximumLevel = std::max (maximumLevel, level);
            combinedPeak[index] = config.mode == DisplayMode::preAndPost
                ? std::max (prePeakDb[index], postPeakDb[index])
                : config.mode == DisplayMode::post ? postPeakDb[index] : prePeakDb[index];
        }

        auto prePath = buildCurve (preDb, config, columnCount);
        auto postPath = buildCurve (postDb, config, columnCount);
        const auto plotLeft = juce::jmin (
            mx::MxEqSpectrum::frequencyPlotLeftInset,
            static_cast<float> (config.width - 1));
        auto preFill = prePath;
        auto postFill = postPath;
        preFill.lineTo (static_cast<float> (config.width), static_cast<float> (config.height));
        preFill.lineTo (plotLeft, static_cast<float> (config.height));
        preFill.closeSubPath();
        postFill.lineTo (static_cast<float> (config.width), static_cast<float> (config.height));
        postFill.lineTo (plotLeft, static_cast<float> (config.height));
        postFill.closeSubPath();
        auto peakPath = buildCurve (combinedPeak, config, columnCount, true);

        const auto pixelWidth = juce::jmax (1, juce::roundToInt (config.width * config.scale));
        const auto pixelHeight = juce::jmax (1, juce::roundToInt (config.height * config.scale));
        auto& next = buffers[static_cast<std::size_t> (nextBuffer)];
        const auto published = publishedImage.load (std::memory_order_acquire);
        if (next == nullptr || next.use_count() > 1
            || (published != nullptr && next.get() == published.get()))
            next = std::make_shared<juce::Image> (
                juce::Image::ARGB, pixelWidth, pixelHeight, true);
        else if (next->getWidth() != pixelWidth || next->getHeight() != pixelHeight)
            next = std::make_shared<juce::Image> (
                juce::Image::ARGB, pixelWidth, pixelHeight, true);
        // The image buffers are reused. Drawing transparent pixels with
        // fillAll() can leave the previous frame in place, so clear the image
        // storage before compositing the next spectrum frame.
        next->clear (next->getBounds(), juce::Colours::transparentBlack);
        juce::Graphics graphics (*next);
        graphics.addTransform (juce::AffineTransform::scale (config.scale));

        // Fade over a wide range so the spectrum disappears smoothly in silence.
        const auto opacity = juce::jlimit (0.0f, 1.0f,
                                           (maximumLevel - minimumDb) / 18.0f);
        const auto preIsVisible = config.mode != DisplayMode::post;
        const auto postIsVisible = config.mode != DisplayMode::pre;
        const auto preColour = config.mode == DisplayMode::preAndPost
            ? config.skin.textSecondary.withAlpha (0.72f) : config.skin.lavaAmberToken;
        const auto postColour = config.skin.lavaAmberToken;
        if (preIsVisible && opacity > 0.0f)
        {
            graphics.setGradientFill (juce::ColourGradient (
                preColour.withMultipliedAlpha (
                    (config.mode == DisplayMode::preAndPost ? 0.15f : 0.35f) * opacity),
                config.width * 0.5f, 0.0f,
                preColour.withMultipliedAlpha (0.02f * opacity), config.width * 0.5f,
                static_cast<float> (config.height), false));
            graphics.fillPath (preFill);
            const auto preStrokeAlpha = config.mode == DisplayMode::preAndPost
                ? 0.35f : 0.85f;
            graphics.setColour (preColour.withMultipliedAlpha (
                preStrokeAlpha * opacity));
            graphics.strokePath (prePath, juce::PathStrokeType (1.5f));
        }
        if (postIsVisible && opacity > 0.0f)
        {
            graphics.setGradientFill (juce::ColourGradient (
                postColour.withMultipliedAlpha (0.35f * opacity),
                config.width * 0.5f, 0.0f,
                postColour.withMultipliedAlpha (0.02f * opacity),
                config.width * 0.5f, static_cast<float> (config.height), false));
            graphics.fillPath (postFill);
            graphics.setColour (postColour.withMultipliedAlpha (0.90f * opacity));
            graphics.strokePath (postPath, juce::PathStrokeType (1.5f));
        }
        if (opacity > 0.0f)
        {
            graphics.setColour (config.skin.lavaCoreToken.withAlpha (0.72f * opacity));
            graphics.strokePath (peakPath, juce::PathStrokeType (1.0f));
        }

        struct LegendEntry
        {
            const char* label;
            juce::Colour colour;
            int width;
            bool dashed;
        };
        const std::array<LegendEntry, 3> entries {{
            { "PRE", preColour, 38, false },
            { "POST", postColour, 42, false },
            { "PEAK", config.skin.lavaCoreToken.withAlpha (0.75f), 44, true }
        }};
        std::array<LegendEntry, 3> activeEntries {};
        int activeEntryCount = 0;
        if (preIsVisible)
            activeEntries[static_cast<std::size_t> (activeEntryCount++)] = entries[0];
        if (postIsVisible)
            activeEntries[static_cast<std::size_t> (activeEntryCount++)] = entries[1];
        if (opacity > 0.0f && ! peakPath.isEmpty())
            activeEntries[static_cast<std::size_t> (activeEntryCount++)] = entries[2];
        auto legendX = config.width - 8;
        for (int index = activeEntryCount - 1; index >= 0; --index)
            legendX -= activeEntries[static_cast<std::size_t> (index)].width;
        legendX -= juce::jmax (0, activeEntryCount - 1) * 4;
        auto itemX = legendX;
        graphics.setFont (juce::Font (juce::FontOptions (10.0f)));
        for (int index = 0; index < activeEntryCount; ++index)
        {
            const auto& entry = activeEntries[static_cast<std::size_t> (index)];
            graphics.setColour (entry.colour);
            if (entry.dashed)
            {
                for (int x = itemX; x < itemX + 10; x += 5)
                    graphics.drawLine (static_cast<float> (x), 13.0f,
                                       static_cast<float> (juce::jmin (x + 3, itemX + 10)),
                                       13.0f, 1.0f);
            }
            else
                graphics.drawLine (static_cast<float> (itemX), 13.0f,
                                   static_cast<float> (itemX + 10), 13.0f, 1.5f);
            graphics.setColour (config.skin.textSecondary.withAlpha (0.85f));
            graphics.drawText (entry.label, itemX + 14, 7, entry.width - 14, 12,
                               juce::Justification::centredLeft);
            itemX += entry.width + 4;
        }

        std::shared_ptr<const juce::Image> immutableImage = next;
        publishedImage.store (std::move (immutableImage), std::memory_order_release);
        publishedVersion.fetch_add (1, std::memory_order_release);
        nextBuffer = 1 - nextBuffer;
    }

    EqMasterProcessor& equalizer;
    juce::dsp::FFT fft;
    juce::CriticalSection configurationLock;
    Configuration configuration;
    std::atomic<std::shared_ptr<const juce::Image>> publishedImage;
    std::atomic<std::uint64_t> publishedVersion { 0 };
    std::atomic<float> latestPeakMagnitude { 0.0f };
    std::array<std::shared_ptr<juce::Image>, 2> buffers {};
    int nextBuffer = 0;
    std::array<float, EqMasterProcessor::analyzerBufferSize * 2> fftData {};
    std::array<float, EqMasterProcessor::analyzerBufferSize> preSamples {}, postSamples {};
    std::array<float, EqMasterProcessor::analyzerBufferSize> hannWindow {};
    std::array<float, EqMasterProcessor::analyzerBufferSize / 2 + 1> preMagnitudes {};
    std::array<float, EqMasterProcessor::analyzerBufferSize / 2 + 1> postMagnitudes {};
    std::array<float, maximumColumns> preDb {}, postDb {}, prePeakDb {}, postPeakDb {};
    std::array<float, maximumColumns> prePeakHold {}, postPeakHold {};
    std::array<float, maximumColumns> columnFrequencies {};
    std::array<int, maximumColumns> firstBins {}, lastBins {};
    int columnCount = 0;
    bool hasAnalyzerFrame = false;
};

class EqMasterEditor final : public juce::AudioProcessorEditor,
                             private juce::Timer,
                             private juce::ChangeListener,
                             private juce::AudioProcessorParameter::Listener
{
public:
    explicit EqMasterEditor (EqMasterProcessor& processor)
        : juce::AudioProcessorEditor (processor), equalizer (processor),
          analyzerWorker (processor),
          shell ("EQ Master", "8-BAND PARAMETRIC", mx::MxSizeClass::M)
    {
        setResizable (false, false);
        const auto size = mx::MxPluginShell::sizeForClass (mx::MxSizeClass::M);
        setSize (size.x, size.y);
        selectedBands[0] = true;
        static constexpr std::array<const char*, 6> bandParameterSuffixes {
            "enabled", "frequency", "gain", "quality", "type", "slope"
        };
        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
            for (int offset = 0; offset < 6; ++offset)
                bandParameters[static_cast<std::size_t> (band)]
                              [static_cast<std::size_t> (offset)] = parameterWithId (
                    processor, "band" + juce::String (band + 1) + "_"
                        + bandParameterSuffixes[static_cast<std::size_t> (offset)]);
        outputGainParameter = parameterWithId (processor, "output_gain");
        modeParameter = parameterWithId (processor, "mode");
        analyzerModeParameter = parameterWithId (processor, "analyzer_mode");
        bypassParameter = parameterWithId (processor, "bypass");
        for (auto& band : bandParameters)
            for (auto* parameter : band)
                if (parameter != nullptr)
                    parameter->addListener (this);
        for (auto* parameter : { outputGainParameter, modeParameter,
                                 analyzerModeParameter, bypassParameter })
            if (parameter != nullptr)
                parameter->addListener (this);

        effectIn.setSkin (mx::MxSkin::current());
        effectIn.setTooltip ("Active / Bypass EQ Master");
        effectIn.onStateChange = [this] (bool enabled)
        {
            if (bypassParameter != nullptr)
            {
                bypassParameter->beginChangeGesture();
                bypassParameter->setValue (enabled ? 0.0f : 1.0f);
                bypassParameter->endChangeGesture();
                parameterStateDirty.store (true, std::memory_order_release);
                display.repaint();
            }
        };
        syncEffectIn();

        shell.setHeaderLeftControl (&effectIn, 34);
        shell.setPresetControlsVisible (true);
        shell.setResetControlVisible (false);
        shell.setABControlVisible (true);
        shell.setABState (equalizer.activeABSlot() == 1, juce::dontSendNotification);
        shell.onABToggled = [this] (bool toB)
        {
            equalizer.selectABState (toB ? 1 : 0);
            parameterStateDirty.store (true, std::memory_order_release);
            selectedBand = 0;
            refreshSelectedBand();
            refreshBandPads();
            refreshOutputGain();
            syncEffectIn();
            responseGraphCacheValid = false;
            refreshResponseGraphCache (display.getContentBounds());
            display.repaint();
        };
        shell.setDisplayHeightOverride (160);
        shell.setDisplay (&display);
        shell.setBody (body);
        addAndMakeVisible (shell);
        shell.addExtraAction (category, 118);
        mx::MxSkinManager::getInstance().addChangeListener (this);
        display.setContentPainter ([this] (juce::Graphics& graphics,
                                            juce::Rectangle<float> bounds)
        {
            graphBounds = bounds;
            drawResponseGraph (graphics, bounds);
        });
#if MAXXXTUDIO_EQ_STAGE4_UI
        const auto initialGraph = display.getContentBounds();
        spectrum.setGraphSize (juce::roundToInt (initialGraph.getWidth()),
                               juce::roundToInt (initialGraph.getHeight()));
        spectrum.setDeviceScaleFactor (display.getDesktopScaleFactor());
#endif
        display.onMouseDown = [this] (const juce::MouseEvent& event)
        {
            handleGraphMouseDown (event);
        };
        display.onMouseDrag = [this] (const juce::MouseEvent& event)
        {
            handleGraphMouseDrag (event);
        };
        display.onMouseUp = [this] (const juce::MouseEvent& event)
        {
            handleGraphMouseUp (event);
        };

        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
        {
            auto button = std::make_unique<mx::MxButton> (juce::String (band + 1));
            button->setPluginStandardStyle (true);
            button->setClickingTogglesState (true);
            button->setRadioGroupId (9814);
            button->setToggleState (band == 0, juce::dontSendNotification);
            button->setTooltip ("Toggle this band; select its graph node to edit");
            button->addMouseListener (this, false);
            button->onClick = [this, band]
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
                parameterStateDirty.store (true, std::memory_order_release);
                display.repaint();
            };
            body.addAndMakeVisible (*button);
#if MAXXXTUDIO_EQ_STAGE4_UI
            auto accent = std::make_unique<mx::MxEqBandButtonAccent> (
                bandColour (band));
            button->addAndMakeVisible (*accent);
            bandButtonAccents[static_cast<std::size_t> (band)] = std::move (accent);
#endif
            bandButtons[static_cast<std::size_t> (band)] = std::move (button);
        }

        type.getComboBox().setTextWhenNothingSelected ("Filter");
        type.addItem ("Bell", 1);
        type.addItem ("Low Shelf", 2);
        type.addItem ("High Shelf", 3);
        type.addItem ("HPF", 4);
        type.addItem ("LPF", 5);
        type.getComboBox().onChange = [this]
        {
            setSelectedParameter (4, (type.getSelectedId() - 1) / 4.0f);
        };
        type.onDoubleClick = [this] { resetSelectedParameter (4); };
        body.addAndMakeVisible (type);

        slope.getComboBox().setTextWhenNothingSelected ("Slope");
        slope.addItem ("12 dB/oct", 1);
        slope.addItem ("24 dB/oct", 2);
        slope.addItem ("48 dB/oct", 3);
        slope.getComboBox().onChange = [this]
        {
            setSelectedParameter (5, (slope.getSelectedId() - 1) * 0.5f);
        };
        slope.onDoubleClick = [this] { resetSelectedParameter (5); };
        body.addAndMakeVisible (slope);

        channelMode.addItem ("Stereo", 1);
        channelMode.addItem ("Mid", 2);
        channelMode.addItem ("Side", 3);
        channelMode.getComboBox().onChange = [this]
        {
            if (modeParameter != nullptr)
            {
                modeParameter->beginChangeGesture();
                modeParameter->setValue (
                    static_cast<float> (channelMode.getSelectedId() - 1) * 0.5f);
                modeParameter->endChangeGesture();
                parameterStateDirty.store (true, std::memory_order_release);
            }
        };
        body.addAndMakeVisible (channelMode);

        analyzerMode.addItem ("Analyzer: Pre", 1);
        analyzerMode.addItem ("Analyzer: Post", 2);
#if MAXXXTUDIO_EQ_STAGE4_UI
        analyzerMode.addItem ("Analyzer: Pre+Post", 3);
#endif
        analyzerMode.setName ("eq_analyzer_mode");
        analyzerMode.getComboBox().setName ("eq_analyzer_mode");
        analyzerMode.getComboBox().onChange = [this]
        {
            analyzerDisplayMode = std::clamp (analyzerMode.getSelectedId() - 1, 0, 2);
            if (analyzerDisplayMode != 2)
                if (analyzerModeParameter != nullptr)
                {
                    analyzerModeParameter->beginChangeGesture();
                    analyzerModeParameter->setValue (static_cast<float> (analyzerDisplayMode));
                    analyzerModeParameter->endChangeGesture();
                }
#if MAXXXTUDIO_EQ_STAGE4_UI
            spectrum.setDisplayMode (analyzerDisplayMode == 2
                ? mx::MxEqSpectrum::DisplayMode::preAndPost
                : analyzerDisplayMode == 1 ? mx::MxEqSpectrum::DisplayMode::post
                                           : mx::MxEqSpectrum::DisplayMode::pre, false);
#endif
            parameterStateDirty.store (true, std::memory_order_release);
            configureAnalyzerWorker();
            display.repaint (display.getLocalBounds());
        };
        body.addAndMakeVisible (analyzerMode);

        resetAnalyzerButton.setActionStyle (true);
        resetAnalyzerButton.setPluginStandardStyle (true);
        resetAnalyzerButton.setTooltip ("Reset the spectrum peak hold");
        resetAnalyzerButton.onClick = [this]
        {
            equalizer.resetAnalyzer();
            display.repaint (display.getLocalBounds());
        };
        body.addAndMakeVisible (resetAnalyzerButton);

        bypass.setVisible (false);
        ab.setVisible (false);

        auto presets = loadEqMasterFactoryPresets (processor);
        for (std::size_t index = 0; index < presets.size(); ++index)
        {
            const auto& preset = presets[index];
            auto categoryIndex = factoryCategories.indexOf (preset.category);
            if (categoryIndex < 0)
            {
                factoryCategories.add (preset.category);
                categoryPresetIndices.push_back (static_cast<int> (index));
            }
            presetCategoryNames.add (preset.category);
        }
        presetManager = std::make_unique<mx::MxPresetManager> (
            processor, "EQ Master", std::move (presets),
            processor.getPresetName().isEmpty() ? "Flat" : processor.getPresetName(),
            [&processor] (const juce::String& name) { processor.setPresetName (name); });
        presetController = std::make_unique<mx::MxPresetController> (shell, *presetManager);
        presetController->onPresetLoaded = [this]
        {
            parameterStateDirty.store (true, std::memory_order_release);
            selectedBand = 0;
            selectedBands.fill (false);
            selectedBands[0] = true;
            refreshSelectedBand();
            refreshBandPads();
            refreshOutputGain();
            syncEffectIn();
            shell.setABState (equalizer.activeABSlot() == 1, juce::dontSendNotification);
            selectCategoryForCurrentPreset();
            display.repaint();
        };
        category.addItemList (factoryCategories, 1);
        category.getComboBox().setTextWhenNothingSelected ("Category");
        category.getComboBox().onChange = [this]
        {
            const auto selectedCategory = category.getSelectedId() - 1;
            if (selectedCategory < 0
                || selectedCategory >= static_cast<int> (categoryPresetIndices.size()))
                return;
            juce::String error;
            if (! presetManager->loadPreset (
                    categoryPresetIndices[static_cast<std::size_t> (selectedCategory)], error))
            {
                juce::Logger::writeToLog ("EQ Master: " + error);
                juce::AlertWindow::showMessageBoxAsync (
                    juce::AlertWindow::WarningIcon, "Preset", error, "OK", &shell);
                return;
            }
            if (presetController->onPresetLoaded)
                presetController->onPresetLoaded();
            presetController->refresh();
        };
        shell.onPreviousPresetRequested = [this]
        {
            movePresetWithinSelectedCategory (-1);
        };
        shell.onNextPresetRequested = [this]
        {
            movePresetWithinSelectedCategory (1);
        };
        selectCategoryForCurrentPreset();

        outputGainControl = std::make_unique<mx::MxKnob> (
            "output_gain", "OUT", mx::KnobSize::S, mx::ValueFormat::decibels);
        outputGainControl->getSlider().setRange (0.0, 1.0, 0.001);
        outputGainControl->setValueTextOverride ([this]
        {
            if (outputGainParameter != nullptr)
                return outputGainParameter->getText (outputGainParameter->getValue(), 24);
            return juce::String();
        });
        outputGainControl->getSlider().onValueChange = [this]
        {
            if (outputGainParameter != nullptr)
            {
                pendingOutputGainValue = static_cast<float> (
                    outputGainControl->getSlider().getValue());
                pendingOutputGainUpdate = true;
            }
        };
        outputGainControl->getSlider().onDragStart = [this]
        {
            if (outputGainParameter != nullptr)
                outputGainParameter->beginChangeGesture();
        };
        outputGainControl->getSlider().onDragEnd = [this]
        {
            applyPendingParameterUpdates();
            if (outputGainParameter != nullptr)
                outputGainParameter->endChangeGesture();
        };
        body.addAndMakeVisible (*outputGainControl);
        refreshOutputGain();

        for (int offset = 1; offset <= 3; ++offset)
        {
            const auto index = static_cast<std::size_t> (offset - 1);
            const auto label = offset == 1 ? "FREQ" : offset == 2 ? "GAIN" : "Q";
            auto control = std::make_unique<mx::MxKnob> (
                "band1_" + juce::String (offset == 1 ? "frequency"
                                           : offset == 2 ? "gain" : "quality"),
                label, mx::KnobSize::S);
            control->getSlider().setRange (0.0, 1.0, 0.001);
            control->setValueTextOverride ([this, index]
            {
                if (auto* parameter = selectedParameter (static_cast<int> (index) + 1))
                    return parameter->getText (parameter->getValue(), 24);
                return juce::String();
            });
            auto refreshValue = control->getSlider().onValueChange;
            control->getSlider().onValueChange =
                [this, index, refreshValue = std::move (refreshValue)]
            {
                const auto value = static_cast<float> (
                    controls[index]->getSlider().getValue());
                pendingKnobValues[index] = value;
                pendingKnobUpdates[index] = true;

                if (refreshValue)
                    refreshValue();
            };
            body.addAndMakeVisible (*control);
            controls.push_back (std::move (control));
        }
        controls.front()->getSlider().onDragStart = [this]
        {
            const bool hasSelection = hasEnabledSelection();
            for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
                if (isBandEnabled (band)
                    && (selectedBands[static_cast<std::size_t> (band)]
                        || (! hasSelection && band == selectedBand)))
                    if (auto* frequency = bandParameter (band, 1))
                        frequency->beginChangeGesture();
        };
        controls.front()->getSlider().onDragEnd = [this]
        {
            applyPendingParameterUpdates();
            const bool hasSelection = hasEnabledSelection();
            for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
                if (isBandEnabled (band)
                    && (selectedBands[static_cast<std::size_t> (band)]
                        || (! hasSelection && band == selectedBand)))
                    if (auto* frequency = bandParameter (band, 1))
                        frequency->endChangeGesture();
        };
        for (std::size_t index = 1; index < controls.size(); ++index)
        {
            controls[index]->getSlider().onDragStart = [this, index]
            {
                if (auto* parameter = selectedParameter (static_cast<int> (index) + 1))
                    parameter->beginChangeGesture();
            };
            controls[index]->getSlider().onDragEnd = [this, index]
            {
                applyPendingParameterUpdates();
                if (auto* parameter = selectedParameter (static_cast<int> (index) + 1))
                    parameter->endChangeGesture();
            };
        }

        body.onResize = [this] { layoutControls(); };
        layoutControls();
        if (analyzerModeParameter != nullptr)
        {
            analyzerDisplayMode = static_cast<int> (
                std::round (analyzerModeParameter->getValue()));
            analyzerMode.setSelectedId (analyzerDisplayMode + 1,
                                        juce::dontSendNotification);
        }
#if MAXXXTUDIO_EQ_STAGE4_UI
        spectrum.setDisplayMode (analyzerDisplayMode == 2
            ? mx::MxEqSpectrum::DisplayMode::preAndPost
            : analyzerDisplayMode == 1 ? mx::MxEqSpectrum::DisplayMode::post
                                       : mx::MxEqSpectrum::DisplayMode::pre, false);
        spectrum.setSkin (display.getSkin());
#endif
        refreshSelectedBand();
        refreshBandPads();
        configureAnalyzerWorker();
        refreshResponseGraphCache (display.getContentBounds());
    }

    ~EqMasterEditor() override
    {
        stopTimer();
        mx::MxSkinManager::getInstance().removeChangeListener (this);
        analyzerWorker.stopWorker();
        for (auto& band : bandParameters)
            for (auto* parameter : band)
                if (parameter != nullptr)
                    parameter->removeListener (this);
        for (auto* parameter : { outputGainParameter, modeParameter,
                                 analyzerModeParameter, bypassParameter })
            if (parameter != nullptr)
                parameter->removeListener (this);
    }

    void syncEffectIn()
    {
        if (bypassParameter != nullptr)
            effectIn.setToggleState (bypassParameter->getValue() < 0.5f,
                                     juce::dontSendNotification);
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        const auto skin = mx::MxSkin::current();
        shell.setSkin (skin);
        display.setSkin (skin);
        effectIn.setSkin (skin);
        configureAnalyzerWorker();
        repaint();
    }

    void parameterValueChanged (int, float) override
    {
        parameterStateDirty.store (true, std::memory_order_release);
    }

    void parameterGestureChanged (int, bool) override {}

    void visibilityChanged() override
    {
        updateAnalyzerVisibility();
    }

    void parentHierarchyChanged() override
    {
        updateAnalyzerVisibility();
    }

    void updateAnalyzerVisibility()
    {
        if (canRunAnalyzer())
        {
            configureAnalyzerWorker();
            analyzerWorker.startWorker();
            if (! isTimerRunning())
                startTimerHz (30);
        }
        else
        {
            stopTimer();
            analyzerWorker.stopWorker();
        }
    }

    void resized() override
    {
        shell.setBounds (getLocalBounds());
#if MAXXXTUDIO_EQ_STAGE4_UI
        const auto graph = display.getContentBounds();
        spectrum.setGraphSize (juce::roundToInt (graph.getWidth()),
                               juce::roundToInt (graph.getHeight()));
        spectrum.setDeviceScaleFactor (display.getDesktopScaleFactor());
#endif
        configureAnalyzerWorker();
        responseGraphCacheValid = false;
        refreshResponseGraphCache (display.getContentBounds());
    }

#if defined(MAXXXTUDIO_PREVIEW_RENDERER)
    float refreshForPreview()
    {
        configureAnalyzerWorker();
        const auto startedAt = juce::Time::getMillisecondCounter();
        while (analyzerWorker.imageVersion() == 0
               && juce::Time::getMillisecondCounter() - startedAt < 500)
            juce::Thread::sleep (2);
        timerCallback();
        return analyzerWorker.peakMagnitude();
    }

    bool validateAnalyzerLifecycleForPreview()
    {
        configureAnalyzerWorker();
        analyzerWorker.startWorker();
        const auto fail = [] (const juce::String& stage)
        {
            juce::Logger::writeToLog ("EQ analyzer lifecycle check failed: " + stage);
            return false;
        };

        const auto waitForImageAfter = [this] (std::uint64_t previousVersion)
        {
            const auto start = juce::Time::getMillisecondCounter();
            while (analyzerWorker.imageVersion() <= previousVersion
                   && juce::Time::getMillisecondCounter() - start < 1000)
                juce::Thread::sleep (1);
            return analyzerWorker.imageVersion() > previousVersion;
        };
        const auto waitUntilSettled = [this]
        {
            auto version = analyzerWorker.imageVersion();
            auto steadySince = juce::Time::getMillisecondCounter();
            const auto start = steadySince;
            while (juce::Time::getMillisecondCounter() - start < 2000)
            {
                juce::Thread::sleep (5);
                const auto nextVersion = analyzerWorker.imageVersion();
                const auto now = juce::Time::getMillisecondCounter();
                if (nextVersion != version)
                {
                    version = nextVersion;
                    steadySince = now;
                }
                else if (now - steadySince >= 100)
                    return true;
            }
            return false;
        };
        const auto feedBlock = [this] (int sampleCount, float frequency,
                                       bool silence, bool transient)
        {
            juce::AudioBuffer<float> buffer (2, sampleCount);
            for (int sample = 0; sample < sampleCount; ++sample)
            {
                auto value = silence ? 0.0f : 0.2f * std::sin (
                    juce::MathConstants<float>::twoPi * frequency
                    * static_cast<float> (sample) / 48000.0f);
                if (transient && sample == sampleCount / 2)
                    value += 0.9f;
                buffer.setSample (0, sample, value);
                buffer.setSample (1, sample, value);
            }
            juce::MidiBuffer midi;
            equalizer.processBlock (buffer, midi);
        };

        equalizer.prepareToPlay (48000.0, 64);
        auto version = analyzerWorker.imageVersion();
        constexpr std::array<int, 9> variableBlocks {
            64, 127, 256, 511, 1024, 31, 2048, 1536, 4096
        };
        for (const auto blockSize : variableBlocks)
            feedBlock (blockSize, 82.4f, false, false);
        if (! waitForImageAfter (version) || ! waitUntilSettled()
            || analyzerWorker.peakMagnitude() <= 0.0f)
            return fail ("variable-block bass");

        version = analyzerWorker.imageVersion();
        juce::Thread::sleep (160);
        if (analyzerWorker.imageVersion() != version)
            return fail ("stop hold");
        juce::Thread::sleep (160);
        if (analyzerWorker.imageVersion() != version)
            return fail ("pause hold");

        equalizer.prepareToPlay (48000.0, 512);
        juce::Thread::sleep (60);
        if (analyzerWorker.imageVersion() != version)
            return fail ("stream reset hold");

        for (int block = 0; block < 16; ++block)
            feedBlock (512, 8000.0f, false, false);
        if (! waitForImageAfter (version) || ! waitUntilSettled()
            || analyzerWorker.peakMagnitude() <= 0.0f)
            return fail ("high-frequency resume");
        version = analyzerWorker.imageVersion();

        equalizer.prepareToPlay (48000.0, 512);
        for (int block = 0; block < 16; ++block)
            feedBlock (512, 1000.0f, false, block == 0);
        if (! waitForImageAfter (version) || ! waitUntilSettled()
            || analyzerWorker.peakMagnitude() <= 0.0f)
            return fail ("transient");
        version = analyzerWorker.imageVersion();

        for (int block = 0; block < 16; ++block)
            feedBlock (512, 1000.0f, true, false);
        if (! waitForImageAfter (version) || ! waitUntilSettled())
            return fail ("silence decay");
        version = analyzerWorker.imageVersion();

        equalizer.prepareToPlay (48000.0, 8192);
        feedBlock (8192, 440.0f, false, false);
        if (! waitForImageAfter (version) || ! waitUntilSettled()
            || analyzerWorker.peakMagnitude() <= 0.0f)
            return fail ("final playback resume");
        return true;
    }

    std::array<double, 3> benchmarkForPreview (int iterations)
    {
        equalizer.prepareToPlay (48000.0, EqMasterProcessor::analyzerBufferSize);
        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
        {
            bandParameter (band, 0)->setValue (1.0f);
            bandParameter (band, 1)->setValue (0.12f + 0.1f * band);
            bandParameter (band, 2)->setValue (0.54f + 0.01f * (band % 3));
            bandParameter (band, 3)->setValue (0.42f + 0.02f * (band % 4));
        }
        selectedBands.fill (true);
        refreshResponseGraphCache (display.getContentBounds());
        refreshSelectedBand();

        juce::AudioBuffer<float> buffer (2, EqMasterProcessor::analyzerBufferSize);
        juce::MidiBuffer midi;
        const auto fillSignal = [&buffer]
        {
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                    buffer.setSample (channel, sample, 0.2f * std::sin (
                        juce::MathConstants<float>::twoPi * 440.0f * sample / 48000.0f));
        };
        for (int warmup = 0; warmup < 10; ++warmup)
        {
            fillSignal();
            equalizer.processBlock (buffer, midi);
            timerCallback();
        }

        const auto count = juce::jmax (1, iterations);
        double timerMicroseconds = 0.0;
        for (int iteration = 0; iteration < count; ++iteration)
        {
            fillSignal();
            equalizer.processBlock (buffer, midi);
            const auto start = std::chrono::steady_clock::now();
            timerCallback();
            timerMicroseconds += std::chrono::duration<double, std::micro> (
                std::chrono::steady_clock::now() - start).count();
        }

        juce::AudioBuffer<float> audioBlock (2, 512);
        const auto fillAudioBlock = [&audioBlock]
        {
            for (int channel = 0; channel < audioBlock.getNumChannels(); ++channel)
                for (int sample = 0; sample < audioBlock.getNumSamples(); ++sample)
                    audioBlock.setSample (channel, sample, 0.2f * std::sin (
                        juce::MathConstants<float>::twoPi * 440.0f * sample / 48000.0f));
        };
        const int audioIterations = count * 8;
        double processBlockMicroseconds = 0.0;
        for (int iteration = 0; iteration < audioIterations; ++iteration)
        {
            fillAudioBlock();
            const auto start = std::chrono::steady_clock::now();
            equalizer.processBlock (audioBlock, midi);
            processBlockMicroseconds += std::chrono::duration<double, std::micro> (
                std::chrono::steady_clock::now() - start).count();
        }

        juce::Image image (juce::Image::ARGB,
            juce::jmax (1, display.getWidth()), juce::jmax (1, display.getHeight()), true);
        juce::Graphics graphics (image);
        double paintMicroseconds = 0.0;
        for (int iteration = 0; iteration < count; ++iteration)
        {
            const auto start = std::chrono::steady_clock::now();
            display.paint (graphics);
            paintMicroseconds += std::chrono::duration<double, std::micro> (
                std::chrono::steady_clock::now() - start).count();
        }
        return { timerMicroseconds / count, paintMicroseconds / count,
                 processBlockMicroseconds / audioIterations };
    }
#endif

    void handleGraphMouseDown (const juce::MouseEvent& event)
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
                bandParameter (band, 4)->getValue() * 4.0f)), 0, 4);
            const auto gain = typeIndex <= 2 ? parameterPhysicalValue (band, 2) : 0.0;
            const auto x = graphXForFrequency (graph, frequency);
            const auto y = graphYForNode (graph, gain);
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
        parameterStateDirty.store (true, std::memory_order_release);
        int selectedCount = 0;
        for (const bool selected : selectedBands)
            if (selected)
                ++selectedCount;
        if (selectedCount == 1)
            bandButtons[static_cast<std::size_t> (selectedBand)]->setToggleState (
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

    void handleGraphMouseDrag (const juce::MouseEvent& event)
    {
        const auto graph = responseGraphBounds();
        if (selectingMarquee)
        {
            marqueeTo = event.position;
            updateMarqueeSelection (graph);
            display.repaint();
        }
        else if (draggingNode)
            updateSelectedNodes (event.position, graph);
    }

    void handleGraphMouseUp (const juce::MouseEvent&)
    {
        applyPendingParameterUpdates();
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
        display.repaint();
    }

private:
    struct ResponseGraphCacheKey
    {
        std::array<float, EqMasterProcessor::bandCount * 6 + 1> parameters {};
        int selectedBand = -1, width = 0, height = 0;
        float x = 0.0f, y = 0.0f, scale = 1.0f;
        double sampleRate = 0.0;
        bool operator== (const ResponseGraphCacheKey&) const = default;
    };

    bool refreshResponseGraphCache (juce::Rectangle<float> graph)
    {
        if (graph.isEmpty())
            return false;

        ResponseGraphCacheKey key;
        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
            for (int offset = 0; offset < 6; ++offset)
                key.parameters[static_cast<std::size_t> (band * 6 + offset)]
                    = bandParameter (band, offset)->getValue();
        key.parameters.back() = outputGainParameter->getValue();
        key.selectedBand = selectedBand;
        key.width = juce::roundToInt (graph.getWidth());
        key.height = juce::roundToInt (graph.getHeight());
        key.x = graph.getX();
        key.y = graph.getY();
        key.scale = display.getDesktopScaleFactor();
        key.sampleRate = equalizer.getSampleRate();
        if (responseGraphCacheValid && responseGraphCacheKey == key)
            return false;

        using Coefficients = juce::dsp::IIR::Coefficients<double>;
        std::array<std::array<Coefficients::Ptr, 4>,
                   EqMasterProcessor::bandCount> coefficients {};
        std::array<int, EqMasterProcessor::bandCount> stageCounts {};
        std::array<bool, EqMasterProcessor::bandCount> enabledBands {};
        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
        {
            const auto offset = static_cast<std::size_t> (band * 6);
            enabledBands[static_cast<std::size_t> (band)]
                = key.parameters[offset] >= 0.5f;
            if (! enabledBands[static_cast<std::size_t> (band)])
                continue;

            const double centre = 20.0 * std::pow (1000.0, key.parameters[offset + 1]);
            const double gain = key.parameters[offset + 2] * 36.0 - 18.0;
            const double quality = 0.1 * std::pow (100.0, key.parameters[offset + 3]);
            const int typeIndex = std::clamp (static_cast<int> (std::round (
                key.parameters[offset + 4] * 4.0f)), 0, 4);
            const int slopeIndex = std::clamp (static_cast<int> (std::round (
                key.parameters[offset + 5] * 2.0f)), 0, 2);
            if (typeIndex <= 2 && std::abs (gain) < 0.001)
                continue;
            const auto bandCoefficients = makeBandCoefficients (
                typeIndex, slopeIndex, centre, gain, quality, key.sampleRate,
                stageCounts[static_cast<std::size_t> (band)]);
            for (int stage = 0; stage < stageCounts[static_cast<std::size_t> (band)]; ++stage)
            {
                const auto& c = bandCoefficients[static_cast<std::size_t> (stage)];
                coefficients[static_cast<std::size_t> (band)]
                            [static_cast<std::size_t> (stage)] = new Coefficients (
                    c.b0, c.b1, c.b2, 1.0, c.a1, c.a2);
            }
        }

        responsePath.clear();
        selectedBandResponsePath.clear();
        const auto plot = frequencyPlotBounds (graph);
        const int pointCount = juce::jlimit (
            2, 2048, juce::roundToInt (plot.getWidth() * 0.5f) + 1);
        std::vector<double> frequencies (static_cast<std::size_t> (pointCount));
        std::vector<double> magnitudes (static_cast<std::size_t> (pointCount));
        std::vector<double> totalGains (static_cast<std::size_t> (pointCount),
                                        key.parameters.back() * 48.0 - 24.0);
        std::vector<double> selectedGains (static_cast<std::size_t> (pointCount), 0.0);
        for (int point = 0; point < pointCount; ++point)
        {
            frequencies[static_cast<std::size_t> (point)] = 20.0 * std::pow (
                1000.0, static_cast<double> (point) / (pointCount - 1));
        }
        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
        {
            if (! enabledBands[static_cast<std::size_t> (band)])
                continue;
            for (int stage = 0; stage < stageCounts[static_cast<std::size_t> (band)]; ++stage)
            {
                coefficients[static_cast<std::size_t> (band)]
                            [static_cast<std::size_t> (stage)]
                    ->getMagnitudeForFrequencyArray (
                        frequencies.data(), magnitudes.data(), frequencies.size(),
                        key.sampleRate);
                for (int point = 0; point < pointCount; ++point)
                {
                    const auto gainDb = juce::Decibels::gainToDecibels (
                        magnitudes[static_cast<std::size_t> (point)], -120.0);
                    totalGains[static_cast<std::size_t> (point)] += gainDb;
                    if (band == key.selectedBand)
                        selectedGains[static_cast<std::size_t> (point)] += gainDb;
                }
            }
        }

        for (int point = 0; point < pointCount; ++point)
        {
            const float x = plot.getX() + plot.getWidth()
                * static_cast<float> (point) / static_cast<float> (pointCount - 1);
            const float y = graphYForGain (
                graph, juce::jlimit (-12.0, 12.0, totalGains[static_cast<std::size_t> (point)]));
            const float selectedY = graphYForGain (
                graph, juce::jlimit (-12.0, 12.0,
                    selectedGains[static_cast<std::size_t> (point)]));
            if (point == 0)
            {
                responsePath.startNewSubPath (x, y);
                selectedBandResponsePath.startNewSubPath (x, selectedY);
            }
            else
            {
                responsePath.lineTo (x, y);
                selectedBandResponsePath.lineTo (x, selectedY);
            }
        }

        renderResponseCurveImage (graph);
        responseGraphCacheKey = key;
        responseGraphCacheValid = true;
        return true;
    }

    void renderResponseCurveImage (juce::Rectangle<float> graph)
    {
        const auto scale = juce::jmax (1.0f, display.getDesktopScaleFactor());
        const auto pixelWidth = juce::jmax (1, juce::roundToInt (graph.getWidth() * scale));
        const auto pixelHeight = juce::jmax (1, juce::roundToInt (graph.getHeight() * scale));
        auto image = juce::Image (juce::Image::ARGB, pixelWidth, pixelHeight, true);
        juce::Graphics graphics (image);
        graphics.addTransform (juce::AffineTransform::scale (scale));

#if MAXXXTUDIO_EQ_STAGE4_UI
        auto selectedFill = selectedBandResponsePath;
        const auto unityY = graphYForGain (graph, 0.0);
        const auto plot = frequencyPlotBounds (graph);
        selectedFill.lineTo (plot.getRight(), unityY);
        selectedFill.lineTo (plot.getX(), unityY);
        selectedFill.closeSubPath();
        graphics.setColour (bandColour (selectedBand).withAlpha (0.18f));
        auto localFill = selectedFill;
        localFill.applyTransform (
            juce::AffineTransform::translation (-graph.getX(), -graph.getY()));
        graphics.fillPath (localFill);

        auto localResponse = responsePath;
        localResponse.applyTransform (
            juce::AffineTransform::translation (-graph.getX(), -graph.getY()));
        const auto champagne = display.getSkin().lavaCoreToken;
        graphics.setColour (champagne.withAlpha (0.20f));
        graphics.strokePath (localResponse, juce::PathStrokeType (5.0f));
        graphics.setColour (champagne.withAlpha (0.94f));
        graphics.strokePath (localResponse, juce::PathStrokeType (2.0f));
#else
        auto localResponse = responsePath;
        localResponse.applyTransform (
            juce::AffineTransform::translation (-graph.getX(), -graph.getY()));
        graphics.setColour (theme::accent());
        graphics.strokePath (localResponse, juce::PathStrokeType (2.0f));
#endif
        responseCurveImage = std::move (image);
    }

    void refreshOutputGain()
    {
        if (outputGainControl != nullptr && outputGainParameter != nullptr)
        {
            const auto value = static_cast<double> (outputGainParameter->getValue());
            if (std::abs (outputGainControl->getSlider().getValue() - value) > 1.0e-6)
                outputGainControl->getSlider().setValue (
                    value, juce::dontSendNotification);
            outputGainControl->refreshValueDisplay();
        }
    }

    void selectCategoryForCurrentPreset()
    {
        if (presetManager == nullptr)
            return;
        const auto presetIndex = presetManager->getCurrentPresetIndex();
        if (presetIndex < 0 || presetIndex >= presetCategoryNames.size())
            return;
        const auto categoryIndex = factoryCategories.indexOf (
            presetCategoryNames[presetIndex]);
        if (categoryIndex >= 0)
            category.setSelectedId (categoryIndex + 1, juce::dontSendNotification);
    }

    void movePresetWithinSelectedCategory (int direction)
    {
        if (presetManager == nullptr || direction == 0)
            return;

        const auto categoryIndex = category.getSelectedId() - 1;
        if (! juce::isPositiveAndBelow (categoryIndex, factoryCategories.size()))
            return;

        const auto currentIndex = presetManager->getCurrentPresetIndex();
        if (! juce::isPositiveAndBelow (currentIndex, presetCategoryNames.size())
            || presetCategoryNames[currentIndex] != factoryCategories[categoryIndex])
            return;

        for (auto index = currentIndex + direction;
             juce::isPositiveAndBelow (index, presetCategoryNames.size());
             index += direction)
        {
            if (presetCategoryNames[index] != factoryCategories[categoryIndex])
                continue;
            if (shell.onPresetChanged)
                shell.onPresetChanged (index);
            return;
        }
    }

    juce::Colour bandColour (int band) const
    {
        return mx::MxSkin::eqBandColors[static_cast<std::size_t> (
            std::clamp (band, 0, EqMasterProcessor::bandCount - 1))];
    }

    void mouseDoubleClick (const juce::MouseEvent& event) override
    {
        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
            if (event.eventComponent == bandButtons[static_cast<std::size_t> (band)].get())
            {
                resetBand (band);
                return;
            }
    }

    void layoutControls()
    {
        const auto bounds = body.getLocalBounds();
        constexpr int buttonGap = 4;
        constexpr int buttonHeight = 24;
        const int buttonWidth = (bounds.getWidth()
                                 - buttonGap * (EqMasterProcessor::bandCount - 1))
                              / EqMasterProcessor::bandCount;
        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
        {
            const int x = band * (buttonWidth + buttonGap);
            const int width = band + 1 == EqMasterProcessor::bandCount
                ? bounds.getRight() - x : buttonWidth;
            bandButtons[static_cast<std::size_t> (band)]->setBounds (
                x, 0, width, buttonHeight);
#if MAXXXTUDIO_EQ_STAGE4_UI
            bandButtonAccents[static_cast<std::size_t> (band)]->setBounds (
                0, 0, width, buttonHeight);
#endif
        }

        constexpr int stripHeight = 86;
        const int stripY = bounds.getHeight() - stripHeight;
        constexpr int comboHeight = 28;
        constexpr int controlGap = 2;
        constexpr int channelWidth = 74;
        int x = 0;
        constexpr int knobCellWidth = 62;
        const int knobsX = bounds.getRight() - 4 * knobCellWidth;
        const int analyzerWidth = juce::jmax (
            80, juce::jmin (110, knobsX - 4 * controlGap - 64 - 72
                                  - channelWidth - 40));
        type.setBounds (x, stripY + (stripHeight - comboHeight) / 2, 64, comboHeight);
        x += 64 + controlGap;
        slope.setBounds (x, stripY + (stripHeight - comboHeight) / 2, 72, comboHeight);
        x += 72 + controlGap;
        channelMode.setBounds (x, stripY + (stripHeight - comboHeight) / 2,
                               channelWidth, comboHeight);
        x += channelWidth + controlGap;
        analyzerMode.setBounds (x, stripY + (stripHeight - comboHeight) / 2,
                                analyzerWidth, comboHeight);
        x += analyzerWidth + controlGap;
        resetAnalyzerButton.setBounds (
            x, stripY + (stripHeight - comboHeight) / 2, 40, comboHeight);

        for (std::size_t index = 0; index < controls.size(); ++index)
            controls[index]->setBounds (
                knobsX + static_cast<int> (index) * knobCellWidth,
                stripY, knobCellWidth, stripHeight);
        if (outputGainControl != nullptr)
            outputGainControl->setBounds (
                knobsX + 3 * knobCellWidth, stripY, knobCellWidth, stripHeight);
    }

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
                bandParameter (band, 4)->getValue() * 4.0f)), 0, 4);
            const auto gain = typeIndex <= 2 ? parameterPhysicalValue (band, 2) : 0.0;
            const juce::Point<float> point (
                graphXForFrequency (graph, frequency), graphYForNode (graph, gain));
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
            parameterStateDirty.store (true, std::memory_order_release);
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
        if (auto* parameter = bandParameter (band, offset))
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
        std::array<float, 5> parameterValues {};
        for (int index = 0; index < static_cast<int> (parameterValues.size()); ++index)
            parameterValues[static_cast<std::size_t> (index)]
                = selectedParameter (index + 1)->getValue();
        if (selectedDisplayStateValid && lastDisplayedBand == selectedBand
            && lastDisplayedSelectedParameters == parameterValues)
            return;

        const int filterType = std::clamp (static_cast<int> (
            std::round (parameterValues[3] * 4.0f)), 0, 4);
#if MAXXXTUDIO_EQ_STAGE4_UI
        const auto selectedColour = bandColour (selectedBand);
        for (auto& control : controls)
            control->setValueAccentColour (selectedColour);
#endif
        for (std::size_t index = 0; index < controls.size(); ++index)
        {
            if (auto* parameter = selectedParameter (static_cast<int> (index) + 1))
            {
                controls[index]->getSlider().setDoubleClickReturnValue (
                    true, parameter->getDefaultValue());
                controls[index]->getSlider().setValue (
                    parameter->getValue(), juce::dontSendNotification);
                controls[index]->refreshValueDisplay();
            }
            controls[index]->setVisible (index != 1 || filterType <= 2);
        }
        type.setSelectedId (filterType + 1, juce::dontSendNotification);
        slope.setSelectedId (static_cast<int> (std::round (
            selectedParameter (5)->getValue() * 2.0f)) + 1, juce::dontSendNotification);
        slope.setEnabled (filterType >= 3);
#if MAXXXTUDIO_EQ_STAGE4_UI
        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
        {
            auto& accent = *bandButtonAccents[static_cast<std::size_t> (band)];
            accent.setAccentColour (bandColour (band));
            accent.setSelected (band == selectedBand);
        }
#endif
        lastDisplayedBand = selectedBand;
        lastDisplayedSelectedParameters = parameterValues;
        selectedDisplayStateValid = true;
    }

    void refreshBandPads()
    {
        std::array<bool, EqMasterProcessor::bandCount> enabledStates {};
        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
            enabledStates[static_cast<std::size_t> (band)] = isBandEnabled (band);
        if (bandPadStateValid && enabledStates == lastDisplayedBandEnabledStates)
            return;

        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
        {
            const auto number = juce::String (band + 1);
            auto& button = *bandButtons[static_cast<std::size_t> (band)];
            const auto text = enabledStates[static_cast<std::size_t> (band)]
                ? number : number + " OFF";
            if (button.getButtonText() != text)
                button.setButtonText (text);
        }
        lastDisplayedBandEnabledStates = enabledStates;
        bandPadStateValid = true;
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
        display.repaint();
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
            parameterStateDirty.store (true, std::memory_order_release);
            refreshSelectedBand();
            display.repaint();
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
        parameterStateDirty.store (true, std::memory_order_release);
        refreshBandPads();
        display.repaint();
    }

    juce::AudioProcessorParameter* bandParameter (int band, int offset) const
    {
        if (! juce::isPositiveAndBelow (band, EqMasterProcessor::bandCount)
            || ! juce::isPositiveAndBelow (offset, 6))
            return nullptr;
        return bandParameters[static_cast<std::size_t> (band)]
                             [static_cast<std::size_t> (offset)];
    }

    juce::Rectangle<float> responseGraphBounds() const
    {
        return graphBounds;
    }

    static float graphXForFrequency (juce::Rectangle<float> graph, double frequency)
    {
        const auto plot = frequencyPlotBounds (graph);
        const double normalized = std::log (std::clamp (frequency, 20.0, 20000.0) / 20.0)
                                / std::log (1000.0);
        return plot.getX() + static_cast<float> (normalized) * plot.getWidth();
    }

    static juce::Rectangle<float> frequencyPlotBounds (
        juce::Rectangle<float> graph)
    {
        const auto leftInset = juce::jmin (
            mx::MxEqSpectrum::frequencyPlotLeftInset,
            juce::jmax (0.0f, graph.getWidth() - 1.0f));
        const auto plotLeft = graph.getX() + leftInset;
        const auto plotRight = graph.getRight() - 1.0f;
        return { plotLeft, graph.getY(),
                 juce::jmax (0.0f, plotRight - plotLeft), graph.getHeight() };
    }

    static float graphYForGain (juce::Rectangle<float> graph, double gain)
    {
        return graph.getCentreY() - static_cast<float> (gain / 12.0) * graph.getHeight() * 0.5f;
    }

    static float graphYForNode (juce::Rectangle<float> graph, double gain)
    {
        constexpr float nodeClearance = 10.0f;
        return juce::jlimit (graph.getY() + nodeClearance,
                             graph.getBottom() - nodeClearance,
                             graphYForGain (graph, gain));
    }

    void updateSelectedNode (juce::Point<float> point, juce::Rectangle<float> graph)
    {
        const auto plot = frequencyPlotBounds (graph);
        const float x = juce::jlimit (plot.getX(), plot.getRight(), point.x);
        const float y = juce::jlimit (graph.getY(), graph.getBottom(), point.y);
        const float normalizedFrequency = (x - plot.getX())
            / juce::jmax (1.0f, plot.getWidth());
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
        refreshSelectedBand();
        display.repaint();
    }

    void updateSelectedNodes (juce::Point<float> point, juce::Rectangle<float> graph)
    {
        const auto plot = frequencyPlotBounds (graph);
        const float deltaX = (point.x - dragStart.x) / juce::jmax (1.0f, plot.getWidth());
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
            pendingNodeFrequencyValues[static_cast<std::size_t> (band)] =
                static_cast<float> (std::log (frequency / 20.0) / std::log (1000.0));

            if (currentFilterType() <= 2)
            {
                const float gain = juce::jlimit (
                    -12.0f, 12.0f,
                    dragStartGain[static_cast<std::size_t> (band)] - deltaY * 12.0f);
                pendingNodeGainValues[static_cast<std::size_t> (band)] =
                    (gain + 18.0f) / 36.0f;
                pendingNodeGainUpdates[static_cast<std::size_t> (band)] = true;
            }
            pendingNodeFrequencyUpdates[static_cast<std::size_t> (band)] = true;
        }
        pendingNodeUpdate = true;
    }

    void applyPendingParameterUpdates()
    {
        bool changed = false;
        if (pendingNodeUpdate)
        {
            for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
            {
                const auto index = static_cast<std::size_t> (band);
                if (! isBandEnabled (band))
                    continue;
                if (pendingNodeFrequencyUpdates[index])
                    if (auto* parameter = bandParameter (band, 1))
                        parameter->setValue (pendingNodeFrequencyValues[index]);
                if (pendingNodeGainUpdates[index])
                    if (auto* parameter = bandParameter (band, 2))
                        parameter->setValue (pendingNodeGainValues[index]);
                pendingNodeFrequencyUpdates[index] = false;
                pendingNodeGainUpdates[index] = false;
            }
            pendingNodeUpdate = false;
            changed = true;
        }

        for (std::size_t index = 0; index < pendingKnobUpdates.size(); ++index)
        {
            if (! pendingKnobUpdates[index])
                continue;
            const auto value = pendingKnobValues[index];
            if (index == 0)
                setSelectedFrequenciesFromKnob (value);
            else if (auto* parameter = selectedParameter (static_cast<int> (index) + 1))
                parameter->setValue (value);
            pendingKnobUpdates[index] = false;
            changed = true;
        }

        if (pendingOutputGainUpdate && outputGainParameter != nullptr)
        {
            outputGainParameter->setValueNotifyingHost (pendingOutputGainValue);
            pendingOutputGainUpdate = false;
            changed = true;
        }

        if (changed)
        {
            parameterStateDirty.store (true, std::memory_order_release);
            refreshSelectedBand();
        }
    }

    void drawResponseGraph (juce::Graphics& g, juce::Rectangle<float> graph)
    {
#if MAXXXTUDIO_EQ_STAGE4_UI
        spectrum.drawInto (g, graph);
#else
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
            auto labelBounds = juce::Rectangle<float> (
                x - 20.0f, graph.getBottom() - 17.0f, 40.0f, 14.0f);
            if (frequency == frequencies.front())
                labelBounds.setX (graph.getX());
            else if (frequency == frequencies.back())
                labelBounds.setX (graph.getRight() - labelBounds.getWidth());
            g.drawText (label, labelBounds, juce::Justification::centred);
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
#endif

        if (responseCurveImage.isValid())
            g.drawImage (responseCurveImage, graph);

        for (int band = 0; band < EqMasterProcessor::bandCount; ++band)
        {
            if (! isBandEnabled (band))
                continue;
            const auto frequency = parameterPhysicalValue (band, 1);
            const auto* filterType = bandParameter (band, 4);
            const auto gain = filterType != nullptr
                && static_cast<int> (std::round (filterType->getValue() * 4.0f)) <= 2
                ? parameterPhysicalValue (band, 2) : 0.0;
            const auto centre = juce::Point<float> (
                graphXForFrequency (graph, frequency), graphYForNode (graph, gain));
            const bool isSelected = selectedBands[static_cast<std::size_t> (band)];
            g.setColour (bandColour (band));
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
#if MAXXXTUDIO_EQ_STAGE4_UI
        if (draggingNode)
        {
            const auto frequency = selectedParameter (1);
            const auto gain = selectedParameter (2);
            const auto quality = selectedParameter (3);
            const auto text = (frequency != nullptr
                ? frequency->getText (frequency->getValue(), 24) : juce::String())
                + "  " + (gain != nullptr
                    ? gain->getText (gain->getValue(), 24) : juce::String())
                + "  Q " + (quality != nullptr
                    ? quality->getText (quality->getValue(), 24) : juce::String());
            g.setFont (Fonts::mono (Fonts::TextTokens::valueText));
            const auto width = juce::jmin (
                graph.getWidth() - 12.0f, static_cast<float> (text.length()) * 7.0f + 16.0f);
            const auto nodeX = graphXForFrequency (graph, parameterPhysicalValue (selectedBand, 1));
            const auto nodeY = graphYForNode (graph, parameterPhysicalValue (selectedBand, 2));
            constexpr float tooltipHeight = 22.0f;
            constexpr float tooltipGap = 8.0f;
            const auto tooltipY = nodeY > graph.getCentreY()
                ? nodeY - tooltipHeight - tooltipGap : nodeY + tooltipGap;
            const auto tooltipTop = graph.getY() + 22.0f;
            const auto tooltipBottom = graph.getBottom() - 20.0f - tooltipHeight;
            auto tooltip = juce::Rectangle<float> (
                juce::jlimit (graph.getX(), graph.getRight() - width, nodeX + 10.0f),
                juce::jlimit (tooltipTop, tooltipBottom, tooltipY),
                width, tooltipHeight);
            g.setColour (display.getSkin().panelBottom.withAlpha (0.96f));
            g.fillRoundedRectangle (tooltip, 4.0f);
            g.setColour (display.getSkin().lavaCoreToken.withAlpha (0.90f));
            g.drawRoundedRectangle (tooltip, 4.0f, 1.0f);
            g.setColour (display.getSkin().textPrimary);
            g.drawText (text, tooltip.toNearestInt().reduced (6, 0),
                        juce::Justification::centredLeft);
        }
#endif
        if (selectingMarquee)
        {
            g.setColour (theme::accent().withAlpha (0.12f));
            g.fillRect (marqueeRectangle());
            g.setColour (theme::accent());
            g.drawRect (marqueeRectangle(), 1.0f);
        }
    }

    void configureAnalyzerWorker()
    {
#if MAXXXTUDIO_EQ_STAGE4_UI
        const auto graph = display.getContentBounds();
        const auto scale = display.getDesktopScaleFactor();
        spectrum.setGraphSize (juce::roundToInt (graph.getWidth()),
                               juce::roundToInt (graph.getHeight()));
        spectrum.setDeviceScaleFactor (scale);
        const auto mode = analyzerDisplayMode == 2
            ? mx::MxEqSpectrum::DisplayMode::preAndPost
            : analyzerDisplayMode == 1 ? mx::MxEqSpectrum::DisplayMode::post
                                       : mx::MxEqSpectrum::DisplayMode::pre;
        spectrum.setDisplayMode (mode, false);
        analyzerWorker.setConfiguration (
            juce::roundToInt (graph.getWidth()), juce::roundToInt (graph.getHeight()),
            scale, display.getSkin(), mode);
#endif
    }

    void timerCallback() override
    {
        if (! canRunAnalyzer())
        {
            stopTimer();
            analyzerWorker.stopWorker();
            return;
        }

        applyPendingParameterUpdates();
        bool displayNeedsRepaint = false;
        if (parameterStateDirty.exchange (false, std::memory_order_acq_rel))
        {
            displayNeedsRepaint = refreshResponseGraphCache (display.getContentBounds());
            refreshSelectedBand();
            refreshBandPads();
            refreshOutputGain();
            syncEffectIn();
            shell.setABState (equalizer.activeABSlot() == 1, juce::dontSendNotification);
            if (modeParameter != nullptr)
            {
                const int selectedId = static_cast<int> (
                    std::round (modeParameter->getValue() * 2.0f)) + 1;
                if (channelMode.getSelectedId() != selectedId)
                    channelMode.setSelectedId (selectedId, juce::dontSendNotification);
            }
            if (analyzerModeParameter != nullptr && analyzerDisplayMode != 2)
            {
                const int nextMode = static_cast<int> (
                    std::round (analyzerModeParameter->getValue()));
                if (analyzerDisplayMode != nextMode)
                {
                    analyzerDisplayMode = nextMode;
                    analyzerMode.setSelectedId (analyzerDisplayMode + 1,
                                                juce::dontSendNotification);
                    configureAnalyzerWorker();
                    displayNeedsRepaint = true;
                }
            }
        }

        const auto version = analyzerWorker.imageVersion();
        if (version != displayedAnalyzerImageVersion)
        {
            spectrum.setAnalyzerImage (analyzerWorker.latestImage());
            displayedAnalyzerImageVersion = version;
            displayNeedsRepaint = true;
        }
        if (displayNeedsRepaint)
            display.repaint (display.getLocalBounds());
    }

    bool canRunAnalyzer() const
    {
        const auto* peer = getPeer();
        return isShowing() && (peer == nullptr || ! peer->isMinimised());
    }

    EqMasterProcessor& equalizer;
    EqAnalyzerWorker analyzerWorker;
    mx::MxToggle effectIn { juce::String() };
    mx::MxGlassDisplay display;
    mx::MxEqSpectrum spectrum;
    EqMasterControlsBody body;
    std::array<std::unique_ptr<mx::MxButton>, EqMasterProcessor::bandCount> bandButtons;
#if MAXXXTUDIO_EQ_STAGE4_UI
    std::array<std::unique_ptr<mx::MxEqBandButtonAccent>,
               EqMasterProcessor::bandCount> bandButtonAccents;
#endif
    mx::MxComboBox type, slope, channelMode, analyzerMode, category { "eq_preset_category" };
    juce::TextButton bypass, ab;
    mx::MxButton resetAnalyzerButton { "Reset" };
    std::array<std::array<juce::AudioProcessorParameter*, 6>,
               EqMasterProcessor::bandCount> bandParameters {};
    juce::AudioProcessorParameter* outputGainParameter = nullptr;
    juce::AudioProcessorParameter* modeParameter = nullptr;
    juce::AudioProcessorParameter* analyzerModeParameter = nullptr;
    juce::AudioProcessorParameter* bypassParameter = nullptr;
    std::vector<std::unique_ptr<mx::MxKnob>> controls;
    std::unique_ptr<mx::MxKnob> outputGainControl;
    juce::StringArray factoryCategories, presetCategoryNames;
    std::vector<int> categoryPresetIndices;
    juce::Rectangle<float> graphBounds;
    int selectedBand = 0;
    int analyzerDisplayMode = 0;
    std::uint64_t displayedAnalyzerImageVersion = 0;
    bool draggingNode = false;
    bool selectingMarquee = false;
    bool selectedDisplayStateValid = false;
    bool bandPadStateValid = false;
    juce::Point<float> marqueeFrom, marqueeTo, dragStart;
    std::array<bool, EqMasterProcessor::bandCount> selectedBands {};
    std::array<bool, EqMasterProcessor::bandCount> lastDisplayedBandEnabledStates {};
    std::array<float, 5> lastDisplayedSelectedParameters {};
    std::array<float, EqMasterProcessor::bandCount> dragStartFrequency {};
    std::array<float, EqMasterProcessor::bandCount> dragStartGain {};
    std::array<float, EqMasterProcessor::bandCount> pendingNodeFrequencyValues {};
    std::array<float, EqMasterProcessor::bandCount> pendingNodeGainValues {};
    std::array<bool, EqMasterProcessor::bandCount> pendingNodeFrequencyUpdates {};
    std::array<bool, EqMasterProcessor::bandCount> pendingNodeGainUpdates {};
    std::array<float, 3> pendingKnobValues {};
    std::array<bool, 3> pendingKnobUpdates {};
    float pendingOutputGainValue = 0.0f;
    bool pendingOutputGainUpdate = false;
    bool pendingNodeUpdate = false;
    int lastDisplayedBand = -1;
    std::atomic<bool> parameterStateDirty { false };
    ResponseGraphCacheKey responseGraphCacheKey;
    juce::Path responsePath, selectedBandResponsePath;
    juce::Image responseCurveImage;
    bool responseGraphCacheValid = false;
    mx::MxPluginShell shell;
    std::unique_ptr<mx::MxPresetManager> presetManager;
    std::unique_ptr<mx::MxPresetController> presetController;
};
}

#if defined(MAXXXTUDIO_PREVIEW_RENDERER)
float refreshNativeEffectEditorForPreview (juce::AudioProcessorEditor* editor)
{
    if (auto* compressor = dynamic_cast<CompMasterEditor*> (editor))
    {
        compressor->refreshForPreview();
        return 0.0f;
    }
    else if (auto* equalizer = dynamic_cast<EqMasterEditor*> (editor))
        return equalizer->refreshForPreview();
    return 0.0f;
}

bool validateNativeEffectAnalyzerForPreview (juce::AudioProcessorEditor* editor)
{
    if (auto* equalizer = dynamic_cast<EqMasterEditor*> (editor))
        return equalizer->validateAnalyzerLifecycleForPreview();
    return true;
}

std::array<double, 3> benchmarkEqMasterEditorForPreview (
    juce::AudioProcessorEditor* editor, int iterations)
{
    if (auto* equalizer = dynamic_cast<EqMasterEditor*> (editor))
        return equalizer->benchmarkForPreview (iterations);
    return {};
}
#endif

CompMasterProcessor::CompMasterProcessor()
    : juce::AudioProcessor (BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
    , scopeMinimums (std::make_unique<std::atomic<float>[]> (scopeBufferSize))
    , scopeMaximums (std::make_unique<std::atomic<float>[]> (scopeBufferSize))
    , scopeGainReductions (std::make_unique<std::atomic<float>[]> (scopeBufferSize))
{
    addParameter (new EffectParameter ("threshold", "Threshold", 0.7f, 0.7f,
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
        xml->setAttribute ("presetName", presetName);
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
            presetName = xml->getStringAttribute ("presetName");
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
    addParameter (new EffectParameter ("output_gain", "Output Gain", 0.5f, 0.5f,
                                       EffectParameter::Kind::OutputGain));
    addParameter (new EffectParameter ("analyzer_mode", "Analyzer", 1.0f, 1.0f,
                                       EffectParameter::Kind::Toggle));
    initializeABState (*this, abState);
}

void EqMasterProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = std::max (newSampleRate, 1.0);
    analyzerSampleRate.store (static_cast<float> (sampleRate), std::memory_order_release);
    states = {};
    lastFilterTypes.fill (-1);
    lastFilterSlopes.fill (-1);
    cachedCoefficientsValid.fill (false);
    analyzerWritePosition.store (0, std::memory_order_relaxed);
    analyzerTotalSamples.store (0, std::memory_order_relaxed);
    nextAnalyzerNotification.store (analyzerBufferSize, std::memory_order_relaxed);
    analyzerDataAvailable.signal();
    for (auto& sample : analyzerPre)
        sample.store (0.0f, std::memory_order_relaxed);
    for (auto& sample : analyzerPost)
        sample.store (0.0f, std::memory_order_relaxed);
    for (auto& peak : outputPeaks)
        peak.store (0.0f, std::memory_order_relaxed);
}

void EqMasterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    std::array<bool, bandCount> enabledBands {};
    const auto& parameters = getParameters();
    const int mode = std::clamp (static_cast<int> (std::round (
        parameters[bandCount * 6]->getValue() * 2.0f)), 0, 2);
    const bool bypass = parameters[bandCount * 6 + 1]->getValue() >= 0.5f;
    const double outputGain = juce::Decibels::decibelsToGain (
        parameters[bandCount * 6 + 2]->getValue() * 48.0f - 24.0f);
    bool hasActiveBands = false;
    for (int band = 0; band < bandCount; ++band)
    {
        const int offset = band * 6;
        enabledBands[static_cast<std::size_t> (band)] = parameters[offset]->getValue() >= 0.5f;
        const float normalizedFrequency = parameters[offset + 1]->getValue();
        const float normalizedGain = parameters[offset + 2]->getValue();
        const float normalizedQuality = parameters[offset + 3]->getValue();
        const int type = std::clamp (static_cast<int> (std::round (
            parameters[offset + 4]->getValue() * 4.0f)), 0, 4);
        const int slope = std::clamp (static_cast<int> (std::round (
            parameters[offset + 5]->getValue() * 2.0f)), 0, 2);
        const auto bandIndex = static_cast<std::size_t> (band);
        const bool typeChanged = type != lastFilterTypes[bandIndex];
        const bool slopeChanged = slope != lastFilterSlopes[bandIndex];
        if (typeChanged || slopeChanged)
        {
            states[bandIndex] = {};
            lastFilterTypes[bandIndex] = type;
            lastFilterSlopes[bandIndex] = slope;
        }
        if (! cachedCoefficientsValid[bandIndex] || typeChanged || slopeChanged
            || normalizedFrequency != lastNormalizedFrequencies[bandIndex]
            || normalizedGain != lastNormalizedGains[bandIndex]
            || normalizedQuality != lastNormalizedQualities[bandIndex])
        {
            const double frequency = 20.0 * std::pow (1000.0, normalizedFrequency);
            const double gain = normalizedGain * 36.0 - 18.0;
            const double quality = 0.1 * std::pow (100.0, normalizedQuality);
            int stageCount = 0;
            const auto coefficients = makeBandCoefficients (
                type, slope, frequency, gain, quality, sampleRate, stageCount);
            cachedStageCounts[bandIndex] = stageCount;
            for (int stage = 0; stage < stageCount; ++stage)
            {
                const auto& coefficient = coefficients[static_cast<std::size_t> (stage)];
                cachedCoefficients[bandIndex][static_cast<std::size_t> (stage)] = {
                    coefficient.b0, coefficient.b1, coefficient.b2,
                    coefficient.a1, coefficient.a2
                };
            }
            lastNormalizedFrequencies[bandIndex] = normalizedFrequency;
            lastNormalizedGains[bandIndex] = normalizedGain;
            lastNormalizedQualities[bandIndex] = normalizedQuality;
            cachedCoefficientsValid[bandIndex] = true;
        }
        const double gain = normalizedGain * 36.0 - 18.0;
        enabledBands[bandIndex] = enabledBands[bandIndex]
            && (type > 2 || std::abs (gain) > 0.0001);
        hasActiveBands = hasActiveBands || enabledBands[bandIndex];
    }

    if (buffer.getNumChannels() == 0)
        return;

    auto processChannel = [&] (double value, int channel)
    {
        for (int band = 0; band < bandCount; ++band)
        {
            if (! enabledBands[static_cast<std::size_t> (band)])
                continue;
            for (int stage = 0; stage < cachedStageCounts[static_cast<std::size_t> (band)]; ++stage)
            {
                const auto& c = cachedCoefficients[static_cast<std::size_t> (band)]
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
    float blockPeakLeft = 0.0f;
    float blockPeakRight = 0.0f;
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
            if (! hasActiveBands)
            {
                outputLeft = inputLeft;
                outputRight = inputRight;
            }
            else if (mode == 0)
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
            outputLeft *= outputGain;
            outputRight *= outputGain;
        }
        left[sample] = static_cast<float> (outputLeft);
        if (channels > 1)
            right[sample] = static_cast<float> (outputRight);
        blockPeakLeft = std::max (blockPeakLeft, static_cast<float> (std::abs (outputLeft)));
        blockPeakRight = std::max (blockPeakRight, static_cast<float> (std::abs (outputRight)));
        analyzerPre[static_cast<std::size_t> (writePosition)].store (preEq,
                                                                     std::memory_order_relaxed);
        analyzerPost[static_cast<std::size_t> (writePosition)].store (
            static_cast<float> (mode == 0 ? outputLeft
                : mode == 1 ? (outputLeft + outputRight) * 0.5
                            : (outputLeft - outputRight) * 0.5),
            std::memory_order_relaxed);
        writePosition = (writePosition + 1) % analyzerRingBufferSize;
    }
    outputPeaks[0].store (std::max (blockPeakLeft,
        outputPeaks[0].load (std::memory_order_relaxed) * 0.88f), std::memory_order_relaxed);
    outputPeaks[1].store (std::max (blockPeakRight,
        outputPeaks[1].load (std::memory_order_relaxed) * 0.88f), std::memory_order_relaxed);
    analyzerWritePosition.store (writePosition, std::memory_order_release);
    const auto samplesWritten = analyzerTotalSamples.fetch_add (
        static_cast<std::uint64_t> (buffer.getNumSamples()), std::memory_order_release)
        + static_cast<std::uint64_t> (buffer.getNumSamples());
    auto nextNotification = nextAnalyzerNotification.load (std::memory_order_relaxed);
    if (samplesWritten >= nextNotification)
    {
        nextNotification = static_cast<std::uint64_t> (analyzerBufferSize)
            + ((samplesWritten - static_cast<std::uint64_t> (analyzerBufferSize))
               / analyzerHopSize + 1) * analyzerHopSize;
        nextAnalyzerNotification.store (nextNotification, std::memory_order_relaxed);
        analyzerDataAvailable.signal();
    }
}

int EqMasterProcessor::copyAnalyzerSnapshot (bool postEq, float* destination, int capacity) const
{
    if (destination == nullptr || capacity <= 0)
        return 0;
    const int count = std::min (capacity, analyzerBufferSize);
    const int writePosition = analyzerWritePosition.load (std::memory_order_acquire);
    const int start = (writePosition - count + analyzerRingBufferSize)
                    % analyzerRingBufferSize;
    const auto& source = postEq ? analyzerPost : analyzerPre;
    for (int index = 0; index < count; ++index)
        destination[index] = source[static_cast<std::size_t> (
            (start + index) % analyzerRingBufferSize)].load (std::memory_order_relaxed);
    return count;
}

int EqMasterProcessor::copyAnalyzerSnapshotAt (bool postEq, float* destination,
                                               int capacity,
                                               std::uint64_t endSampleCount) const
{
    if (destination == nullptr || capacity <= 0)
        return 0;
    const int count = std::min (capacity, analyzerBufferSize);
    const auto samplesWritten = analyzerSamplesWritten();
    if (endSampleCount < static_cast<std::uint64_t> (count)
        || endSampleCount > samplesWritten
        || samplesWritten - endSampleCount
            > static_cast<std::uint64_t> (analyzerRingBufferSize - count))
        return 0;

    const int start = static_cast<int> (
        (endSampleCount - static_cast<std::uint64_t> (count)) % analyzerRingBufferSize);
    const auto& source = postEq ? analyzerPost : analyzerPre;
    for (int index = 0; index < count; ++index)
        destination[index] = source[static_cast<std::size_t> (
            (start + index) % analyzerRingBufferSize)].load (std::memory_order_relaxed);
    return count;
}

void EqMasterProcessor::resetAnalyzer()
{
    analyzerWritePosition.store (0, std::memory_order_release);
    analyzerTotalSamples.store (0, std::memory_order_release);
    analyzerResetCount.fetch_add (1, std::memory_order_release);
    nextAnalyzerNotification.store (analyzerBufferSize, std::memory_order_release);
    analyzerDataAvailable.signal();
    for (auto& sample : analyzerPre)
        sample.store (0.0f, std::memory_order_relaxed);
    for (auto& sample : analyzerPost)
        sample.store (0.0f, std::memory_order_relaxed);
    for (auto& peak : outputPeaks)
        peak.store (0.0f, std::memory_order_relaxed);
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
        xml->setAttribute ("presetName", presetName);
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
        {
            presetName = xml->getStringAttribute ("presetName");
            restoreABState (*this, *xml, abState, activeAB);
        }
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
    if (identifier == ReverbMasterProcessor::pluginIdentifier)
        return std::make_unique<ReverbMasterProcessor>();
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
