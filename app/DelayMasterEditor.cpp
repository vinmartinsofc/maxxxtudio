#include "DelayMasterEditor.h"

#include "Fonts.h"
#include "MxButton.h"
#include "MxComboBox.h"
#include "MxGlassDisplay.h"
#include "MxKnob.h"
#include "MxKnobRow.h"
#include "MxLayoutTokens.h"
#include "MxPanel.h"
#include "MxPluginShell.h"
#include "MxABStateHelper.h"
#include "MxPresetController.h"
#include "MxPresetManager.h"
#include "MxSkin.h"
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
constexpr int insetContentPadding = 6;

int selectedIndex (float value, int count)
{
    return std::clamp (static_cast<int> (std::round (value)), 0, count - 1);
}

const juce::StringArray& delayDivisionNames()
{
    static const juce::StringArray names {
        "1/1", "1/2", "1/2 dotted", "1/2 triplet", "1/4", "1/4 dotted",
        "1/4 triplet", "1/8", "1/8 dotted", "1/8 triplet", "1/16",
        "1/16 triplet", "1/32"
    };
    return names;
}

constexpr std::array<double, 13> divisionBeats {
    4.0, 2.0, 3.0, 4.0 / 3.0, 1.0, 1.5, 2.0 / 3.0,
    0.5, 0.75, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125
};

class DelayChoiceControl final : public juce::Component
{
public:
    DelayChoiceControl (juce::AudioProcessorValueTreeState& state,
                        const juce::String& parameterId, const juce::String& labelText,
                        const juce::StringArray& choices)
        : label (labelText),
          combo (parameterId)
    {
        setName (parameterId);
        label.setName (parameterId + "_label");
        label.setTransparentBackground (true);
        label.setTextRole (mx::MxValueField::TextRole::Secondary);
        label.setFont (Fonts::label (mx::MxLayoutTokens::labelFontSize));
        label.setJustificationType (juce::Justification::centredLeft);
        combo.addItemList (choices, 1);
        combo.attachTo (state, parameterId);
        addAndMakeVisible (label);
        addAndMakeVisible (combo);
    }

    void setSkin (mx::MxSkin skin)
    {
        label.setSkin (skin);
        combo.setSkin (std::move (skin));
    }

    mx::MxComboBox& getCombo() noexcept { return combo; }

    void resized() override
    {
        juce::Grid grid;
        grid.templateColumns = {
            juce::Grid::TrackInfo (juce::Grid::Px (mx::MxLayoutTokens::choiceLabelWidth)),
            juce::Grid::TrackInfo (juce::Grid::Fr (1))
        };
        grid.templateRows = {
            juce::Grid::TrackInfo (juce::Grid::Px (mx::MxLayoutTokens::controlHeight))
        };
        grid.columnGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
        grid.items.add (juce::GridItem (label));
        grid.items.add (juce::GridItem (combo));
        grid.performLayout (getLocalBounds());
    }

private:
    mx::MxValueField label;
    mx::MxComboBox combo;
};

class DelayOutputMeters final : public juce::Component
{
public:
    DelayOutputMeters()
    {
        setName ("output_meter_strip");
        meter.setName ("output_level_meter");
        addAndMakeVisible (meter);
    }

    void setLevels (float left, float right)
    {
        meter.setLevels (left, right);
    }

    void resized() override
    {
        meter.setBounds (getLocalBounds());
    }

private:
    StereoLevelMeter meter { StereoLevelMeter::Density::Detailed };
};

class DelayCompactChoice final : public juce::Component
{
public:
    DelayCompactChoice (juce::AudioProcessorValueTreeState& state,
                        const juce::String& parameterId, const juce::String& labelText,
                        const juce::StringArray& choices)
        : label (labelText),
          combo (parameterId)
    {
        setName (parameterId);
        label.setName (parameterId + "_label");
        label.setTransparentBackground (true);
        label.setTextRole (mx::MxValueField::TextRole::Secondary);
        label.setFont (Fonts::label (mx::MxLayoutTokens::labelFontSize));
        label.setJustificationType (juce::Justification::centred);
        combo.addItemList (choices, 1);
        combo.attachTo (state, parameterId);
        addAndMakeVisible (label);
        addAndMakeVisible (combo);
    }

    void setSkin (mx::MxSkin skin)
    {
        label.setSkin (skin);
        combo.setSkin (std::move (skin));
    }

    mx::MxComboBox& getCombo() noexcept { return combo; }

    int getPreferredHeight() const noexcept
    {
        return mx::MxLayoutTokens::groupLabelHeight + mx::MxLayoutTokens::gap
             + mx::MxLayoutTokens::controlHeight;
    }

    void resized() override
    {
        juce::Grid grid;
        grid.templateColumns = { juce::Grid::TrackInfo (juce::Grid::Fr (1)) };
        grid.templateRows = {
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::groupLabelHeight)),
            juce::Grid::TrackInfo (juce::Grid::Px (mx::MxLayoutTokens::controlHeight)),
            juce::Grid::TrackInfo (juce::Grid::Fr (1))
        };
        grid.rowGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
        grid.items.add (juce::GridItem (label).withArea (1, 1));
        grid.items.add (juce::GridItem (combo).withArea (2, 1));
        grid.performLayout (getLocalBounds());
    }

private:
    mx::MxValueField label;
    mx::MxComboBox combo;
};

class DelayBpmField final : public juce::Component
{
public:
    explicit DelayBpmField (juce::AudioProcessorValueTreeState& state)
    {
        setName ("tempo_bpm_field");
        value.setTextRole (mx::MxValueField::TextRole::Value);
        value.setName ("tempo_bpm_value");
        value.setTooltip ("Standalone tempo in BPM");
        value.setEditable (true, true, false);
        value.setHideTextWhileEditing (true);
        value.onEditorShow = [this]
        {
            if (auto* editor = value.getCurrentTextEditor())
                editor->setInputRestrictions (6, "0123456789.");
        };
        valueFieldSlider.setName ("tempo_bpm");
        valueFieldSlider.setSliderStyle (juce::Slider::LinearBar);
        valueFieldSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        attachment = std::make_unique<
            juce::AudioProcessorValueTreeState::SliderAttachment> (
                state, "tempo_bpm", valueFieldSlider);
        value.onTextChange = [this]
        {
            const auto requested = value.getText().getDoubleValue();
            const auto bpm = juce::jlimit (valueFieldSlider.getMinimum(),
                                           valueFieldSlider.getMaximum(), requested);
            valueFieldSlider.setValue (bpm, juce::sendNotificationSync);
            setBpm (valueFieldSlider.getValue());
        };
        addAndMakeVisible (value);
        addChildComponent (valueFieldSlider);
        setBpm (state.getRawParameterValue ("tempo_bpm")->load());
    }

