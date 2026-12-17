#include "ChorusMasterEditor.h"

#include "ChorusMasterProcessor.h"
#include "MxComboBox.h"
#include "MxGlassDisplay.h"
#include "MxLayoutTokens.h"
#include "MxLavaKnobControl.h"
#include "MxPluginShell.h"
#include "MxPresetController.h"
#include "MxPresetManager.h"
#include "MxSkin.h"
#include "MxSkinManager.h"
#include "MxToggle.h"
#include "MxValueField.h"
#include "NativePluginPresets.h"

#include <array>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

namespace
{
int displayHeightFor (mx::MxSizeClass sizeClass)
{
    switch (sizeClass)
    {
        case mx::MxSizeClass::S: return mx::MxLayoutTokens::chorusCompactDisplayHeight;
        case mx::MxSizeClass::M: return mx::MxLayoutTokens::chorusMediumDisplayHeight;
        case mx::MxSizeClass::L: return mx::MxLayoutTokens::chorusLargeDisplayHeight;
    }

    return mx::MxLayoutTokens::chorusMediumDisplayHeight;
}

juce::Point<int> sizeForClass (mx::MxSizeClass sizeClass)
{
    switch (sizeClass)
    {
        case mx::MxSizeClass::S:
            return { mx::MxLayoutTokens::chorusSizeSWidth,
                     mx::MxLayoutTokens::chorusSizeSHeight };
        case mx::MxSizeClass::M:
            return { mx::MxLayoutTokens::chorusSizeMWidth,
                     mx::MxLayoutTokens::chorusSizeMHeight };
        case mx::MxSizeClass::L:
            return { mx::MxLayoutTokens::chorusSizeLWidth,
                     mx::MxLayoutTokens::chorusSizeLHeight };
    }

    return { mx::MxLayoutTokens::chorusSizeMWidth,
             mx::MxLayoutTokens::chorusSizeMHeight };
}

mx::MxSizeClass sizeClassForWidth (int width)
{
    if (width < mx::MxLayoutTokens::chorusSizeMWidth)
        return mx::MxSizeClass::S;
    if (width < mx::MxLayoutTokens::chorusSizeLWidth)
        return mx::MxSizeClass::M;
    return mx::MxSizeClass::L;
}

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
        label.setBounds (area.removeFromTop (mx::MxLayoutTokens::controlLabelHeight));
        area.removeFromTop (mx::MxLayoutTokens::gap / 2);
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
          rate (source.getParameters(), "rate", "RATE", mx::MxPluginKnobSize::Main,
                mx::MxValuePill::Unit::hertz, 0.05, 8.0),
          depth (source.getParameters(), "depth", "DEPTH", mx::MxPluginKnobSize::Main,
                 mx::MxValuePill::Unit::percent, 0.0, 100.0),
          delay (source.getParameters(), "delay", "DELAY", mx::MxPluginKnobSize::Main,
                 mx::MxValuePill::Unit::milliseconds, 4.0, 30.0),
          width (source.getParameters(), "width", "WIDTH", mx::MxPluginKnobSize::Main,
                 mx::MxValuePill::Unit::percent, 0.0, 100.0),
          feedback (source.getParameters(), "feedback", "FEEDBACK",
                    mx::MxPluginKnobSize::Main, mx::MxValuePill::Unit::percent, 0.0, 60.0),
          mix (source.getParameters(), "mix", "MIX", mx::MxPluginKnobSize::Main,
               mx::MxValuePill::Unit::percent, 0.0, 100.0),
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
        display.setSkin (mx::MxSkin::current());
        display.setContentPainter ([this] (juce::Graphics& graphics,
                                            juce::Rectangle<float> bounds)
        {
            paintMotion (graphics, bounds);
        });
        for (auto* knob : { &rate, &depth, &delay, &width, &feedback, &mix })
            addAndMakeVisible (*knob);
        for (auto* knob : { &depth, &width, &feedback, &mix })
            knob->getKnob().setOriginMarkerVisible (true);
        for (auto* control : { &mode, &rateMode, &division })
            addAndMakeVisible (*control);
        addAndMakeVisible (bypass);
        addAndMakeVisible (display);
        applySkin (mx::MxSkin::current());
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
        auto area = getLocalBounds().reduced (
            mx::MxLayoutTokens::chorusControlInsetX,
            mx::MxLayoutTokens::outerMargin);
        const auto selectorHeight = mx::MxLayoutTokens::controlLabelHeight
                                  + mx::MxLayoutTokens::gap / 2
                                  + mx::MxLayoutTokens::controlHeight;
        const auto knobHeight = rate.getPreferredHeight();
        const auto contentHeight = selectorHeight + mx::MxLayoutTokens::gap + knobHeight;
        area.removeFromTop (juce::jmax (0, (area.getHeight() - contentHeight) / 2));

