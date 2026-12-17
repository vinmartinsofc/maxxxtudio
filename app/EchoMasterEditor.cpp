#include "EchoMasterEditor.h"

#include "EchoMasterProcessor.h"
#include "Fonts.h"
#include "MxButton.h"
#include "MxComboBox.h"
#include "MxKnob.h"
#include "MxKnobRow.h"
#include "MxLayoutTokens.h"
#include "MxPanel.h"
#include "MxPluginShell.h"
#include "MxABStateHelper.h"
#include "MxPresetController.h"
#include "MxPresetManager.h"
#include "MxSkin.h"
#include "MxSkinManager.h"
#include "MxTabBar.h"
#include "MxToggle.h"
#include "MxValueField.h"
#include "NativePluginPresets.h"
#include "StereoLevelMeter.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace
{
constexpr int echoCenterContentPadding = 8;

int selectedIndex (float value, int count)
{
    return std::clamp (static_cast<int> (std::round (value)), 0, count - 1);
}

juce::StringArray parameterChoices (juce::AudioProcessorValueTreeState& state,
                                    const juce::String& parameterId)
{
    if (const auto* parameter = state.getParameter (parameterId))
        return parameter->getAllValueStrings();
    return {};
}

class EchoLabeledCombo final : public juce::Component
{
public:
    EchoLabeledCombo (const juce::String& parameterId, const juce::String& caption,
                      juce::AudioProcessorValueTreeState* state = nullptr,
                      juce::StringArray choices = {})
        : label (caption),
          combo (parameterId)
    {
        setName (parameterId);
        label.setName (parameterId + "_label");
        label.setTransparentBackground (true);
        label.setTextRole (mx::MxValueField::TextRole::Secondary);
        label.setFont (Fonts::label (mx::MxLayoutTokens::labelFontSize));
        label.setJustificationType (juce::Justification::centredLeft);
        combo.addItemList (choices, 1);
        if (state != nullptr)
            combo.attachTo (*state, parameterId);
        addAndMakeVisible (label);
        addAndMakeVisible (combo);
    }

    void setSkin (mx::MxSkin skin)
    {
        label.setSkin (skin);
        combo.setSkin (std::move (skin));
    }

    mx::MxComboBox& getCombo() noexcept { return combo; }
    const mx::MxComboBox& getCombo() const noexcept { return combo; }
    juce::ComboBox& getComboBox() noexcept { return combo.getComboBox(); }

    void setHorizontalLayout (int labelWidth)
    {
        horizontalLabelWidth = labelWidth;
    }

    void clearItems() { combo.clear(); }
    void addItem (const juce::String& text, int itemId) { combo.addItem (text, itemId); }
    void setSelectedId (int itemId, juce::NotificationType notification
                                      = juce::sendNotificationSync)
    {
        combo.setSelectedId (itemId, notification);
    }

    int getPreferredHeight() const noexcept
    {
        return horizontalLabelWidth > 0
            ? mx::MxLayoutTokens::controlHeight
            : mx::MxLayoutTokens::groupLabelHeight + mx::MxLayoutTokens::gap
                + mx::MxLayoutTokens::controlHeight;
    }

    void resized() override
    {
        juce::Grid grid;
        if (horizontalLabelWidth > 0)
        {
            grid.templateColumns = {
                juce::Grid::TrackInfo (juce::Grid::Px (horizontalLabelWidth)),
                juce::Grid::TrackInfo (juce::Grid::Fr (1))
            };
            grid.templateRows = { juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::controlHeight)) };
            grid.columnGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
            grid.items.add (juce::GridItem (label).withArea (1, 1));
            grid.items.add (juce::GridItem (combo).withArea (1, 2));
        }
        else
        {
            grid.templateColumns = { juce::Grid::TrackInfo (juce::Grid::Fr (1)) };
            grid.templateRows = {
                juce::Grid::TrackInfo (juce::Grid::Px (
                    mx::MxLayoutTokens::groupLabelHeight)),
                juce::Grid::TrackInfo (juce::Grid::Px (
                    mx::MxLayoutTokens::controlHeight))
            };
            grid.rowGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
            grid.items.add (juce::GridItem (label).withArea (1, 1));
            grid.items.add (juce::GridItem (combo).withArea (2, 1));
        }
        grid.performLayout (getLocalBounds());
    }

private:
    mx::MxValueField label;
    mx::MxComboBox combo;
    int horizontalLabelWidth = 0;
};

class EchoBpmField final : public juce::Component
{
public:
    explicit EchoBpmField (juce::AudioProcessorValueTreeState& state)
    {
        setName ("tempo_bpm_field");
        label.setName ("tempo_bpm_label");
        label.setText ("BPM", juce::dontSendNotification);
        label.setTransparentBackground (true);
        label.setTextRole (mx::MxValueField::TextRole::Secondary);
        label.setFont (Fonts::label (mx::MxLayoutTokens::labelFontSize));
        label.setJustificationType (juce::Justification::centredLeft);

        value.setName ("tempo_bpm_value");
        value.setTextRole (mx::MxValueField::TextRole::Value);
        value.setTooltip ("Tempo in BPM");
        value.setEditable (true, true, false);
        value.setHideTextWhileEditing (true);
        value.onEditorShow = [this]
        {
            if (auto* editor = value.getCurrentTextEditor())
                editor->setInputRestrictions (6, "0123456789.");
        };

        tempoSlider.setSliderStyle (juce::Slider::LinearBar);
        tempoSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        attachment = std::make_unique<
            juce::AudioProcessorValueTreeState::SliderAttachment> (
                state, "tempo_bpm", tempoSlider);
        value.onTextChange = [this]
        {
            const auto requested = value.getText().getDoubleValue();
            const auto bounded = juce::jlimit (tempoSlider.getMinimum(),
                                               tempoSlider.getMaximum(), requested);
            tempoSlider.setValue (bounded, juce::sendNotificationSync);
            setBpm (tempoSlider.getValue());
        };
        labelWidth = mx::MxLayoutTokens::mainBpmLabelWidth;
        addAndMakeVisible (label);
        addAndMakeVisible (value);
        addChildComponent (tempoSlider);
        setBpm (state.getRawParameterValue ("tempo_bpm")->load());
    }

    void setBpm (double bpm)
    {
        const auto bounded = juce::jlimit (tempoSlider.getMinimum(),
                                           tempoSlider.getMaximum(), bpm);
        const auto rounded = juce::roundToInt (bounded);
        const auto text = std::abs (bounded - rounded) < 0.005
            ? juce::String (rounded) : juce::String (bounded, 2);
        if (! value.isBeingEdited() && value.getText() != text)
            value.setText (text, juce::dontSendNotification);
    }

    void setCompactLayout()
    {
        compactLayout = true;
    }

    void setSkin (mx::MxSkin skin)
    {
        label.setSkin (skin);
        value.setSkin (std::move (skin));
    }

    void resized() override
    {
        juce::Grid grid;
        if (compactLayout)
        {
            grid.templateColumns = {
                juce::Grid::TrackInfo (juce::Grid::Px (labelWidth)),
                juce::Grid::TrackInfo (juce::Grid::Fr (1))
            };
            grid.templateRows = { juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::controlHeight)) };
            grid.columnGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
            grid.items.add (juce::GridItem (label));
            grid.items.add (juce::GridItem (value));
        }
        else
        {
            grid.templateColumns = { juce::Grid::TrackInfo (juce::Grid::Fr (1)) };
            grid.templateRows = {
                juce::Grid::TrackInfo (juce::Grid::Px (
                    mx::MxLayoutTokens::groupLabelHeight)),
                juce::Grid::TrackInfo (juce::Grid::Px (
                    mx::MxLayoutTokens::controlHeight))
            };
            grid.rowGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
            grid.items.add (juce::GridItem (label));
            grid.items.add (juce::GridItem (value));
        }
        grid.performLayout (getLocalBounds());
    }