    void setSkin (mx::MxSkin skin) { value.setSkin (std::move (skin)); }

    void setBpm (double bpm)
    {
        const auto bounded = juce::jlimit (valueFieldSlider.getMinimum(),
                                           valueFieldSlider.getMaximum(), bpm);
        const auto nearestInteger = juce::roundToInt (bounded);
        const auto text = std::abs (bounded - nearestInteger) < 0.005
            ? juce::String (nearestInteger) : juce::String (bounded, 2);
        if (! value.isBeingEdited() && value.getText() != text)
            value.setText (text, juce::dontSendNotification);
    }

    void resized() override { value.setBounds (getLocalBounds()); }

private:
    mx::MxValueField value;
    juce::Slider valueFieldSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

class DelayDisplayControls final : public juce::Component
{
public:
    explicit DelayDisplayControls (juce::AudioProcessorValueTreeState& state)
        : parameterState (&state),
          timeMode (state, "sync_mode", "TIME MODE",
                      { "HOST", "BPM", "MS" }),
          bpmField (state),
          dualTime (state, "dual", "DUAL TIME"),
          crossFeedback (state, "ping_pong", "CROSS FEEDBACK"),
          invertLeft (state, "invert_left", "INVERT L"),
          invertRight (state, "invert_right", "INVERT R")
    {
        setName ("display_controls");
        dualTime.setName ("dual");
        crossFeedback.setName ("ping_pong");
        invertLeft.setName ("invert_left");
        invertRight.setName ("invert_right");
        dualTime.setTooltip ("Use an independent right-channel delay time");
        crossFeedback.setTooltip ("Route repeats across the stereo channels");
        invertLeft.setTooltip ("Invert the left-channel repeats");
        invertRight.setTooltip ("Invert the right-channel repeats");
        dualTime.setPairLeftAligned (true);
        crossFeedback.setPairLeftAligned (true);
        invertLeft.setPairLeftAligned (true);
        invertRight.setPairLeftAligned (true);
        const std::array<juce::Component*, 6> displayControls {
            &timeMode, &bpmField, &dualTime, &crossFeedback, &invertLeft, &invertRight
        };
        for (auto* component : displayControls)
            addAndMakeVisible (*component);
        timeMode.getCombo().getComboBox().onChange = [this]
        {
            update();
            if (onTimeModeChanged)
                onTimeModeChanged();
        };
        update();
    }

    std::function<void()> onTimeModeChanged;

    void setSkin (mx::MxSkin skin)
    {
        timeMode.setSkin (skin);
        bpmField.setSkin (skin);
        dualTime.setSkin (skin);
        crossFeedback.setSkin (skin);
        invertLeft.setSkin (skin);
        invertRight.setSkin (std::move (skin));
    }

    void update()
    {
        const auto mode = timeMode.getCombo().getSelectedId();
        if (mode != lastTimeMode)
        {
            bpmField.setVisible (mode == 2);
            lastTimeMode = mode;
            resized();
        }
        if (mode == 2)
            bpmField.setBpm (stateTempo());
    }

    void resized() override
    {
        juce::Grid grid;
        grid.templateColumns = {
            juce::Grid::TrackInfo (juce::Grid::Fr (1)),
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::bpmValueFieldWidth))
        };
        grid.templateRows = {
            juce::Grid::TrackInfo (juce::Grid::Px (mx::MxLayoutTokens::controlHeight)),
            juce::Grid::TrackInfo (juce::Grid::Px (mx::MxLayoutTokens::controlHeight)),
            juce::Grid::TrackInfo (juce::Grid::Px (mx::MxLayoutTokens::controlHeight)),
            juce::Grid::TrackInfo (juce::Grid::Px (mx::MxLayoutTokens::controlHeight)),
            juce::Grid::TrackInfo (juce::Grid::Px (mx::MxLayoutTokens::controlHeight))
        };
        grid.columnGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
        grid.rowGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
        grid.items.add (juce::GridItem (timeMode).withArea (1, 1));
        grid.items.add (juce::GridItem (bpmField).withArea (1, 2));
        grid.items.add (juce::GridItem (dualTime).withArea (2, 1, 2, 2));
        grid.items.add (juce::GridItem (crossFeedback).withArea (3, 1, 3, 2));
        grid.items.add (juce::GridItem (invertLeft).withArea (4, 1, 4, 2));
        grid.items.add (juce::GridItem (invertRight).withArea (5, 1, 5, 2));
        grid.performLayout (getLocalBounds());
    }

private:
    double stateTempo() const
    {
        return parameterState->getRawParameterValue ("tempo_bpm")->load();
    }

    juce::AudioProcessorValueTreeState* parameterState = nullptr;
    DelayChoiceControl timeMode;
    DelayBpmField bpmField;
    mx::MxToggle dualTime, crossFeedback, invertLeft, invertRight;
    int lastTimeMode = 0;
};

class DelayDisplayRow final : public juce::Component
{
public:
    explicit DelayDisplayRow (juce::AudioProcessorValueTreeState& state)
        : controls (state)
    {
        setName ("delay_display_row");
        visualizer.setName ("tap_visualizer");
        controls.onTimeModeChanged = [this]
        {
            if (onTimeModeChanged)
                onTimeModeChanged();
        };
        addAndMakeVisible (visualizer);
        addAndMakeVisible (controls);
    }

    std::function<void()> onTimeModeChanged;

    mx::MxGlassDisplay& getVisualizer() noexcept { return visualizer; }

    void setSkin (mx::MxSkin skin)
    {
        visualizer.setSkin (skin);
        controls.setSkin (std::move (skin));
    }

    void update()
    {
        controls.update();
        visualizer.repaint();
    }