        auto selectors = area.removeFromTop (selectorHeight);
        const auto comboWidth = (selectors.getWidth()
                                 - 3 * mx::MxLayoutTokens::gap
                                 - mx::MxLayoutTokens::chorusBypassToggleWidth) / 3;
        mode.setBounds (selectors.removeFromLeft (comboWidth));
        selectors.removeFromLeft (mx::MxLayoutTokens::gap);
        rateMode.setBounds (selectors.removeFromLeft (comboWidth));
        selectors.removeFromLeft (mx::MxLayoutTokens::gap);
        division.setBounds (selectors.removeFromLeft (comboWidth));
        selectors.removeFromLeft (mx::MxLayoutTokens::gap);
        bypass.setBounds (selectors.removeFromRight (
            mx::MxLayoutTokens::chorusBypassToggleWidth).withSizeKeepingCentre (
                mx::MxLayoutTokens::chorusBypassToggleWidth,
                mx::MxLayoutTokens::controlHeight));

        area.removeFromTop (mx::MxLayoutTokens::gap);
        auto knobRow = area.removeFromTop (knobHeight);
        const auto knobWidth = knobRow.getWidth() / 6;
        std::array<mx::MxLavaKnobControl*, 6> knobs {
            &rate, &depth, &delay, &width, &feedback, &mix
        };
        for (auto* knob : knobs)
            knob->setBounds (knobRow.removeFromLeft (knobWidth));
    }

private:
    void paintMotion (juce::Graphics& graphics, juce::Rectangle<float> bounds)
    {
        const auto& skin = display.getSkin();
        const auto plot = bounds.reduced (
            static_cast<float> (mx::MxLayoutTokens::curvePlotInsetX),
            static_cast<float> (mx::MxLayoutTokens::curvePlotInsetY));
        const auto phase = processor.phase();
        constexpr int sampleCount = mx::MxLayoutTokens::chorusWaveSampleCount;
        std::vector<float> primary;
        std::vector<float> secondary;
        primary.reserve (sampleCount + 1);
        secondary.reserve (sampleCount + 1);

        for (int sample = 0; sample <= sampleCount; ++sample)
        {
            const auto proportion = static_cast<float> (sample) / sampleCount;
            const auto mainAngle = 2.0f * juce::MathConstants<float>::pi
                                 * (proportion + phase);
            const auto secondaryAngle = 2.0f * juce::MathConstants<float>::pi
                                      * (proportion + phase
                                         + mx::MxLayoutTokens::chorusSecondaryWavePhase);
            primary.push_back (0.5f + std::sin (mainAngle)
                              * mx::MxLayoutTokens::chorusPrimaryWaveAmplitude);
            secondary.push_back (0.5f + std::sin (secondaryAngle)
                                 * mx::MxLayoutTokens::chorusSecondaryWaveAmplitude);
        }

        mx::drawLavaCurveDisplay (
            graphics, plot, secondary, skin, std::nullopt,
            mx::MxLayoutTokens::chorusSecondaryWaveOpacity);
        mx::drawLavaCurveDisplay (graphics, plot, primary, skin);
    }

    ChorusMasterProcessor& processor;
    mx::MxGlassDisplay display;
    mx::MxLavaKnobControl rate, depth, delay, width, feedback, mix;
    LabeledCombo mode, rateMode, division;
    mx::MxToggle bypass;
};

