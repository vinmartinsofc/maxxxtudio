#include "ChorusMasterEditor.h"

#include "ChorusMasterProcessor.h"
#include "MxComboBox.h"
#include "MxGlassDisplay.h"
#include "MxKnob.h"
#include "MxLayoutTokens.h"
#include "MxPluginShell.h"
#include "MxSkin.h"
#include "MxToggle.h"
#include "MxValueField.h"

#include <cmath>
#include <memory>
#include <utility>

namespace
{
class LabeledCombo final : public juce::Component
{
public:
    LabeledCombo (juce::AudioProcessorValueTreeState& state, const juce::String& id,
                  const juce::String& title, const juce::StringArray& choices)
        : label (title), combo (id)
    {
        label.setTransparentBackground (true);
        label.setTextRole (mx::MxValueField::TextRole::Secondary);
        label.setFont (juce::Font (juce::FontOptions (mx::MxLayoutTokens::labelFontSize)));
        label.setJustificationType (juce::Justification::centredLeft);
        combo.addItemList (choices, 1);
        combo.attachTo (state, id);
        addAndMakeVisible (label);
        addAndMakeVisible (combo);
    }

    void setSkin (mx::MxSkin skin)
    {
        label.setSkin (skin);
        combo.setSkin (std::move (skin));
    }

    void resized() override
    {
        auto area = getLocalBounds();
        label.setBounds (area.removeFromTop (16));
        area.removeFromTop (3);
        combo.setBounds (area.removeFromTop (mx::MxLayoutTokens::controlHeight));
    }

private:
    mx::MxValueField label;
    mx::MxComboBox combo;
};
}