    void resized() override
    {
        juce::Grid grid;
        grid.templateColumns = {
            juce::Grid::TrackInfo (juce::Grid::Fr (1)),
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::displayControlColumnWidth))
        };
        grid.templateRows = { juce::Grid::TrackInfo (juce::Grid::Fr (1)) };
        grid.columnGap = juce::Grid::Px (mx::MxLayoutTokens::groupGap);
        grid.items.add (juce::GridItem (visualizer).withArea (1, 1));
        grid.items.add (juce::GridItem (controls).withArea (1, 2));
        grid.performLayout (getLocalBounds());
    }

private:
    mx::MxGlassDisplay visualizer;
    DelayDisplayControls controls;
};

class DelayModulationGroup final : public juce::Component
{
public:
    DelayModulationGroup (juce::AudioProcessorValueTreeState& state,
                          mx::MxKnob& depth, mx::MxKnob& rate)
        : knobsHeight (depth.getPreferredHeight()),
          shape (state, "mod_shape", "LFO SHAPE",
                 { "SINE", "TRI", "SQR" })
    {
        setName ("modulation_group");
        title.setName ("modulation_group_label");
        title.setText ("MODULATION", juce::dontSendNotification);
        title.setTransparentBackground (true);
        title.setTextRole (mx::MxValueField::TextRole::Secondary);
        title.setFont (Fonts::label (mx::MxLayoutTokens::labelFontSize));
        title.setJustificationType (juce::Justification::centredLeft);
        knobs.setName ("modulation_knobs");
        knobs.setKnob (0, &depth);
        knobs.setKnob (1, &rate);
        addAndMakeVisible (inset);
        addAndMakeVisible (title);
        addAndMakeVisible (knobs);
        addAndMakeVisible (shape);
    }

    void setSkin (mx::MxSkin skin)
    {
        inset.setSkin (skin);
        title.setSkin (skin);
        shape.setSkin (std::move (skin));
    }

    int getPreferredHeight() const noexcept
    {
        return mx::MxLayoutTokens::groupLabelHeight + mx::MxLayoutTokens::gap
             + knobsHeight + 2 * insetContentPadding;
    }

    void resized() override
    {
        inset.setBounds (getLocalBounds());
        const auto contentBounds = getLocalBounds().reduced (insetContentPadding);
        juce::Grid grid;
        grid.templateColumns = {
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::knobCellWidth * 2)),
            juce::Grid::TrackInfo (juce::Grid::Fr (1))
        };
        grid.templateRows = {
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::groupLabelHeight)),
            juce::Grid::TrackInfo (juce::Grid::Px (knobsHeight))
        };
        grid.columnGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
        grid.rowGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
        grid.items.add (juce::GridItem (title).withArea (1, 1, 1, 2));
        grid.items.add (juce::GridItem (knobs).withArea (2, 1));
        grid.items.add (juce::GridItem (shape).withArea (2, 2));
        grid.performLayout (contentBounds);
    }

private:
    mx::MxInsetSection inset;
    mx::MxValueField title;
    mx::MxKnobRow knobs { 2 };
    int knobsHeight;
    DelayCompactChoice shape;
};

class DelayFilterControlsRow final : public juce::Component
{
public:
    DelayFilterControlsRow (mx::MxKnob& highPass, mx::MxToggle& highPassActive,
                            mx::MxToggle& linkFilters, mx::MxKnob& lowPass,
                            mx::MxToggle& lowPassActive)
        : highPassKnob (highPass),
          highPassToggle (highPassActive),
          linkToggle (linkFilters),
          lowPassKnob (lowPass),
          lowPassToggle (lowPassActive)
    {
        setName ("filter_controls_row");
        addAndMakeVisible (highPassKnob);
        addAndMakeVisible (highPassToggle);
        addAndMakeVisible (linkToggle);
        addAndMakeVisible (lowPassKnob);
        addAndMakeVisible (lowPassToggle);
    }

    void resized() override
    {
        juce::Grid grid;
        grid.templateColumns = {
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::knobCellWidth)),
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::filterToggleWidth - 2 * insetContentPadding / 3)),
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::filterToggleWidth - 2 * insetContentPadding / 3)),
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::knobCellWidth)),
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::filterToggleWidth - 2 * insetContentPadding / 3))
        };
        grid.templateRows = { juce::Grid::TrackInfo (juce::Grid::Fr (1)) };
        grid.columnGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
        grid.items.add (juce::GridItem (highPassKnob).withArea (1, 1));
        grid.items.add (juce::GridItem (highPassToggle).withArea (1, 2));
        grid.items.add (juce::GridItem (linkToggle).withArea (1, 3));
        grid.items.add (juce::GridItem (lowPassKnob).withArea (1, 4));
        grid.items.add (juce::GridItem (lowPassToggle).withArea (1, 5));
        grid.performLayout (getLocalBounds());
    }

private:
    mx::MxKnob& highPassKnob;
    mx::MxToggle& highPassToggle;
    mx::MxToggle& linkToggle;
    mx::MxKnob& lowPassKnob;
    mx::MxToggle& lowPassToggle;
};

class DelayFiltersGroup final : public juce::Component
{
public:
    DelayFiltersGroup (DelayFilterControlsRow& controls, mx::MxKnob& highPass)
        : controlsRow (controls),
          controlHeight (highPass.getPreferredHeight())
    {
        setName ("filters_group");
        title.setName ("filters_group_label");
        title.setText ("FILTERS", juce::dontSendNotification);
        title.setTransparentBackground (true);
        title.setTextRole (mx::MxValueField::TextRole::Secondary);
        title.setFont (Fonts::label (mx::MxLayoutTokens::labelFontSize));
        title.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (inset);
        addAndMakeVisible (title);
        addAndMakeVisible (controlsRow);
    }

    void setSkin (mx::MxSkin skin)
    {
        inset.setSkin (skin);
        title.setSkin (std::move (skin));
    }

    int getPreferredHeight() const noexcept
    {
        return mx::MxLayoutTokens::groupLabelHeight + mx::MxLayoutTokens::gap
             + controlHeight + 2 * insetContentPadding;
    }