private:
    mx::MxValueField label { "BPM" };
    mx::MxValueField value;
    juce::Slider tempoSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    int labelWidth = 0;
    bool compactLayout = false;
};

class EchoLabeledButton final : public juce::Component
{
public:
    EchoLabeledButton (const juce::String& componentName, const juce::String& caption,
                       const juce::String& buttonText, bool compact = false)
        : label (caption),
          button (buttonText),
          compactLayout (compact)
    {
        setName (componentName);
        button.setName (componentName);
        button.setActionStyle (true);
        button.setPluginStandardStyle (true);
        label.setTransparentBackground (true);
        label.setTextRole (mx::MxValueField::TextRole::Secondary);
        label.setFont (Fonts::label (mx::MxLayoutTokens::labelFontSize));
        label.setJustificationType (juce::Justification::centredLeft);
        label.setVisible (! compactLayout);
        addAndMakeVisible (label);
        addAndMakeVisible (button);
    }

    void setSkin (mx::MxSkin skin)
    {
        label.setSkin (skin);
        button.setSkin (std::move (skin));
    }

    mx::MxButton& getButton() noexcept { return button; }

    int getPreferredHeight() const noexcept
    {
        return compactLayout ? mx::MxLayoutTokens::controlHeight
             : mx::MxLayoutTokens::groupLabelHeight + mx::MxLayoutTokens::gap
                 + mx::MxLayoutTokens::controlHeight;
    }

    void resized() override
    {
        juce::Grid grid;
        grid.templateColumns = { juce::Grid::TrackInfo (juce::Grid::Fr (1)) };
        if (compactLayout)
        {
            grid.templateRows = { juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::controlHeight)) };
            grid.items.add (juce::GridItem (button));
        }
        else
        {
            grid.templateRows = {
                juce::Grid::TrackInfo (juce::Grid::Px (
                    mx::MxLayoutTokens::groupLabelHeight)),
                juce::Grid::TrackInfo (juce::Grid::Px (
                    mx::MxLayoutTokens::controlHeight))
            };
            grid.rowGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
            grid.items.add (juce::GridItem (label));
            grid.items.add (juce::GridItem (button));
        }
        grid.performLayout (getLocalBounds());
    }

private:
    mx::MxValueField label;
    mx::MxButton button;
    bool compactLayout = false;
};

class EchoStereoMeters final : public juce::Component
{
public:
    explicit EchoStereoMeters (const juce::String& name)
    {
        setName (name);
        meter.setName (name + "_stereo");
        addAndMakeVisible (meter);
    }

    void setLevels (float leftLevel, float rightLevel)
    {
        meter.setLevels (leftLevel, rightLevel);
    }

    void resized() override
    {
        meter.setBounds (getLocalBounds());
    }

private:
    StereoLevelMeter meter { StereoLevelMeter::Density::Detailed };
};

class EchoMainKnobs final : public juce::Component
{
public:
    explicit EchoMainKnobs (juce::AudioProcessorValueTreeState& state)
        : mix (state, "mix", "MIX", mx::MxPluginKnobSize::Main,
               mx::ValueFormat::percent),
          echoOne (state, "delay_ms", "ECHO 1", mx::MxPluginKnobSize::Main,
                   mx::ValueFormat::milliseconds),
          echoTwo (state, "delay_right_ms", "ECHO 2", mx::MxPluginKnobSize::Main,
                   mx::ValueFormat::milliseconds),
          feedback (state, "feedback", "FEEDBACK", mx::MxPluginKnobSize::Main,
                    mx::ValueFormat::percent),
          lowCut (state, "low_cut_hz", "LOW CUT", mx::MxPluginKnobSize::Main,
                  mx::ValueFormat::hertz),
          highCut (state, "high_cut_hz", "HIGH CUT", mx::MxPluginKnobSize::Main,
                   mx::ValueFormat::hertz),
          primeNumbers (state, "prime_numbers", "PRIME")
    {
        setName ("echo_main_knobs");
        primeNumbers.setName ("prime_numbers");
        primeNumbers.setPairLeftAligned (true);
        primeNumbers.setTooltip ("Prime Numbers");
        for (auto* knob : { &mix, &echoOne, &echoTwo, &feedback, &lowCut, &highCut })
            addAndMakeVisible (*knob);
        addAndMakeVisible (primeNumbers);
    }

    void setSkin (mx::MxSkin skin)
    {
        for (auto* knob : { &mix, &echoOne, &echoTwo, &feedback, &lowCut, &highCut })
            knob->setSkin (skin);
        primeNumbers.setSkin (std::move (skin));
    }

    mx::MxKnob& getEchoOne() noexcept { return echoOne; }
    mx::MxKnob& getEchoTwo() noexcept { return echoTwo; }

    void resized() override
    {
        const auto rowHeight = mix.getPreferredHeight();
        juce::Grid grid;
        grid.templateColumns = {
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::mainKnobCellWidth)),
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::mainKnobCellWidth)),
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::mainKnobCellWidth)),
            juce::Grid::TrackInfo (juce::Grid::Px (mx::MxLayoutTokens::primeToggleWidth))
        };
        grid.templateRows = {
            juce::Grid::TrackInfo (juce::Grid::Fr (1)),
            juce::Grid::TrackInfo (juce::Grid::Px (rowHeight)),
            juce::Grid::TrackInfo (juce::Grid::Px (rowHeight)),
            juce::Grid::TrackInfo (juce::Grid::Fr (1))
        };
        grid.columnGap = juce::Grid::Px (mx::MxLayoutTokens::mainKnobColumnGap);
        grid.rowGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
        grid.items.add (juce::GridItem (mix).withArea (2, 1));
        grid.items.add (juce::GridItem (echoOne).withArea (2, 2));
        grid.items.add (juce::GridItem (echoTwo).withArea (2, 3));
        grid.items.add (juce::GridItem (feedback).withArea (3, 1));
        grid.items.add (juce::GridItem (lowCut).withArea (3, 2));
        grid.items.add (juce::GridItem (highCut).withArea (3, 3));
        grid.items.add (juce::GridItem (primeNumbers).withArea (3, 4));
        grid.performLayout (getLocalBounds());
    }

private:
    mx::MxKnob mix, echoOne, echoTwo, feedback, lowCut, highCut;
    mx::MxToggle primeNumbers;
};

class EchoMainCenter final : public juce::Component
{
public:
    EchoMainCenter (juce::AudioProcessorValueTreeState& state,
                    EchoMasterProcessor& effect, EchoMainKnobs& knobs)
        : tapTempo ("tap_tempo", "TAP TEMPO", "TAP TEMPO", true),
          bpmField (state),
          timeSync ("sync_mode", "TIME SYNC", &state,
                    parameterChoices (state, "sync_mode")),
          mode ("mode", "MODE", &state, parameterChoices (state, "mode")),
          parameterState (state),
          processor (effect),
          timeLeft (knobs.getEchoOne()),
          timeRight (knobs.getEchoTwo())
    {
        setName ("echo_main_center");
        bpmField.setCompactLayout();
        const auto labelWidth = mx::MxLayoutTokens::mainCenterSelectorLabelWidth
                              - 2 * echoCenterContentPadding;
        timeSync.setHorizontalLayout (labelWidth);
        mode.setHorizontalLayout (labelWidth);
        addAndMakeVisible (tapTempo);
        addAndMakeVisible (bpmField);
        addAndMakeVisible (timeSync);
        addAndMakeVisible (mode);
        timeSync.getComboBox().onChange = [this]
        {
            updateSyncMode();
            update();
        };
        mode.getComboBox().onChange = [this]
        {
            if (mode.getComboBox().getSelectedId() == 4 && onRhythmModeSelected)
                onRhythmModeSelected();
        };
        tapTempo.getButton().onClick = [this] { tap(); };
        updateSyncMode();
    }