class ChorusMasterEditor::ChorusMasterControls final : public juce::Component
{
public:
    explicit ChorusMasterControls (ChorusMasterProcessor& source)
        : processor (source),
          rate (source.getParameters(), "rate", "RATE", mx::KnobSize::M,
                mx::ValueFormat::hertz),
          depth (source.getParameters(), "depth", "DEPTH", mx::KnobSize::M,
                 mx::ValueFormat::percent),
          delay (source.getParameters(), "delay", "DELAY", mx::KnobSize::M,
                 mx::ValueFormat::milliseconds),
          width (source.getParameters(), "width", "WIDTH", mx::KnobSize::M,
                 mx::ValueFormat::percent),
          feedback (source.getParameters(), "feedback", "FEEDBACK", mx::KnobSize::M,
                    mx::ValueFormat::percent),
          mix (source.getParameters(), "mix", "MIX", mx::KnobSize::M,
               mx::ValueFormat::percent),
          mode (source.getParameters(), "mode", "CHARACTER",
                juce::StringArray { "Classic", "Ensemble", "Vibrato" }),
          rateMode (source.getParameters(), "rate_mode", "RATE MODE",
                    juce::StringArray { "Free", "Sync" }),
          division (source.getParameters(), "division", "SYNC DIVISION",
                    juce::StringArray { "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }),
          bypass (source.getParameters(), "bypass", "BYPASS")
    {
        setName ("chorus_master_controls");
        display.setName ("chorus_motion_display");
        display.setSkin (mx::MxSkin::currentAppTheme());
        display.setContentPainter ([this] (juce::Graphics& graphics,
                                            juce::Rectangle<float> bounds)
        {
            paintMotion (graphics, bounds);
        });
        for (auto* knob : { &rate, &depth, &delay, &width, &feedback, &mix })
            addAndMakeVisible (*knob);
        for (auto* control : { &mode, &rateMode, &division })
            addAndMakeVisible (*control);
        addAndMakeVisible (bypass);
        addAndMakeVisible (display);
        applySkin (mx::MxSkin::currentAppTheme());
    }

    ~ChorusMasterControls() override
    {
        display.setContentPainter ({});
    }

    mx::MxGlassDisplay& motionDisplay() noexcept { return display; }

    void applySkin (const mx::MxSkin& skin)
    {
        display.setSkin (skin);
        for (auto* knob : { &rate, &depth, &delay, &width, &feedback, &mix })
            knob->setSkin (skin);
        for (auto* control : { &mode, &rateMode, &division })
            control->setSkin (skin);
        bypass.setSkin (skin);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (mx::MxLayoutTokens::outerMargin);
        auto selectors = area.removeFromTop (49);
        const int selectorWidth = (selectors.getWidth() - 3 * 10 - 100) / 3;
        mode.setBounds (selectors.removeFromLeft (selectorWidth));
        selectors.removeFromLeft (10);
        rateMode.setBounds (selectors.removeFromLeft (selectorWidth));
        selectors.removeFromLeft (10);
        division.setBounds (selectors.removeFromLeft (selectorWidth));
        bypass.setBounds (selectors.removeFromRight (100).withSizeKeepingCentre (
            100, mx::MxLayoutTokens::controlHeight));

        area.removeFromTop (6);
        const int knobWidth = area.getWidth() / 6;
        mx::MxKnob* knobs[] { &rate, &depth, &delay, &width, &feedback, &mix };
        for (int index = 0; index < 6; ++index)
            knobs[index]->setBounds (area.removeFromLeft (knobWidth));
    }

private:
    void paintMotion (juce::Graphics& graphics, juce::Rectangle<float> bounds)
    {
        const auto skin = display.getSkin();
        const auto plot = bounds.reduced (12.0f, 10.0f);
        const auto phase = processor.phase();
        graphics.setColour (skin.textSecondary.withAlpha (0.12f));
        graphics.drawHorizontalLine (static_cast<int> (plot.getCentreY()),
                                     plot.getX(), plot.getRight());

        for (int channel = 0; channel < 2; ++channel)
        {
            juce::Path wave;
            for (int point = 0; point <= 160; ++point)
            {
                const auto x = static_cast<float> (point) / 160.0f;
                const auto angle = 2.0f * 3.14159265358979323846f
                    * (x + phase + (channel == 1 ? 0.25f : 0.0f));
                const auto y = plot.getCentreY() - std::sin (angle) * plot.getHeight() * 0.34f;
                if (point == 0)
                    wave.startNewSubPath (plot.getX() + x * plot.getWidth(), y);
                else
                    wave.lineTo (plot.getX() + x * plot.getWidth(), y);
            }
            graphics.setColour (channel == 0 ? skin.accent.withAlpha (0.72f)
                                              : skin.accentGradientEnd.withAlpha (0.72f));
            graphics.strokePath (wave, juce::PathStrokeType (
                1.6f, juce::PathStrokeType::curved,
                juce::PathStrokeType::rounded));
        }
    }

    ChorusMasterProcessor& processor;
    mx::MxGlassDisplay display;
    mx::MxKnob rate, depth, delay, width, feedback, mix;
    LabeledCombo mode, rateMode, division;
    mx::MxToggle bypass;
};

ChorusMasterEditor::ChorusMasterEditor (ChorusMasterProcessor& effect)
    : juce::AudioProcessorEditor (effect),
      processor (effect),
      controls (std::make_unique<ChorusMasterControls> (effect)),
      shell (std::make_unique<mx::MxPluginShell> (
          "CHORUS MASTER", "STEREO MODULATION", mx::MxSizeClass::L))
{
    shell->setSkin (mx::MxSkin::currentAppTheme());
    shell->setDisplay (&controls->motionDisplay());
    shell->setBody (*controls);
    shell->setDisplayHeightOverride (154);
    addAndMakeVisible (*shell);
    setResizable (true, true);
    setResizeLimits (720, 440, 1200, 720);
    setSize (840, 480);
    startTimerHz (30);
}

ChorusMasterEditor::~ChorusMasterEditor()
{
    stopTimer();
}

void ChorusMasterEditor::resized()
{
    shell->setBounds (getLocalBounds());
}

void ChorusMasterEditor::timerCallback()
{
    controls->motionDisplay().repaint();
}