    void resized() override
    {
        inset.setBounds (getLocalBounds());
        const auto contentBounds = getLocalBounds().reduced (insetContentPadding);
        juce::Grid grid;
        grid.templateColumns = { juce::Grid::TrackInfo (juce::Grid::Fr (1)) };
        grid.templateRows = {
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::groupLabelHeight)),
            juce::Grid::TrackInfo (juce::Grid::Px (controlHeight))
        };
        grid.rowGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
        grid.items.add (juce::GridItem (title).withArea (1, 1));
        grid.items.add (juce::GridItem (controlsRow).withArea (2, 1));
        grid.performLayout (contentBounds);
    }

private:
    mx::MxInsetSection inset;
    mx::MxValueField title;
    DelayFilterControlsRow& controlsRow;
    int controlHeight;
};

class DelaySecondaryRow final : public juce::Component
{
public:
    DelaySecondaryRow (DelayModulationGroup& modulation, DelayFiltersGroup& filters)
        : modulationGroup (modulation),
          filtersGroup (filters)
    {
        setName ("secondary_controls_row");
        addAndMakeVisible (modulationGroup);
        addAndMakeVisible (filtersGroup);
    }

    int getPreferredHeight() const noexcept
    {
        return juce::jmax (modulationGroup.getPreferredHeight(),
                           filtersGroup.getPreferredHeight());
    }

    void resized() override
    {
        juce::Grid grid;
        grid.templateColumns = {
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::knobCellWidth * 2
                + mx::MxLayoutTokens::gap + mx::MxLayoutTokens::compactChoiceWidth)),
            juce::Grid::TrackInfo (juce::Grid::Fr (1))
        };
        grid.templateRows = { juce::Grid::TrackInfo (juce::Grid::Fr (1)) };
        grid.columnGap = juce::Grid::Px (mx::MxLayoutTokens::groupGap);
        grid.items.add (juce::GridItem (modulationGroup).withArea (1, 1));
        grid.items.add (juce::GridItem (filtersGroup).withArea (1, 2));
        grid.performLayout (getLocalBounds());
    }

private:
    DelayModulationGroup& modulationGroup;
    DelayFiltersGroup& filtersGroup;
};

class DelayBottomControlsRow final : public juce::Component
{
public:
    DelayBottomControlsRow (DelayChoiceControl& color, mx::MxToggle& loFi)
        : colorControl (color),
          loFiToggle (loFi)
    {
        setName ("bottom_controls_row");
        addAndMakeVisible (colorControl);
        addAndMakeVisible (loFiToggle);
    }

    void resized() override
    {
        juce::Grid grid;
        grid.templateColumns = {
            juce::Grid::TrackInfo (juce::Grid::Fr (1)),
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::bottomColorControlWidth)),
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::bottomToggleWidth)),
            juce::Grid::TrackInfo (juce::Grid::Fr (1))
        };
        grid.templateRows = { juce::Grid::TrackInfo (juce::Grid::Px (
            mx::MxLayoutTokens::controlHeight)) };
        grid.columnGap = juce::Grid::Px (mx::MxLayoutTokens::groupGap);
        grid.items.add (juce::GridItem (colorControl).withArea (1, 2));
        grid.items.add (juce::GridItem (loFiToggle).withArea (1, 3));
        grid.performLayout (getLocalBounds());
    }

private:
    DelayChoiceControl& colorControl;
    mx::MxToggle& loFiToggle;
};

class DelayMainRow final : public juce::Component
{
public:
    DelayMainRow (mx::MxKnobRow& knobs, DelayOutputMeters& meters)
        : knobRow (knobs),
          outputMeters (meters)
    {
        setName ("main_controls_row");
        addAndMakeVisible (knobRow);
        addAndMakeVisible (outputMeters);
    }

    void resized() override
    {
        juce::Grid grid;
        grid.templateColumns = {
            juce::Grid::TrackInfo (juce::Grid::Fr (1)),
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::stereoMeterStripWidth))
        };
        grid.templateRows = { juce::Grid::TrackInfo (juce::Grid::Fr (1)) };
        grid.columnGap = juce::Grid::Px (mx::MxLayoutTokens::groupGap);
        grid.items.add (juce::GridItem (knobRow).withArea (1, 1));
        grid.items.add (juce::GridItem (outputMeters).withArea (1, 2));
        grid.performLayout (getLocalBounds());
    }

private:
    mx::MxKnobRow& knobRow;
    DelayOutputMeters& outputMeters;
};