    void setSkin (mx::MxSkin skin)
    {
        tapTempo.setSkin (skin);
        bpmField.setSkin (skin);
        timeSync.setSkin (skin);
        mode.setSkin (std::move (skin));
    }

    std::function<void()> onRhythmModeSelected;

    void update()
    {
        const auto sync = selectedIndex (
            parameterState.getRawParameterValue ("sync_mode")->load(), 3);
        bpmField.setVisible (sync == 1);
        bpmField.setBpm (parameterState.getRawParameterValue ("tempo_bpm")->load());
    }

    void resized() override
    {
        const auto contentBounds = getLocalBounds().reduced (echoCenterContentPadding);
        juce::Grid grid;
        grid.templateColumns = {
            juce::Grid::TrackInfo (juce::Grid::Fr (1)),
            juce::Grid::TrackInfo (juce::Grid::Fr (1))
        };
        grid.templateRows = {
            juce::Grid::TrackInfo (juce::Grid::Fr (1)),
            juce::Grid::TrackInfo (juce::Grid::Px (mx::MxLayoutTokens::controlHeight)),
            juce::Grid::TrackInfo (juce::Grid::Fr (1)),
            juce::Grid::TrackInfo (juce::Grid::Px (mx::MxLayoutTokens::controlHeight)),
            juce::Grid::TrackInfo (juce::Grid::Fr (1)),
            juce::Grid::TrackInfo (juce::Grid::Px (mx::MxLayoutTokens::controlHeight)),
            juce::Grid::TrackInfo (juce::Grid::Fr (1))
        };
        grid.columnGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
        grid.rowGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
        grid.items.add (juce::GridItem (tapTempo).withArea (2, 1));
        grid.items.add (juce::GridItem (bpmField).withArea (2, 2));
        grid.items.add (juce::GridItem (timeSync).withArea (4, 1, 5, 3));
        grid.items.add (juce::GridItem (mode).withArea (6, 1, 7, 3));
        grid.performLayout (contentBounds);
    }

private:
    void updateSyncMode()
    {
        const auto selected = timeSync.getComboBox().getSelectedId() - 1;
        const auto milliseconds = selected == 2;
        const auto bindingMode = milliseconds ? 2 : 1;
        if (bindingMode == timeBindingMode)
            return;
        timeLeft.setParameterAttachment (
            parameterState, milliseconds ? "delay_ms" : "division_left");
        timeRight.setParameterAttachment (
            parameterState, milliseconds ? "delay_right_ms" : "division_right");
        if (milliseconds)
        {
            timeLeft.setValueTextOverride ({});
            timeRight.setValueTextOverride ({});
        }
        else
        {
            timeLeft.setValueTextOverride ([this] { return divisionText ("division_left"); });
            timeRight.setValueTextOverride ([this] { return divisionText ("division_right"); });
        }
        timeBindingMode = bindingMode;
    }

    juce::String divisionText (const juce::String& parameterId) const
    {
        const auto choices = parameterChoices (parameterState, parameterId);
        const auto index = selectedIndex (
            parameterState.getRawParameterValue (parameterId)->load(), choices.size());
        return choices[index];
    }

    void tap()
    {
        const auto now = juce::Time::getMillisecondCounterHiRes();
        if (lastTapTime > 0.0)
            processor.applyTap (now - lastTapTime);
        lastTapTime = now;
    }

    EchoLabeledButton tapTempo;
    EchoBpmField bpmField;
    EchoLabeledCombo timeSync;
    EchoLabeledCombo mode;
    juce::AudioProcessorValueTreeState& parameterState;
    EchoMasterProcessor& processor;
    mx::MxKnob& timeLeft;
    mx::MxKnob& timeRight;
    double lastTapTime = 0.0;
    int timeBindingMode = -1;
};

class EchoMainRight final : public juce::Component
{
public:
    explicit EchoMainRight (juce::AudioProcessorValueTreeState& state)
        : input (state, "input_gain_db", "INPUT", mx::MxPluginKnobSize::Main,
                 mx::ValueFormat::decibels),
          saturation (state, "saturation", "SATURATION", mx::MxPluginKnobSize::Main,
                      mx::ValueFormat::percent),
          output (state, "output_gain_db", "OUTPUT", mx::MxPluginKnobSize::Main,
                  mx::ValueFormat::decibels),
          style ("style", "STYLE", &state, parameterChoices (state, "style")),
          inputMeters ("input_level_meter"),
          outputMeters ("output_level_meter")
    {
        setName ("echo_main_right");
        addAndMakeVisible (input);
        addAndMakeVisible (saturation);
        addAndMakeVisible (output);
        addAndMakeVisible (style);
        addAndMakeVisible (inputMeters);
        addAndMakeVisible (outputMeters);
    }

    void setSkin (mx::MxSkin skin)
    {
        for (auto* knob : { &input, &saturation, &output })
            knob->setSkin (skin);
        style.setSkin (skin);
    }

    void setLevels (float inputLeft, float inputRight,
                    float outputLeft, float outputRight)
    {
        inputMeters.setLevels (inputLeft, inputRight);
        outputMeters.setLevels (outputLeft, outputRight);
    }

    void resized() override
    {
        const auto knobHeight = input.getPreferredHeight();
        const auto lowerHeight = style.getPreferredHeight();
        juce::Grid grid;
        grid.templateColumns = {
            juce::Grid::TrackInfo (juce::Grid::Px (mx::MxLayoutTokens::gap)),
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::compactStereoMeterWidth)),
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::mainRightInputOutputCellWidth)),
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::mainRightSaturationCellWidth)),
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::mainRightInputOutputCellWidth)),
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::compactStereoMeterWidth)),
            juce::Grid::TrackInfo (juce::Grid::Px (mx::MxLayoutTokens::gap))
        };
        grid.templateRows = {
            juce::Grid::TrackInfo (juce::Grid::Fr (1)),
            juce::Grid::TrackInfo (juce::Grid::Px (knobHeight)),
            juce::Grid::TrackInfo (juce::Grid::Px (lowerHeight)),
            juce::Grid::TrackInfo (juce::Grid::Fr (1))
        };
        grid.rowGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
        grid.items.add (juce::GridItem (inputMeters).withArea (2, 2));
        grid.items.add (juce::GridItem (input).withArea (2, 3));
        grid.items.add (juce::GridItem (saturation).withArea (2, 4));
        grid.items.add (juce::GridItem (output).withArea (2, 5));
        grid.items.add (juce::GridItem (outputMeters).withArea (2, 6));
        grid.items.add (juce::GridItem (style).withArea (3, 3, 4, 6));
        grid.performLayout (getLocalBounds());
    }

private:
    mx::MxKnob input, saturation, output;
    EchoLabeledCombo style;
    EchoStereoMeters inputMeters, outputMeters;
};

class EchoMainArea final : public juce::Component
{
public:
    EchoMainArea (juce::AudioProcessorValueTreeState& state,
                  EchoMasterProcessor& processor)
        : knobs (state),
          center (state, processor, knobs),
          right (state)
    {
        setName ("echo_main_area");
        centerSection.setName ("echo_main_center_inset");
        addAndMakeVisible (knobSection);
        addAndMakeVisible (centerSection);
        addAndMakeVisible (rightSection);
        addAndMakeVisible (knobs);
        addAndMakeVisible (center);
        addAndMakeVisible (right);
        center.onRhythmModeSelected = [this]
        {
            if (onRhythmModeSelected)
                onRhythmModeSelected();
        };
    }

    void setSkin (mx::MxSkin skin)
    {
        knobSection.setSkin (skin);
        centerSection.setSkin (skin);
        rightSection.setSkin (skin);
        knobs.setSkin (skin);
        center.setSkin (skin);
        right.setSkin (std::move (skin));
    }