ChorusMasterEditor::ChorusMasterEditor (ChorusMasterProcessor& effect)
    : juce::AudioProcessorEditor (effect),
      processor (effect),
      controls (std::make_unique<ChorusMasterControls> (effect)),
      shell (std::make_unique<mx::MxPluginShell> (
          "Chorus Master", "MOD / ENSEMBLE", mx::MxSizeClass::M))
{
    shell->setSkin (mx::MxSkin::current());
    shell->setDisplay (&controls->motionDisplay());
    shell->setBody (*controls);
    shell->setDisplayHeightOverride (displayHeightFor (mx::MxSizeClass::M));
    shell->setPresetControlsVisible (true);
    shell->setABControlVisible (true);
    shell->onABToggled = [this] (bool toB) { swapABState (toB); };
    captureSnapshot (snapshotA);
    captureSnapshot (snapshotB);
    mx::MxSkinManager::getInstance().addChangeListener (this);
    std::vector<mx::MxFactoryPreset> presets;
    presets.push_back (mx::makeNativeFactoryPreset (processor, "Init"));
    presets.push_back (mx::makeNativeFactoryPreset (processor, "Subtle Width", {
        { "rate", "0.35 Hz" }, { "depth", "25%" }, { "delay", "12 ms" },
        { "width", "85%" }, { "feedback", "8%" }, { "mix", "25%" }
    }));
    presets.push_back (mx::makeNativeFactoryPreset (processor, "Ensemble", {
        { "rate", "1.2 Hz" }, { "depth", "45%" }, { "delay", "20 ms" },
        { "width", "95%" }, { "feedback", "10%" }, { "mix", "40%" },
        { "mode", "Ensemble" }
    }));
    presets.push_back (mx::makeNativeFactoryPreset (processor, "Vibrato", {
        { "rate", "5 Hz" }, { "depth", "75%" }, { "delay", "8 ms" },
        { "width", "35%" }, { "feedback", "0%" }, { "mix", "60%" },
        { "mode", "Vibrato" }
    }));
    presets.push_back (mx::makeNativeFactoryPreset (processor, "Slow Doubler", {
        { "rate", "0.25 Hz" }, { "depth", "20%" }, { "delay", "24 ms" },
        { "width", "100%" }, { "feedback", "5%" }, { "mix", "35%" }
    }));
    auto& state = processor.getParameters();
    presetManager = std::make_unique<mx::MxPresetManager> (
        processor, "Chorus Master", std::move (presets),
        state.state.getProperty ("presetName").toString().isEmpty()
            ? "Init" : state.state.getProperty ("presetName").toString(),
        [this] (const juce::String& name)
        {
            processor.getParameters().state.setProperty ("presetName", name, nullptr);
        });
    presetController = std::make_unique<mx::MxPresetController> (*shell, *presetManager);
    shell->onResetRequested = [this]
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
        controls->motionDisplay().repaint();
    };
    addAndMakeVisible (*shell);
    setResizable (false, false);
    const auto defaultSize = sizeForClass (mx::MxSizeClass::M);
    setSize (defaultSize.x, defaultSize.y);
    startTimerHz (30);
}

ChorusMasterEditor::~ChorusMasterEditor()
{
    stopTimer();
    mx::MxSkinManager::getInstance().removeChangeListener (this);
}

void ChorusMasterEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    const auto skin = mx::MxSkin::current();
    shell->setSkin (skin);
    controls->applySkin (skin);
    repaint();
}

void ChorusMasterEditor::captureSnapshot (std::array<float, 10>& target) const
{
    static constexpr std::array<const char*, 10> ids {
        "rate", "depth", "delay", "width", "feedback",
        "mix", "mode", "rate_mode", "division", "bypass"
    };
    auto& state = processor.getParameters();
    for (std::size_t i = 0; i < ids.size(); ++i)
        if (auto* param = state.getParameter (ids[i]))
            target[i] = param->getValue();
}

void ChorusMasterEditor::applySnapshot (const std::array<float, 10>& source)
{
    static constexpr std::array<const char*, 10> ids {
        "rate", "depth", "delay", "width", "feedback",
        "mix", "mode", "rate_mode", "division", "bypass"
    };
    auto& state = processor.getParameters();
    for (std::size_t i = 0; i < ids.size(); ++i)
        if (auto* param = state.getParameter (ids[i]))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (source[i]);
            param->endChangeGesture();
        }
    controls->motionDisplay().repaint();
}

void ChorusMasterEditor::swapABState (bool toB)
{
    if (toB == activeStateB)
        return;
    captureSnapshot (activeStateB ? snapshotB : snapshotA);
    activeStateB = toB;
    applySnapshot (activeStateB ? snapshotB : snapshotA);
}

void ChorusMasterEditor::resized()
{
    const auto newSizeClass = sizeClassForWidth (getWidth());
    if (shell->getSizeClass() != newSizeClass)
    {
        shell->setSizeClass (newSizeClass);
        shell->setDisplayHeightOverride (displayHeightFor (newSizeClass));
    }
    shell->setBounds (getLocalBounds());
}

void ChorusMasterEditor::timerCallback()
{
    controls->motionDisplay().repaint();
}