class DelayControlsBody final : public juce::Component,
                                private juce::Slider::Listener
{
public:
    DelayControlsBody (juce::AudioProcessorValueTreeState& parameterState,
                       DelayMasterProcessor& effect)
        : state (parameterState),
          processor (effect),
          timeLeft (state, "delay_ms", "TIME L", mx::MxPluginKnobSize::Main,
                    mx::ValueFormat::milliseconds),
          timeRight (state, "delay_right_ms", "TIME R", mx::MxPluginKnobSize::Main,
                     mx::ValueFormat::milliseconds),
          feedback (state, "feedback", "FEEDBACK", mx::MxPluginKnobSize::Main,
                    mx::ValueFormat::percent),
          mix (state, "mix", "MIX", mx::MxPluginKnobSize::Main,
               mx::ValueFormat::percent),
          output (state, "output_db", "OUTPUT", mx::MxPluginKnobSize::Main,
                  mx::ValueFormat::decibels),
          movement (state, "mod_depth", "MOVEMENT", mx::MxPluginKnobSize::Secondary,
                    mx::ValueFormat::milliseconds),
          modRate (state, "mod_rate", "LFO RATE", mx::MxPluginKnobSize::Secondary,
                   mx::ValueFormat::hertz),
          highPass (state, "hp_hz", "HIGH PASS", mx::MxPluginKnobSize::Secondary,
                    mx::ValueFormat::hertz),
          lowPass (state, "lp_hz", "LOW PASS", mx::MxPluginKnobSize::Secondary,
                   mx::ValueFormat::hertz),
          highPassActive (state, "hp_enabled", "HP ACTIVE"),
          linkFilters (state, "filter_link", "LINK"),
          lowPassActive (state, "lp_enabled", "LP ACTIVE"),
          loFi (state, "lofi", "LO-FI"),
          colorMode (state, "analog_mode", "COLOR",
                     { "CLEAN", "WARM", "TAPE", "VALVE", "DUST" }),
          mainRow (mainKnobs, outputMeters),
          modulationGroup (state, movement, modRate),
          filterControls (highPass, highPassActive, linkFilters,
                          lowPass, lowPassActive),
          filtersGroup (filterControls, highPass),
          secondaryRow (modulationGroup, filtersGroup),
          bottomRow (colorMode, loFi)
    {
        setName ("delay_controls_body");
        highPassActive.setName ("hp_enabled");
        linkFilters.setName ("filter_link");
        lowPassActive.setName ("lp_enabled");
        loFi.setName ("lofi");
        mainKnobs.setName ("main_knob_row");
        mainKnobs.setKnob (0, &timeLeft);
        mainKnobs.setKnob (1, &timeRight);
        mainKnobs.setKnob (2, &feedback);
        mainKnobs.setKnob (3, &mix);
        mainKnobs.setKnob (4, &output);

        timeLeft.setValueTextOverride ([this] { return divisionText ("division_left"); });
        timeRight.setValueTextOverride ([this] { return divisionText ("division_right"); });
        timeLeft.getSlider().addListener (this);
        timeRight.getSlider().addListener (this);
        highPass.getSlider().addListener (this);
        lowPass.getSlider().addListener (this);

        addAndMakeVisible (mainRow);
        addAndMakeVisible (secondaryRow);
        addAndMakeVisible (bottomRow);
        lastHighPass = static_cast<float> (highPass.getSlider().getValue());
        lastLowPass = static_cast<float> (lowPass.getSlider().getValue());
        updateTimeMode();
    }

    ~DelayControlsBody() override
    {
        timeLeft.getSlider().removeListener (this);
        timeRight.getSlider().removeListener (this);
        highPass.getSlider().removeListener (this);
        lowPass.getSlider().removeListener (this);
    }

    void setSkin (mx::MxSkin skin)
    {
        for (auto* knob : { &timeLeft, &timeRight, &feedback, &mix, &output,
                            &movement, &modRate, &highPass, &lowPass })
            knob->setSkin (skin);
        for (auto* toggle : { &highPassActive, &linkFilters, &lowPassActive, &loFi })
            toggle->setSkin (skin);
        colorMode.setSkin (skin);
        modulationGroup.setSkin (skin);
        filtersGroup.setSkin (skin);
    }

    int getPreferredHeight() const noexcept
    {
        return timeLeft.getPreferredHeight() + secondaryRow.getPreferredHeight()
             + mx::MxLayoutTokens::controlHeight + 2 * mx::MxLayoutTokens::gap;
    }

    void update()
    {
        updateTimeMode();
        outputMeters.setLevels (processor.getOutputPeakLeft(),
                                processor.getOutputPeakRight());
        lastHighPass = static_cast<float> (highPass.getSlider().getValue());
        lastLowPass = static_cast<float> (lowPass.getSlider().getValue());
    }

    void resized() override
    {
        juce::Grid grid;
        grid.templateColumns = { juce::Grid::TrackInfo (juce::Grid::Fr (1)) };
        grid.templateRows = {
            juce::Grid::TrackInfo (juce::Grid::Px (timeLeft.getPreferredHeight())),
            juce::Grid::TrackInfo (juce::Grid::Px (
                secondaryRow.getPreferredHeight())),
            juce::Grid::TrackInfo (juce::Grid::Px (
                mx::MxLayoutTokens::controlHeight))
        };
        grid.rowGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
        grid.items.add (juce::GridItem (mainRow).withArea (1, 1));
        grid.items.add (juce::GridItem (secondaryRow).withArea (2, 1));
        grid.items.add (juce::GridItem (bottomRow).withArea (3, 1));
        grid.performLayout (getLocalBounds());
    }

private:
    juce::String divisionText (const juce::String& parameterId) const
    {
        if (selectedIndex (state.getRawParameterValue ("sync_mode")->load(), 3) == 2)
            return {};

        const auto index = selectedIndex (
            state.getRawParameterValue (parameterId)->load(),
            static_cast<int> (delayDivisionNames().size()));
        return delayDivisionNames()[index];
    }

    void updateTimeMode()
    {
        const auto mode = selectedIndex (
            state.getRawParameterValue ("sync_mode")->load(), 3);
        if (mode == timeBindingMode)
            return;

        updatingTimeAttachments = true;
        timeLeft.setParameterAttachment (state, mode == 2 ? "delay_ms" : "division_left");
        timeRight.setParameterAttachment (
            state, mode == 2 ? "delay_right_ms" : "division_right");
        timeBindingMode = mode;
        updatingTimeAttachments = false;
    }

    void sliderValueChanged (juce::Slider* changedSlider) override
    {
        if (updatingTimeAttachments)
            return;

        if (changedSlider == &timeRight.getSlider()
            && state.getRawParameterValue ("dual")->load() < 0.5f)
            processor.setParameterValue ("dual", 1.0f);

        if (linkingFilters || state.getRawParameterValue ("filter_link")->load() < 0.5f)
            return;

        const auto value = static_cast<float> (changedSlider->getValue());
        const bool changedHighPass = changedSlider == &highPass.getSlider();
        if (! changedHighPass && changedSlider != &lowPass.getSlider())
            return;

        constexpr double minimumCutoff = 20.0;
        constexpr double maximumCutoff = 20000.0;
        const auto previousHighPass = juce::jlimit (
            minimumCutoff, maximumCutoff, static_cast<double> (lastHighPass));
        const auto previousLowPass = juce::jlimit (
            minimumCutoff, maximumCutoff, static_cast<double> (lastLowPass));
        const auto previousChangedValue = changedHighPass
            ? previousHighPass : previousLowPass;
        const auto requestedScale = static_cast<double> (value) / previousChangedValue;
        const auto minimumScale = juce::jmax (minimumCutoff / previousHighPass,
                                              minimumCutoff / previousLowPass);
        const auto maximumScale = juce::jmin (maximumCutoff / previousHighPass,
                                              maximumCutoff / previousLowPass);
        const auto linkedScale = juce::jlimit (minimumScale, maximumScale, requestedScale);
        const auto linkedHighPass = previousHighPass * linkedScale;
        const auto linkedLowPass = previousLowPass * linkedScale;
        linkingFilters = true;
        highPass.getSlider().setValue (linkedHighPass, juce::sendNotificationSync);
        lowPass.getSlider().setValue (linkedLowPass, juce::sendNotificationSync);
        linkingFilters = false;
        processor.setParameterValue (
            changedHighPass ? "lp_hz" : "hp_hz",
            static_cast<float> (changedHighPass ? linkedLowPass : linkedHighPass));
        lastHighPass = static_cast<float> (highPass.getSlider().getValue());
        lastLowPass = static_cast<float> (lowPass.getSlider().getValue());
    }

    juce::AudioProcessorValueTreeState& state;
    DelayMasterProcessor& processor;
    mx::MxKnob timeLeft, timeRight, feedback, mix, output;
    mx::MxKnob movement, modRate, highPass, lowPass;
    mx::MxToggle highPassActive, linkFilters, lowPassActive, loFi;
    DelayChoiceControl colorMode;
    mx::MxKnobRow mainKnobs { 5 };
    DelayOutputMeters outputMeters;
    DelayMainRow mainRow;
    DelayModulationGroup modulationGroup;
    DelayFilterControlsRow filterControls;
    DelayFiltersGroup filtersGroup;
    DelaySecondaryRow secondaryRow;
    DelayBottomControlsRow bottomRow;
    int timeBindingMode = -1;
    float lastHighPass = 80.0f;
    float lastLowPass = 16000.0f;
    bool updatingTimeAttachments = false;
    bool linkingFilters = false;
};