    void update (EchoMasterProcessor& processor)
    {
        center.update();
        right.setLevels (processor.getInputPeakLeft(), processor.getInputPeakRight(),
                         processor.getOutputPeakLeft(), processor.getOutputPeakRight());
    }

    std::function<void()> onRhythmModeSelected;

    void resized() override
    {
        juce::Grid grid;
        grid.templateColumns = {
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::mainKnobGroupWidth)),
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::mainCenterGroupWidth)),
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::mainRightGroupWidth))
        };
        grid.columnGap = juce::Grid::Px (mx::MxLayoutTokens::mainCenterGroupGap);
        grid.templateRows = { juce::Grid::TrackInfo (juce::Grid::Fr (1)) };
        grid.items.add (juce::GridItem (knobs).withArea (1, 1));
        grid.items.add (juce::GridItem (center).withArea (1, 2));
        grid.items.add (juce::GridItem (right).withArea (1, 3));
        grid.performLayout (getLocalBounds());
        knobSection.setBounds (knobs.getBounds());
        centerSection.setBounds (center.getBounds());
        rightSection.setBounds (right.getBounds());
    }

private:
    mx::MxInsetSection knobSection;
    mx::MxInsetSection centerSection;
    mx::MxInsetSection rightSection;
    EchoMainKnobs knobs;
    EchoMainCenter center;
    EchoMainRight right;
};

class RhythmTapEditor final : public juce::Component,
                              private juce::ChangeListener
{
public:
    explicit RhythmTapEditor (EchoMasterProcessor& p)
        : processor (p),
          skin (mx::MxSkin::current())
    {
        setName ("rhythm_editor");
        hint.setName ("rhythm_editor_hint");
        hint.setText ("DRAG TAP TIME / LEVEL", juce::dontSendNotification);
        hint.setTransparentBackground (true);
        hint.setTextRole (mx::MxValueField::TextRole::Secondary);
        hint.setFont (Fonts::label (mx::MxLayoutTokens::displayTapLabelFontSize));
        hint.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (hint);
        mx::MxSkinManager::getInstance().addChangeListener (this);
    }

    ~RhythmTapEditor() override
    {
        mx::MxSkinManager::getInstance().removeChangeListener (this);
    }

    void setSkin (mx::MxSkin newSkin)
    {
        skin = std::move (newSkin);
        hint.setSkin (skin);
        repaint();
    }

    void setMessage (const juce::String& message)
    {
        hint.setText (message, juce::dontSendNotification);
    }

    void paint (juce::Graphics& graphics) override
    {
        auto bounds = getLocalBounds().toFloat();
        graphics.setColour (skin.panelBottom);
        graphics.fillRoundedRectangle (bounds, mx::MxLayoutTokens::displayCornerRadius);
        graphics.setColour (skin.panelBorder);
        graphics.drawRoundedRectangle (
            bounds.reduced (mx::MxLayoutTokens::displayBorderStroke * 0.5f),
            mx::MxLayoutTokens::displayCornerRadius,
            mx::MxLayoutTokens::displayBorderStroke);

        auto chart = chartBounds();
        const auto length = juce::jmax (1.0f, value ("pattern_length_beats"));
        const auto grid = gridSize();
        const auto lines = juce::jlimit (
            1, 128, static_cast<int> (std::ceil (length / grid)));
        graphics.setColour (skin.panelBorder.withAlpha (0.7f));
        for (int line = 0; line <= lines; ++line)
        {
            const auto x = chart.getX() + chart.getWidth()
                         * static_cast<float> (line) / static_cast<float> (lines);
            graphics.drawVerticalLine (juce::roundToInt (x), chart.getY(), chart.getBottom());
        }
        graphics.setColour (skin.textSecondary.withAlpha (0.65f));
        graphics.drawHorizontalLine (juce::roundToInt (chart.getBottom()),
                                     chart.getX(), chart.getRight());

        const auto count = juce::jlimit (1, EchoMasterProcessor::tapCount,
            static_cast<int> (std::lround (value ("repeat_count"))));
        for (int tap = 0; tap < count; ++tap)
        {
            const auto time = value ("tap_time_" + juce::String (tap));
            const auto level = value ("tap_level_" + juce::String (tap));
            if (time < 0.0f || time > length)
                continue;
            const auto x = chart.getX() + chart.getWidth() * time / length;
            const auto top = chart.getBottom()
                           - chart.getHeight() * juce::jlimit (0.0f, 1.0f, level);
            graphics.setColour (tap == 0 && std::abs (time) < 0.0001f
                                    ? skin.accentStart : skin.accentEnd);
            const auto dotRadius = mx::MxLayoutTokens::displayTapDotRadius;
            graphics.fillRoundedRectangle (x - dotRadius, top,
                                           dotRadius * 2.0f, chart.getBottom() - top,
                                           dotRadius * 0.65f);
        }
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        selectedTap = nearestTap (event.position);
        const auto count = juce::jlimit (1, EchoMasterProcessor::tapCount,
            static_cast<int> (std::lround (value ("repeat_count"))));
        if (event.mods.isAltDown() && selectedTap >= 0)
        {
            for (int tap = selectedTap; tap < count - 1; ++tap)
            {
                setValue ("tap_time_" + juce::String (tap),
                          value ("tap_time_" + juce::String (tap + 1)));
                setValue ("tap_level_" + juce::String (tap),
                          value ("tap_level_" + juce::String (tap + 1)));
            }
            setValue ("tap_time_" + juce::String (count - 1), 0.0f);
            setValue ("tap_level_" + juce::String (count - 1), 0.0f);
            setValue ("repeat_count", static_cast<float> (std::max (1, count - 1)));
            selectedTap = -1;
            repaint();
            return;
        }
        if (event.mods.isAltDown())
            return;
        if (selectedTap < 0 && count < EchoMasterProcessor::tapCount)
        {
            const auto time = positionFor (event.position.x);
            if (! hasTapAt (time, count))
            {
                selectedTap = count;
                setValue ("repeat_count", static_cast<float> (count + 1));
                setValue ("tap_level_" + juce::String (selectedTap), 0.75f);
                setValue ("tap_time_" + juce::String (selectedTap), time);
            }
        }
        drag (event.position);
    }

    void mouseDrag (const juce::MouseEvent& event) override { drag (event.position); }

private:
    float value (const juce::String& id) const
    {
        const auto* raw = processor.getParameters().getRawParameterValue (id);
        return raw != nullptr ? raw->load (std::memory_order_relaxed) : 0.0f;
    }

    float gridSize() const
    {
        constexpr std::array<float, 5> sizes { 1.0f, 0.5f, 0.25f, 0.125f, 0.0625f };
        const auto index = selectedIndex (value ("grid_beats"),
                                          static_cast<int> (sizes.size()));
        return sizes[static_cast<std::size_t> (index)];
    }

    void setValue (const juce::String& id, float newValue)
    {
        processor.setParameterValue (id, newValue);
    }

    juce::Rectangle<float> chartBounds() const
    {
        return getLocalBounds().toFloat().reduced (
            static_cast<float> (mx::MxLayoutTokens::gap));
    }

    juce::Point<float> tapPoint (int index) const
    {
        const auto bounds = chartBounds();
        const auto length = juce::jmax (1.0f, value ("pattern_length_beats"));
        const auto time = value ("tap_time_" + juce::String (index));
        const auto level = value ("tap_level_" + juce::String (index));
        return { bounds.getX() + bounds.getWidth() * time / length,
                 bounds.getBottom() - bounds.getHeight() * level };
    }

    int nearestTap (juce::Point<float> position) const
    {
        const auto count = juce::jlimit (1, EchoMasterProcessor::tapCount,
            static_cast<int> (std::lround (value ("repeat_count"))));
        int nearest = -1;
        auto distance = static_cast<float> (mx::MxLayoutTokens::displayTapHitRadius);
        for (int tap = 0; tap < count; ++tap)
        {
            const auto candidate = tapPoint (tap).getDistanceFrom (position);
            if (candidate < distance)
            {
                nearest = tap;
                distance = candidate;
            }
        }
        return nearest;
    }

    bool hasTapAt (float time, int count) const
    {
        for (int tap = 0; tap < count; ++tap)
            if (std::abs (value ("tap_time_" + juce::String (tap)) - time) < 0.0001f)
                return true;
        return false;
    }

    float positionFor (float x) const
    {
        const auto bounds = chartBounds();
        const auto length = juce::jmax (1.0f, value ("pattern_length_beats"));
        const auto grid = gridSize();
        auto position = juce::jlimit (
            0.0f, length, (x - bounds.getX()) / bounds.getWidth() * length);
        if (! juce::ModifierKeys::getCurrentModifiers().isShiftDown())
            position = std::round (position / grid) * grid;
        return juce::jlimit (0.0f, length, position);
    }

    void drag (juce::Point<float> position)
    {
        if (selectedTap < 0)
            return;
        const auto bounds = chartBounds();
        const auto level = juce::jlimit (0.0f, 1.0f,
            (bounds.getBottom() - position.y) / bounds.getHeight());
        const auto count = juce::jlimit (1, EchoMasterProcessor::tapCount,
            static_cast<int> (std::lround (value ("repeat_count"))));
        const auto time = positionFor (position.x);
        if (hasTapAt (time, count)
            && std::abs (value ("tap_time_" + juce::String (selectedTap)) - time) > 0.0001f)
            return;
        setValue ("tap_time_" + juce::String (selectedTap), time);
        setValue ("tap_level_" + juce::String (selectedTap), level);
        repaint();
    }

    void resized() override
    {
        auto bounds = getLocalBounds().reduced (mx::MxLayoutTokens::displayInset);
        hint.setBounds (bounds.removeFromTop (mx::MxLayoutTokens::groupLabelHeight));
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        setSkin (mx::MxSkin::current (256, 128, getDesktopScaleFactor()));
    }

    EchoMasterProcessor& processor;
    mx::MxSkin skin;
    mx::MxValueField hint;
    int selectedTap = -1;
};