class DelayMasterEditor final : public juce::AudioProcessorEditor,
                                private juce::Timer
{
public:
    explicit DelayMasterEditor (DelayMasterProcessor& effect)
        : juce::AudioProcessorEditor (effect),
          processor (effect),
          state (effect.getParameters()),
          uiSkin (mx::MxSkin::current()),
          shell ("Delay Master", "TIME / STEREO & ANALOG", mx::MxSizeClass::L),
          display (state),
          controls (state, effect),
          tapButton ("TAP")
    {
        uiSkin.textureOpacity = 0.04f;
        tapButton.setActionStyle (true);
        tapButton.setPluginStandardStyle (true);
        tapButton.setIndicatorVisible (true);
        tapButton.setTooltip ("Tap Tempo");
        tapButton.onClick = [this] { tapTempo(); };
        shell.addExtraAction (tapButton, mx::MxLayoutTokens::headerWideActionWidth);

        display.setSkin (uiSkin);
        display.getVisualizer().setContentPainter ([this] (
            juce::Graphics& graphics, juce::Rectangle<float> bounds)
        {
            drawTapVisualizer (graphics, bounds);
        });
        display.onTimeModeChanged = [this] { controls.update(); };

        controls.setSkin (uiSkin);
        tapButton.setSkin (uiSkin);
        shell.setSkin (uiSkin);
        shell.setPresetControlsVisible (true);
        shell.setABControlVisible (true);
        abState.initialise (processor);
        shell.onABToggled = [this] (bool toB)
        {
            abState.swapTo (processor, toB);
            controls.update();
            display.update();
        };
        shell.setDisplay (&display);
        shell.setBody (controls);
        shell.setFooter (nullptr);
        shell.setFooterVisible (false);
        std::vector<mx::MxFactoryPreset> presets;
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Init"));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Short Room Slap", {
            { "delay_ms", "95 ms" }, { "delay_right_ms", "145 ms" },
            { "sync_mode", "Milliseconds" }, { "feedback", "18%" },
            { "mod_depth", "0.4 ms" }, { "mod_rate", "0.2 Hz" },
            { "hp_hz", "120 Hz" }, { "lp_hz", "12000 Hz" },
            { "mix", "24%" }, { "output_db", "0 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Soft Tape", {
            { "delay_ms", "430 ms" }, { "delay_right_ms", "560 ms" },
            { "sync_mode", "Milliseconds" }, { "feedback", "52%" },
            { "mod_depth", "1.8 ms" }, { "mod_rate", "0.22 Hz" },
            { "hp_hz", "90 Hz" }, { "lp_hz", "8200 Hz" },
            { "mix", "38%" }, { "output_db", "-1 dB" }, { "analog_mode", "Tape" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Stereo Bounce", {
            { "delay_ms", "375 ms" }, { "delay_right_ms", "560 ms" },
            { "sync_mode", "BPM" }, { "division_left", "1/4" },
            { "division_right", "1/8" }, { "feedback", "46%" },
            { "mod_rate", "0.3 Hz" }, { "hp_hz", "100 Hz" },
            { "lp_hz", "14500 Hz" }, { "mix", "42%" },
            { "output_db", "-1.5 dB" }, { "ping_pong", "On" }, { "dual", "On" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Dark Dub", {
            { "delay_ms", "480 ms" }, { "delay_right_ms", "620 ms" },
            { "sync_mode", "Milliseconds" }, { "feedback", "48%" },
            { "mod_depth", "2 ms" }, { "mod_rate", "0.16 Hz" },
            { "hp_hz", "220 Hz" }, { "lp_hz", "4800 Hz" },
            { "mix", "48%" }, { "output_db", "-2 dB" }, { "analog_mode", "Tape" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Modulated Glass", {
            { "delay_ms", "250 ms" }, { "delay_right_ms", "380 ms" },
            { "sync_mode", "Milliseconds" }, { "feedback", "30%" },
            { "mod_depth", "7 ms" }, { "mod_rate", "0.45 Hz" },
            { "mod_shape", "Triangle" }, { "hp_hz", "160 Hz" },
            { "lp_hz", "11000 Hz" }, { "mix", "32%" },
            { "output_db", "0 dB" }, { "lofi", "On" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Long Bloom", {
            { "delay_ms", "960 ms" }, { "delay_right_ms", "1200 ms" },
            { "sync_mode", "Host" }, { "division_left", "1/1" },
            { "division_right", "1/2" }, { "feedback", "87%" },
            { "mod_depth", "3 ms" }, { "mod_rate", "0.12 Hz" },
            { "hp_hz", "100 Hz" }, { "lp_hz", "6500 Hz" },
            { "mix", "43%" }, { "output_db", "-2.5 dB" },
            { "dual", "On" }, { "analog_mode", "Valve" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Vocal Dotted 1/8", {
            { "sync_mode", "Host" }, { "division_left", "1/8 dotted" },
            { "division_right", "1/8 dotted" }, { "feedback", "36%" },
            { "hp_enabled", "On" }, { "hp_hz", "240 Hz" },
            { "lp_enabled", "On" }, { "lp_hz", "5200 Hz" },
            { "analog_mode", "Warm" }, { "mix", "26%" },
            { "output_db", "0 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Quarter Note Throw", {
            { "sync_mode", "Host" }, { "division_left", "1/4" },
            { "division_right", "1/4" }, { "feedback", "42%" },
            { "hp_enabled", "On" }, { "hp_hz", "180 Hz" },
            { "lp_enabled", "On" }, { "lp_hz", "6800 Hz" },
            { "analog_mode", "Tape" }, { "mix", "28%" },
            { "output_db", "-0.5 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Haas Stereo Widen", {
            { "sync_mode", "Milliseconds" }, { "dual", "On" },
            { "delay_ms", "11 ms" }, { "delay_right_ms", "23 ms" },
            { "feedback", "0%" }, { "invert_right", "On" },
            { "hp_enabled", "On" }, { "hp_hz", "120 Hz" },
            { "analog_mode", "Clean" }, { "mix", "50%" },
            { "output_db", "-1 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Jet Flanger", {
            { "sync_mode", "Milliseconds" }, { "delay_ms", "4 ms" },
            { "delay_right_ms", "6 ms" }, { "feedback", "64%" },
            { "mod_depth", "3.5 ms" }, { "mod_rate", "0.28 Hz" },
            { "mod_shape", "Triangle" }, { "analog_mode", "Clean" },
            { "mix", "45%" }, { "output_db", "-1 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Classic Vocal Slap", {
            { "sync_mode", "Milliseconds" }, { "delay_ms", "115 ms" },
            { "delay_right_ms", "115 ms" }, { "feedback", "12%" },
            { "hp_enabled", "On" }, { "hp_hz", "220 Hz" },
            { "lp_enabled", "On" }, { "lp_hz", "4500 Hz" },
            { "analog_mode", "Valve" }, { "mix", "34%" },
            { "output_db", "0 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Ping Pong 1/16", {
            { "sync_mode", "Host" }, { "division_left", "1/16" },
            { "division_right", "1/16" }, { "ping_pong", "On" },
            { "feedback", "48%" }, { "hp_enabled", "On" },
            { "hp_hz", "300 Hz" }, { "lp_enabled", "On" },
            { "lp_hz", "7500 Hz" }, { "mix", "30%" },
            { "output_db", "-0.5 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Lo-Fi Cassette Dub", {
            { "sync_mode", "BPM" }, { "division_left", "1/8" },
            { "division_right", "1/4" }, { "dual", "On" },
            { "lofi", "On" }, { "analog_mode", "Dust" },
            { "feedback", "58%" }, { "mod_depth", "2.5 ms" },
            { "mod_rate", "0.32 Hz" }, { "hp_enabled", "On" },
            { "hp_hz", "260 Hz" }, { "lp_enabled", "On" },
            { "lp_hz", "3600 Hz" }, { "mix", "38%" },
            { "output_db", "-1 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Bandpass Radio Echo", {
            { "sync_mode", "Host" }, { "division_left", "1/8" },
            { "division_right", "1/8" }, { "feedback", "40%" },
            { "filter_link", "On" }, { "hp_enabled", "On" },
            { "hp_hz", "450 Hz" }, { "lp_enabled", "On" },
            { "lp_hz", "3200 Hz" }, { "analog_mode", "Warm" },
            { "mix", "32%" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Endless Dub Build", {
            { "sync_mode", "Host" }, { "division_left", "1/4 dotted" },
            { "division_right", "1/8" }, { "dual", "On" },
            { "ping_pong", "On" }, { "feedback", "94%" },
            { "hp_enabled", "On" }, { "hp_hz", "200 Hz" },
            { "lp_enabled", "On" }, { "lp_hz", "4200 Hz" },
            { "analog_mode", "Tape" }, { "mix", "35%" },
            { "output_db", "-2 dB" }
        }));
        presetManager = std::make_unique<mx::MxPresetManager> (
            processor, "Delay Master", std::move (presets),
            state.state.getProperty ("presetName").toString().isEmpty()
                ? "Init" : state.state.getProperty ("presetName").toString(),
            [this] (const juce::String& name)
            {
                state.state.setProperty ("presetName", name, nullptr);
            });
        presetController = std::make_unique<mx::MxPresetController> (shell, *presetManager);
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
        presetController->onPresetLoaded = [this]
        {
            controls.update();
            display.update();
        };
        updateDisplayHeight();
        addAndMakeVisible (shell);

        const auto size = mx::MxPluginShell::sizeForClass (mx::MxSizeClass::L);
        setSize (size.x, size.y);
        setResizable (false, false);
        lastDualEnabled = state.getRawParameterValue ("dual")->load() >= 0.5f;
        lastFeedbackAlert = state.getRawParameterValue ("feedback")->load() > 100.0f;
        startTimerHz (30);
    }

    ~DelayMasterEditor() override
    {
        stopTimer();
    }

    void resized() override
    {
        shell.setBounds (getLocalBounds());
    }

private:
    void updateDisplayHeight()
    {
        const auto availableHeight =
            mx::MxLayoutTokens::sizeClassHeight (shell.getSizeClass())
            - 2 * mx::MxLayoutTokens::outerMargin
            - mx::MxLayoutTokens::headerHeight
            - 2 * mx::MxLayoutTokens::gap;
        shell.setDisplayHeightOverride (availableHeight - controls.getPreferredHeight());
    }

    void setStatus (const juce::String& message)
    {
        tapButton.setTooltip (message);
    }

    void tapTempo()
    {
        const auto now = juce::Time::getMillisecondCounterHiRes();
        if (lastTapTime > 0.0)
        {
            const auto interval = now - lastTapTime;
            if (interval >= 200.0 && interval <= 2000.0)
            {
                processor.applyTap (interval);
                setStatus ("TAP TEMPO UPDATED");
            }
        }
        lastTapTime = now;
    }

    double getTempoForVisualizer() const
    {
        const auto mode = selectedIndex (state.getRawParameterValue ("sync_mode")->load(), 3);
        auto bpm = static_cast<double> (
            state.getRawParameterValue ("tempo_bpm")->load());
        if (mode == 0)
            if (auto* playHead = processor.getPlayHead())
                if (const auto position = playHead->getPosition())
                    if (const auto hostBpm = position->getBpm())
                        bpm = *hostBpm;
        return std::max (bpm, 1.0);
    }

    void drawTapVisualizer (juce::Graphics& graphics, juce::Rectangle<float> bounds)
    {
        bounds = bounds.reduced (static_cast<float> (mx::MxLayoutTokens::displayInset));
        const auto mode = selectedIndex (state.getRawParameterValue ("sync_mode")->load(), 3);
        const auto feedbackAmount = state.getRawParameterValue ("feedback")->load() / 100.0f;
        std::array<double, 2> delayMilliseconds {
            state.getRawParameterValue ("delay_ms")->load(),
            state.getRawParameterValue ("delay_right_ms")->load()
        };
        if (mode != 2)
        {
            const auto beatMilliseconds = 60000.0 / getTempoForVisualizer();
            const auto leftDivision = selectedIndex (
                state.getRawParameterValue ("division_left")->load(),
                static_cast<int> (divisionBeats.size()));
            const auto rightDivision = selectedIndex (
                state.getRawParameterValue ("division_right")->load(),
                static_cast<int> (divisionBeats.size()));
            delayMilliseconds[0] = beatMilliseconds
                * divisionBeats[static_cast<std::size_t> (leftDivision)];
            delayMilliseconds[1] = beatMilliseconds
                * divisionBeats[static_cast<std::size_t> (rightDivision)];
        }
        if (state.getRawParameterValue ("dual")->load() < 0.5f
            || state.getRawParameterValue ("ping_pong")->load() >= 0.5f)
            delayMilliseconds[1] = delayMilliseconds[0];

        const auto timeline = std::max (
            static_cast<double> (mx::MxLayoutTokens::displayTapMinTimelineMilliseconds),
            *std::max_element (delayMilliseconds.begin(), delayMilliseconds.end())
                * mx::MxLayoutTokens::displayTapMaxRepeats);
        const auto labelWidth = static_cast<float> (mx::MxLayoutTokens::meterCaptionWidth);
        const auto laneGap = static_cast<float> (mx::MxLayoutTokens::displayTapLaneGap);
        const auto laneHeight = (bounds.getHeight() - laneGap) * 0.5f;
        const auto plotX = bounds.getX() + labelWidth + laneGap;
        const auto plotWidth = bounds.getRight() - plotX;
        const auto skin = mx::MxSkin::current();
        graphics.setFont (Fonts::label (mx::MxLayoutTokens::displayTapLabelFontSize));

        for (int channel = 0; channel < 2; ++channel)
        {
            const auto laneY = bounds.getY()
                + static_cast<float> (channel) * (laneHeight + laneGap);
            const auto baseline = laneY + laneHeight
                - mx::MxLayoutTokens::displayTapDotRadius;
            const auto colour = channel == 0 ? skin.accentStart : skin.meterYellow;
            graphics.setColour (skin.textSecondary);
            graphics.drawText (channel == 0 ? "L" : "R",
                               juce::Rectangle<int> (
                                   juce::roundToInt (bounds.getX()),
                                   juce::roundToInt (laneY),
                                   mx::MxLayoutTokens::meterCaptionWidth,
                                   juce::roundToInt (laneHeight)),
                               juce::Justification::centredLeft);
            graphics.setColour (skin.textSecondary.withAlpha (0.28f));
            graphics.drawLine (plotX, baseline, bounds.getRight(), baseline,
                               mx::MxLayoutTokens::displayTapBaselineWidth);

            for (int repeat = 0; repeat < mx::MxLayoutTokens::displayTapMaxRepeats; ++repeat)
            {
                const auto time = delayMilliseconds[static_cast<std::size_t> (channel)]
                                * static_cast<double> (repeat + 1);
                const auto proportion = static_cast<float> (time / timeline);
                const auto x = plotX + proportion * plotWidth;
                const auto amplitude = juce::jlimit (
                    0.0f, 1.0f, std::pow (feedbackAmount, static_cast<float> (repeat)));
                const auto top = baseline - amplitude * laneHeight
                    * mx::MxLayoutTokens::displayTapHeightFraction;
                graphics.setColour (colour.withAlpha (juce::jmax (0.16f, amplitude)));
                graphics.drawLine (x, baseline, x, top,
                                   mx::MxLayoutTokens::displayTapLineWidth);
                const auto radius = mx::MxLayoutTokens::displayTapDotRadius;
                graphics.fillEllipse (x - radius, top - radius, radius * 2.0f,
                                      radius * 2.0f);
            }
        }
    }

    void timerCallback() override
    {
        controls.update();
        display.update();

        const auto dualEnabled = state.getRawParameterValue ("dual")->load() >= 0.5f;
        if (dualEnabled != lastDualEnabled)
        {
            setStatus (dualEnabled ? "DUAL TIME ENABLED"
                                   : "ENABLE DUAL TIME FOR RIGHT TIME");
            lastDualEnabled = dualEnabled;
        }

        const auto feedbackAlert = state.getRawParameterValue ("feedback")->load() > 100.0f;
        if (feedbackAlert != lastFeedbackAlert)
        {
            if (feedbackAlert)
                setStatus ("FEEDBACK ABOVE 100%");
            else
                setStatus ("READY");
            lastFeedbackAlert = feedbackAlert;
        }
    }

    DelayMasterProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    mx::MxSkin uiSkin;
    mx::MxPluginShell shell;
    MxAudioProcessorABState abState;
    DelayDisplayRow display;
    DelayControlsBody controls;
    std::unique_ptr<mx::MxPresetManager> presetManager;
    std::unique_ptr<mx::MxPresetController> presetController;
    mx::MxButton tapButton;
    double lastTapTime = 0.0;
    bool lastDualEnabled = false;
    bool lastFeedbackAlert = false;
};
}

juce::AudioProcessorEditor* createDelayMasterEditor (DelayMasterProcessor& processor)
{
    return new DelayMasterEditor (processor);
}