class EchoTweakPanel final : public juce::Component
{
public:
    explicit EchoTweakPanel (juce::AudioProcessorValueTreeState& state)
        : width (state, "width", "WIDTH", mx::MxPluginKnobSize::Secondary,
                 mx::ValueFormat::percent),
          offset (state, "offset_ms", "L/R OFFSET", mx::MxPluginKnobSize::Secondary,
                  mx::ValueFormat::milliseconds),
          accent (state, "accent", "ACCENT", mx::MxPluginKnobSize::Secondary,
                  mx::ValueFormat::percent),
          balance (state, "balance", "BALANCE", mx::MxPluginKnobSize::Secondary,
                   mx::ValueFormat::percent),
          feedbackMix (state, "feedback_mix", "FB MIX", mx::MxPluginKnobSize::Secondary,
                       mx::ValueFormat::percent),
          feedbackBalance (state, "feedback_balance", "FB BALANCE",
                           mx::MxPluginKnobSize::Secondary, mx::ValueFormat::percent)
    {
        setName ("tweak_panel");
        for (auto* knob : { &width, &offset, &accent, &balance, &feedbackMix,
                            &feedbackBalance })
            addAndMakeVisible (*knob);
    }

    void setSkin (mx::MxSkin skin)
    {
        for (auto* knob : { &width, &offset, &accent, &balance, &feedbackMix,
                            &feedbackBalance })
            knob->setSkin (skin);
    }

    void resized() override
    {
        const auto knobWidth = mx::MxLayoutTokens::knobCellWidth;
        juce::Grid grid;
        grid.templateColumns.add (juce::Grid::TrackInfo (juce::Grid::Fr (1)));
        for (int i = 0; i < 6; ++i)
            grid.templateColumns.add (juce::Grid::TrackInfo (juce::Grid::Px (knobWidth)));
        grid.templateColumns.add (juce::Grid::TrackInfo (juce::Grid::Fr (1)));
        grid.templateRows = { juce::Grid::TrackInfo (juce::Grid::Fr (1)) };
        grid.columnGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
        grid.items.add (juce::GridItem (width).withArea (1, 2));
        grid.items.add (juce::GridItem (offset).withArea (1, 3));
        grid.items.add (juce::GridItem (accent).withArea (1, 4));
        grid.items.add (juce::GridItem (balance).withArea (1, 5));
        grid.items.add (juce::GridItem (feedbackMix).withArea (1, 6));
        grid.items.add (juce::GridItem (feedbackBalance).withArea (1, 7));
        grid.performLayout (getLocalBounds());
    }

private:
    mx::MxKnob width, offset, accent, balance, feedbackMix, feedbackBalance;
};

class EchoStylePanel final : public juce::Component
{
public:
    explicit EchoStylePanel (juce::AudioProcessorValueTreeState& state)
        : lowGain (state, "low_eq_gain", "LO GAIN", mx::MxPluginKnobSize::Secondary,
                   mx::ValueFormat::decibels),
          lowDecay (state, "low_eq_decay", "LO DEC", mx::MxPluginKnobSize::Secondary,
                    mx::ValueFormat::decibels),
          midGain (state, "mid_eq_gain", "MID GAIN", mx::MxPluginKnobSize::Secondary,
                   mx::ValueFormat::decibels),
          midDecay (state, "mid_eq_decay", "MID DEC", mx::MxPluginKnobSize::Secondary,
                    mx::ValueFormat::decibels),
          highGain (state, "high_eq_gain", "HI GAIN", mx::MxPluginKnobSize::Secondary,
                    mx::ValueFormat::decibels),
          highDecay (state, "high_eq_decay", "HI DEC", mx::MxPluginKnobSize::Secondary,
                     mx::ValueFormat::decibels),
          diffusion (state, "diffusion_amount", "DIFF.",
                     mx::MxPluginKnobSize::Secondary, mx::ValueFormat::percent),
          size (state, "diffusion_size_ms", "SIZE", mx::MxPluginKnobSize::Secondary,
                mx::ValueFormat::milliseconds),
          wobble (state, "wobble_depth_ms", "WOBBLE", mx::MxPluginKnobSize::Secondary,
                  mx::ValueFormat::milliseconds),
          rate (state, "wobble_rate_hz", "RATE", mx::MxPluginKnobSize::Secondary,
                mx::ValueFormat::hertz),
          shape ("wobble_shape", "WOBBLE SHAPE", &state,
                 parameterChoices (state, "wobble_shape"))
    {
        setName ("style_edit_panel");
        for (auto* knob : knobs())
            addAndMakeVisible (*knob);
        addAndMakeVisible (shape);
    }

    void setSkin (mx::MxSkin skin)
    {
        for (auto* knob : knobs())
            knob->setSkin (skin);
        shape.setSkin (std::move (skin));
    }

    void resized() override
    {
        juce::Grid grid;
        grid.templateColumns.add (juce::Grid::TrackInfo (juce::Grid::Fr (1)));
        for (int i = 0; i < 10; ++i)
            grid.templateColumns.add (juce::Grid::TrackInfo (
                juce::Grid::Px (mx::MxLayoutTokens::compactKnobCellWidth)));
        grid.templateColumns.add (juce::Grid::TrackInfo (
            juce::Grid::Px (mx::MxLayoutTokens::secondaryChoiceCellWidth)));
        grid.templateColumns.add (juce::Grid::TrackInfo (juce::Grid::Fr (1)));
        grid.templateRows = { juce::Grid::TrackInfo (juce::Grid::Fr (1)) };
        grid.columnGap = juce::Grid::Px (mx::MxLayoutTokens::gap / 2);
        const auto allKnobs = knobs();
        for (int i = 0; i < static_cast<int> (allKnobs.size()); ++i)
            grid.items.add (juce::GridItem (*allKnobs[static_cast<std::size_t> (i)])
                                .withArea (1, i + 2));
        grid.items.add (juce::GridItem (shape).withArea (1, 12));
        grid.performLayout (getLocalBounds());
    }

private:
    std::array<mx::MxKnob*, 10> knobs() noexcept
    {
        return { &lowGain, &lowDecay, &midGain, &midDecay, &highGain, &highDecay,
                 &diffusion, &size, &wobble, &rate };
    }

    mx::MxKnob lowGain, lowDecay, midGain, midDecay, highGain, highDecay;
    mx::MxKnob diffusion, size, wobble, rate;
    EchoLabeledCombo shape;
};

class EchoRhythmPanel final : public juce::Component
{
public:
    EchoRhythmPanel (juce::AudioProcessorValueTreeState& state,
                     EchoMasterProcessor& effect)
        : processor (effect),
          repeats (state, "repeat_count", "REPEATS", mx::MxPluginKnobSize::Secondary,
                   mx::ValueFormat::number),
          pattern (state, "pattern_length_beats", "PATTERN",
                   mx::MxPluginKnobSize::Secondary, mx::ValueFormat::number),
          groove (state, "warp", "GROOVE", mx::MxPluginKnobSize::Secondary,
                  mx::ValueFormat::percent),
          grid ("grid_beats", "GRID", &state, parameterChoices (state, "grid_beats")),
          shape ("rhythm_shape", "SHAPE", &state,
                 parameterChoices (state, "rhythm_shape")),
          pan ("pan_shape", "PAN", &state, parameterChoices (state, "pan_shape")),
          savedPatterns ("rhythm_preset", "PATTERNS"),
          saveButton ("SAVE"),
          tapEditor (effect)
    {
        setName ("rhythm_panel");
        repeats.setValueTextOverride ([this]
        {
            return juce::String (juce::roundToInt (repeats.getSlider().getValue()));
        });
        pattern.setValueTextOverride ([this]
        {
            return juce::String (pattern.getSlider().getValue(), 1) + " beats";
        });

        savedPatterns.getCombo().getComboBox().setTextWhenNothingSelected ("No saved patterns");
        savedPatterns.getCombo().getComboBox().onChange = [this]
        {
            updateSavedPatternTooltip();
            if (refreshingPatterns || savedPatterns.getCombo().getSelectedId() <= 0)
                return;
            if (processor.loadRhythmPattern (savedPatterns.getCombo().getComboBox().getText()))
            {
                tapEditor.setMessage ("Pattern loaded");
                if (onPatternLoaded)
                    onPatternLoaded();
            }
        };

        saveButton.setName ("save_pattern");
        saveButton.setActionStyle (false);
        saveButton.setPluginStandardStyle (true);
        saveButton.setRectangularStyle (true);
        saveButton.onClick = [this] { showSavePatternDialog(); };

        rhythmControls.setName ("rhythm_control_row");
        rhythmControls.addAndMakeVisible (repeats);
        rhythmControls.addAndMakeVisible (pattern);
        rhythmControls.addAndMakeVisible (groove);
        rhythmControls.addAndMakeVisible (grid);
        rhythmControls.addAndMakeVisible (shape);
        rhythmControls.addAndMakeVisible (pan);
        rhythmControls.addAndMakeVisible (savedPatterns);
        rhythmControls.addAndMakeVisible (saveButton);
        addAndMakeVisible (rhythmControls);
        addAndMakeVisible (tapEditor);
        refreshPatternList();
    }

    void setSkin (mx::MxSkin skin)
    {
        for (auto* knob : { &repeats, &pattern, &groove })
            knob->setSkin (skin);
        for (auto* choice : { &grid, &shape, &pan, &savedPatterns })
            choice->setSkin (skin);
        saveButton.setSkin (skin);
        tapEditor.setSkin (std::move (skin));
    }

    std::function<void()> onPatternLoaded;

    void update()
    {
        tapEditor.repaint();
    }

    void resized() override
    {
        const auto rowHeight = repeats.getPreferredHeight();
        juce::Grid gridLayout;
        gridLayout.templateColumns.add (juce::Grid::TrackInfo (juce::Grid::Fr (1)));
        for (int column = 0; column < 6; ++column)
            gridLayout.templateColumns.add (juce::Grid::TrackInfo (
                juce::Grid::Px (mx::MxLayoutTokens::knobCellWidth)));
        gridLayout.templateColumns.add (juce::Grid::TrackInfo (
            juce::Grid::Px (mx::MxLayoutTokens::savedPatternSelectorWidth)));
        gridLayout.templateColumns.add (juce::Grid::TrackInfo (
            juce::Grid::Px (mx::MxLayoutTokens::knobCellWidth)));
        gridLayout.templateColumns.add (juce::Grid::TrackInfo (juce::Grid::Fr (1)));
        gridLayout.templateRows = { juce::Grid::TrackInfo (juce::Grid::Fr (1)) };
        gridLayout.columnGap = juce::Grid::Px (mx::MxLayoutTokens::gap - 2);
        gridLayout.items.add (juce::GridItem (repeats).withArea (1, 2));
        gridLayout.items.add (juce::GridItem (pattern).withArea (1, 3));
        gridLayout.items.add (juce::GridItem (groove).withArea (1, 4));
        gridLayout.items.add (juce::GridItem (grid).withArea (1, 5));
        gridLayout.items.add (juce::GridItem (shape).withArea (1, 6));
        gridLayout.items.add (juce::GridItem (pan).withArea (1, 7));
        gridLayout.items.add (juce::GridItem (savedPatterns).withArea (1, 8));
        gridLayout.items.add (
            juce::GridItem (saveButton)
                .withArea (1, 9)
            .withHeight (static_cast<float> (mx::MxLayoutTokens::controlHeight))
                .withAlignSelf (juce::GridItem::AlignSelf::center));

        juce::Grid panelGrid;
        panelGrid.templateColumns = { juce::Grid::TrackInfo (juce::Grid::Fr (1)) };
        panelGrid.templateRows = {
            juce::Grid::TrackInfo (juce::Grid::Px (rowHeight)),
            juce::Grid::TrackInfo (juce::Grid::Fr (1))
        };
        panelGrid.rowGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
        panelGrid.items.add (juce::GridItem (rhythmControls).withArea (1, 1));
        panelGrid.items.add (juce::GridItem (tapEditor).withArea (2, 1));
        panelGrid.performLayout (getLocalBounds());
        gridLayout.performLayout (rhythmControls.getLocalBounds());
    }

private:
    void refreshPatternList()
    {
        refreshingPatterns = true;
        savedPatterns.clearItems();
        savedPatternNames = processor.getSavedRhythmPatternNames();
        for (int i = 0; i < savedPatternNames.size(); ++i)
            savedPatterns.addItem (savedPatternNames[i], i + 1);
        savedPatterns.setSelectedId (0, juce::dontSendNotification);
        refreshingPatterns = false;
        updateSavedPatternTooltip();
    }

    void updateSavedPatternTooltip()
    {
        const auto selectedIndex = savedPatterns.getCombo().getSelectedId() - 1;
        savedPatterns.getComboBox().setTooltip (
            juce::isPositiveAndBelow (selectedIndex, savedPatternNames.size())
                ? savedPatternNames[selectedIndex] : juce::String());
    }

    void showSavePatternDialog()
    {
        auto* dialog = new juce::AlertWindow (
            "Save Rhythm Pattern", "Enter a name for this pattern.",
            juce::MessageBoxIconType::NoIcon);
        dialog->addTextEditor ("pattern_name", {}, "Pattern name");
        dialog->addButton ("Save", 1);
        dialog->addButton ("Cancel", 0);
        juce::Component::SafePointer<EchoRhythmPanel> safeThis (this);
        dialog->enterModalState (true,
            juce::ModalCallbackFunction::create ([safeThis, dialog] (int result)
            {
                if (safeThis == nullptr || result != 1)
                    return;
                const auto name = dialog->getTextEditorContents ("pattern_name").trim();
                if (! safeThis->processor.saveRhythmPattern (name))
                {
                    safeThis->tapEditor.setMessage ("Enter a pattern name");
                    return;
                }
                safeThis->refreshPatternList();
                const auto names = safeThis->processor.getSavedRhythmPatternNames();
                for (int i = 0; i < names.size(); ++i)
                    if (names[i].equalsIgnoreCase (name))
                        safeThis->savedPatterns.setSelectedId (
                            i + 1, juce::dontSendNotification);
                safeThis->updateSavedPatternTooltip();
                safeThis->tapEditor.setMessage ("Pattern saved");
            }), true);
    }

    EchoMasterProcessor& processor;
    mx::MxKnob repeats, pattern, groove;
    EchoLabeledCombo grid, shape, pan, savedPatterns;
    mx::MxButton saveButton;
    juce::StringArray savedPatternNames;
    juce::Component rhythmControls;
    RhythmTapEditor tapEditor;
    bool refreshingPatterns = false;
};

class EchoPanelContainer final : public juce::Component
{
public:
    EchoPanelContainer (juce::AudioProcessorValueTreeState& state,
                        EchoMasterProcessor& processor)
        : tweak (state),
          style (state),
          rhythm (state, processor)
    {
        addAndMakeVisible (tweak);
        addAndMakeVisible (style);
        addAndMakeVisible (rhythm);
        select (0);
    }

    void setSkin (mx::MxSkin skin)
    {
        tweak.setSkin (skin);
        style.setSkin (skin);
        rhythm.setSkin (std::move (skin));
    }

    void select (int index)
    {
        selectedPanel = juce::jlimit (0, 2, index);
        tweak.setVisible (selectedPanel == 0);
        style.setVisible (selectedPanel == 1);
        rhythm.setVisible (selectedPanel == 2);
        resized();
    }

    int getSelectedPanel() const noexcept { return selectedPanel; }
    EchoRhythmPanel& getRhythmPanel() noexcept { return rhythm; }

    void update() { rhythm.update(); }

    void resized() override
    {
        const auto bounds = getLocalBounds();
        tweak.setBounds (bounds);
        style.setBounds (bounds);
        rhythm.setBounds (bounds);
    }

private:
    EchoTweakPanel tweak;
    EchoStylePanel style;
    EchoRhythmPanel rhythm;
    int selectedPanel = 0;
};

class EchoSecondaryPanels final : public juce::Component
{
public:
    EchoSecondaryPanels (juce::AudioProcessorValueTreeState& state,
                         EchoMasterProcessor& processor)
        : panels (state, processor)
    {
        setName ("echo_secondary_panels");
        tabs.setName ("secondary_tabs");
        tabs.setTabs ({ "TWEAK", "STYLE EDIT", "RHYTHM" });
        tabs.onTabChanged = [this] (int index) { panels.select (index); };
        panels.getRhythmPanel().onPatternLoaded = [this] { selectPanel (2); };
        addAndMakeVisible (tabs);
        addAndMakeVisible (panels);
    }

    void setSkin (mx::MxSkin skin)
    {
        tabs.setSkin (skin);
        panels.setSkin (std::move (skin));
    }
    void selectPanel (int index)
    {
        tabs.setSelectedIndex (index, juce::dontSendNotification);
        panels.select (index);
    }
    int getSelectedPanel() const noexcept { return panels.getSelectedPanel(); }
    EchoRhythmPanel& getRhythmPanel() noexcept { return panels.getRhythmPanel(); }
    void update() { panels.update(); }

    void resized() override
    {
        juce::Grid grid;
        grid.templateColumns = { juce::Grid::TrackInfo (juce::Grid::Fr (1)) };
        grid.templateRows = {
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::tabButtonHeight)),
            juce::Grid::TrackInfo (juce::Grid::Fr (1))
        };
        grid.rowGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
        grid.items.add (juce::GridItem (tabs).withArea (1, 1));
        grid.items.add (juce::GridItem (panels).withArea (2, 1));
        grid.performLayout (getLocalBounds());
    }

private:
    mx::MxTabBar tabs;
    EchoPanelContainer panels;
};

class EchoMasterEditor final : public juce::AudioProcessorEditor,
                               private juce::Timer
{
public:
    explicit EchoMasterEditor (EchoMasterProcessor& effect)
        : juce::AudioProcessorEditor (effect),
          processor (effect),
          state (effect.getParameters()),
          skin (mx::MxSkin::current()),
          shell ("Echo Master", "TAPE / RHYTHM ECHO", mx::MxSizeClass::L),
          mainArea (state, processor),
          secondaryPanels (state, processor)
    {
        skin.textureOpacity = 0.04f;
        shell.setPresetControlsVisible (true);
        shell.setABControlVisible (true);
        abState.initialise (processor);
        shell.onABToggled = [this] (bool toB)
        {
            abState.swapTo (processor, toB);
            updateUi();
        };
        shell.setSkin (skin);
        mainArea.setSkin (skin);
        secondaryPanels.setSkin (skin);
        shell.setBody (mainArea);
        shell.setSecondaryPanel (&secondaryPanels);
        shell.onResetRequested = [this] { resetParameters(); };
        std::vector<mx::MxFactoryPreset> presets;
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Init"));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Slapback", {
            { "mode", "Single Echo" }, { "style", "Studio Tape" },
            { "sync_mode", "Milliseconds" }, { "delay_ms", "120 ms" },
            { "delay_right_ms", "120 ms" }, { "feedback", "14%" },
            { "mix", "22%" }, { "saturation", "10%" }, { "low_cut_hz", "120 Hz" },
            { "high_cut_hz", "12000 Hz" }, { "width", "35%" },
            { "output_gain_db", "-1 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Tape Echo", {
            { "mode", "Dual Echo" }, { "style", "Space Echo" },
            { "sync_mode", "Milliseconds" }, { "delay_ms", "360 ms" },
            { "delay_right_ms", "540 ms" }, { "feedback", "55%" },
            { "mix", "35%" }, { "saturation", "42%" }, { "low_cut_hz", "90 Hz" },
            { "high_cut_hz", "6500 Hz" }, { "wobble_depth_ms", "3 ms" },
            { "wobble_rate_hz", "0.25 Hz" }, { "output_gain_db", "-1.5 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Ping Pong", {
            { "mode", "Ping Pong" }, { "style", "Digital Delay" },
            { "sync_mode", "BPM" }, { "division_left", "1/8" },
            { "division_right", "1/8 dotted" }, { "feedback", "40%" },
            { "mix", "32%" }, { "width", "160%" }, { "offset_ms", "25 ms" },
            { "pan_shape", "Alternate" }, { "input_gain_db", "-1 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Rhythm Echo", {
            { "mode", "Rhythm Echo" }, { "style", "Digital Delay" },
            { "sync_mode", "BPM" }, { "delay_ms", "375 ms" },
            { "delay_right_ms", "500 ms" }, { "feedback", "24%" },
            { "mix", "30%" }, { "repeat_count", "6 taps" },
            { "pattern_length_beats", "4 beats" }, { "warp", "12%" },
            { "grid_beats", "1/16" }, { "rhythm_shape", "Decay" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "15 ips Vocal Plate", {
            { "mode", "Single Echo" }, { "style", "Master Tape" },
            { "sync_mode", "Host" }, { "division_left", "1/8" },
            { "feedback", "28%" }, { "mix", "26%" },
            { "saturation", "22%" }, { "low_cut_hz", "180 Hz" },
            { "high_cut_hz", "9000 Hz" }, { "diffusion_amount", "32%" },
            { "diffusion_size_ms", "26 ms" }, { "output_gain_db", "-0.5 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Echoplex Guitar", {
            { "mode", "Single Echo" }, { "style", "EchoPlex" },
            { "sync_mode", "Milliseconds" }, { "delay_ms", "285 ms" },
            { "feedback", "44%" }, { "mix", "34%" },
            { "saturation", "35%" }, { "low_cut_hz", "90 Hz" },
            { "high_cut_hz", "7200 Hz" }, { "wobble_depth_ms", "2.2 ms" },
            { "wobble_rate_hz", "0.45 Hz" }, { "width", "65%" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "BBD Analog Memory", {
            { "mode", "Dual Echo" }, { "style", "Memory Man" },
            { "sync_mode", "BPM" }, { "division_left", "1/4" },
            { "division_right", "1/8 dotted" }, { "feedback", "48%" },
            { "mix", "32%" }, { "saturation", "28%" },
            { "low_cut_hz", "100 Hz" }, { "high_cut_hz", "4800 Hz" },
            { "wobble_depth_ms", "4.5 ms" }, { "wobble_rate_hz", "0.65 Hz" },
            { "width", "135%" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "DM-2 Tight Slap", {
            { "mode", "Single Echo" }, { "style", "DM-2" },
            { "sync_mode", "Milliseconds" }, { "delay_ms", "95 ms" },
            { "feedback", "18%" }, { "mix", "28%" },
            { "saturation", "24%" }, { "low_cut_hz", "110 Hz" },
            { "high_cut_hz", "5200 Hz" }, { "width", "40%" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Pink Binson Swirl", {
            { "mode", "Dual Echo" }, { "style", "Binsonette" },
            { "sync_mode", "Milliseconds" }, { "delay_ms", "310 ms" },
            { "delay_right_ms", "465 ms" }, { "feedback", "62%" },
            { "mix", "36%" }, { "saturation", "40%" },
            { "diffusion_amount", "24%" }, { "wobble_depth_ms", "2.8 ms" },
            { "wobble_rate_hz", "0.38 Hz" }, { "width", "150%" },
            { "output_gain_db", "-1 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Dark Oil Can", {
            { "mode", "Ping Pong" }, { "style", "TelRay" },
            { "sync_mode", "BPM" }, { "division_left", "1/8" },
            { "division_right", "1/4" }, { "feedback", "52%" },
            { "mix", "34%" }, { "low_cut_hz", "140 Hz" },
            { "high_cut_hz", "4200 Hz" }, { "wobble_depth_ms", "5 ms" },
            { "wobble_rate_hz", "0.42 Hz" }, { "wobble_shape", "Random Walk" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Stereo CE-1 Chorus", {
            { "mode", "Dual Echo" }, { "style", "CE-1 Chorus" },
            { "sync_mode", "Milliseconds" }, { "delay_ms", "14 ms" },
            { "delay_right_ms", "22 ms" }, { "feedback", "8%" },
            { "mix", "45%" }, { "wobble_depth_ms", "3.5 ms" },
            { "wobble_rate_hz", "0.55 Hz" }, { "width", "165%" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Lo-Fi AM Throw", {
            { "mode", "Single Echo" }, { "style", "AM Radio" },
            { "sync_mode", "Host" }, { "division_left", "1/4" },
            { "feedback", "45%" }, { "mix", "30%" },
            { "saturation", "52%" }, { "low_cut_hz", "320 Hz" },
            { "high_cut_hz", "3800 Hz" }, { "output_gain_db", "-1 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Shimmering Diffused", {
            { "mode", "Ping Pong" }, { "style", "Ambient" },
            { "sync_mode", "Host" }, { "division_left", "1/4" },
            { "division_right", "1/8 dotted" }, { "feedback", "68%" },
            { "mix", "38%" }, { "diffusion_amount", "65%" },
            { "diffusion_size_ms", "42 ms" }, { "high_cut_hz", "8500 Hz" },
            { "width", "175%" }, { "output_gain_db", "-1.5 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Syncopated Rhythm", {
            { "mode", "Rhythm Echo" }, { "style", "Analog Delay" },
            { "sync_mode", "BPM" }, { "feedback", "30%" },
            { "mix", "32%" }, { "repeat_count", "8 taps" },
            { "pattern_length_beats", "4 beats" }, { "warp", "-15%" },
            { "grid_beats", "1/16" }, { "rhythm_shape", "Swell" },
            { "pan_shape", "Sweep" }
        }));
        presetManager = std::make_unique<mx::MxPresetManager> (
            processor, "Echo Master", std::move (presets),
            state.state.getProperty ("presetName").toString().isEmpty()
                ? "Init" : state.state.getProperty ("presetName").toString(),
            [this] (const juce::String& name)
            {
                state.state.setProperty ("presetName", name, nullptr);
            });
        presetController = std::make_unique<mx::MxPresetController> (shell, *presetManager);
        presetController->onPresetLoaded = [this] { updateUi(); };
        shell.setResetControlVisible (true);
        shell.onResetRequested = [this]
        {
            juce::String error;
            if (! presetManager->loadPreset (0, error))
            {
                juce::Logger::writeToLog (error);
                return;
            }
            if (presetController->onPresetLoaded)
                presetController->onPresetLoaded();
            presetController->refresh();
        };
        mainArea.onRhythmModeSelected = [this]
        {
            secondaryPanels.selectPanel (2);
        };
        if (selectedIndex (state.getRawParameterValue ("mode")->load(), 4) == 3)
            secondaryPanels.selectPanel (2);
        addAndMakeVisible (shell);

        const auto size = mx::MxPluginShell::sizeForClass (mx::MxSizeClass::L);
        setSize (size.x, size.y);
        setResizable (false, false);
        startTimerHz (30);
        updateUi();
    }

private:
    void resetParameters()
    {
        const auto resetParameter = [this] (const juce::String& id)
        {
            if (auto* parameter = state.getParameter (id))
                parameter->setValueNotifyingHost (parameter->getDefaultValue());
        };
        for (const auto* id : {
                 "mode", "style", "sync_mode", "tempo_bpm", "delay_ms",
                 "delay_right_ms", "division_left", "division_right", "feedback",
                 "mix", "saturation", "input_gain_db", "output_gain_db",
                 "low_cut_hz", "high_cut_hz", "width", "offset_ms", "accent",
                 "balance", "feedback_mix", "feedback_balance", "prime_numbers",
                 "repeat_count", "pattern_length_beats", "warp", "grid_beats",
                 "rhythm_shape", "pan_shape", "diffusion_amount", "diffusion_size_ms",
                 "wobble_depth_ms", "wobble_rate_hz", "wobble_shape", "low_eq_gain",
                 "low_eq_decay", "mid_eq_gain", "mid_eq_decay", "high_eq_gain",
                 "high_eq_decay" })
            resetParameter (id);
        for (int tap = 0; tap < EchoMasterProcessor::tapCount; ++tap)
        {
            const auto suffix = juce::String (tap);
            resetParameter ("tap_time_" + suffix);
            resetParameter ("tap_level_" + suffix);
        }
        secondaryPanels.selectPanel (0);
        updateUi();
    }

    void updateUi()
    {
        mainArea.update (processor);
        secondaryPanels.update();
    }

    void timerCallback() override { updateUi(); }

    EchoMasterProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    mx::MxSkin skin;
    mx::MxPluginShell shell;
    MxAudioProcessorABState abState;
    EchoMainArea mainArea;
    EchoSecondaryPanels secondaryPanels;
    std::unique_ptr<mx::MxPresetManager> presetManager;
    std::unique_ptr<mx::MxPresetController> presetController;
};
}

juce::AudioProcessorEditor* createEchoMasterEditor (EchoMasterProcessor& processor)
{
    return new EchoMasterEditor (processor);
}
