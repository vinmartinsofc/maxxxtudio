#include "ReverbMasterEditor.h"

#include "ReverbMasterProcessor.h"
#include "MxComboBox.h"
#include "MxKnob.h"
#include "MxLayoutTokens.h"
#include "MxLevelMeters.h"
#include "MxPluginShell.h"
#include "MxPresetController.h"
#include "MxPresetManager.h"
#include "MxReverbDecay.h"
#include "MxSkinManager.h"
#include "MxValueField.h"

#include <algorithm>
#include <array>
#include <memory>
#include <utility>

namespace
{
class ReverbMasterControls final : public juce::Component
{
public:
    explicit ReverbMasterControls (juce::AudioProcessorValueTreeState& parameters)
        : mode ("mode"),
          predelay (parameters, "predelay_ms", "PRE DELAY",
                    mx::KnobSize::S, mx::ValueFormat::milliseconds),
          decay (parameters, "decay_s", "DECAY",
                 mx::KnobSize::S, mx::ValueFormat::number),
          size (parameters, "size", "SIZE",
                mx::KnobSize::S, mx::ValueFormat::percent),
          damping (parameters, "damping", "DAMPING",
                   mx::KnobSize::S, mx::ValueFormat::percent),
          width (parameters, "width", "WIDTH",
                 mx::KnobSize::S, mx::ValueFormat::percent),
          mix (parameters, "mix", "MIX",
               mx::KnobSize::S, mx::ValueFormat::percent)
    {
        mode.addItemList ({ "Room", "Plate", "Hall" }, 1);
        mode.attachTo (parameters, "mode");
        modeLabel.setText ("TYPE", juce::dontSendNotification);
        modeLabel.setTextRole (mx::MxValueField::TextRole::Secondary);
        modeLabel.setJustificationType (juce::Justification::centred);
        modeLabel.setTransparentBackground (true);
        decay.setValueTextOverride ([this]
        {
            return juce::String (decay.getSlider().getValue(), 1) + " s";
        });

        addAndMakeVisible (modeLabel);
        addAndMakeVisible (mode);
        for (auto* knob : { &predelay, &decay, &size, &damping, &width, &mix })
            addAndMakeVisible (*knob);
    }

    void setSkin (mx::MxSkin skin)
    {
        modeLabel.setSkin (skin);
        mode.setSkin (skin);
        for (auto* knob : { &predelay, &decay, &size, &damping, &width, &mix })
            knob->setSkin (skin);
    }

    void resized() override
    {
        constexpr int modeWidth = 112;
        constexpr int modeGap = 8;
        constexpr int knobWidth = 72;
        constexpr int knobGap = 6;
        constexpr int modeLabelHeight = 18;
        constexpr int modeControlHeight = 30;
#if ! MAXXXTUDIO_REVERB_STAGE3_UI
        constexpr int labelGap = 4;
#endif
        const auto totalWidth = modeWidth + modeGap + knobWidth * 6 + knobGap * 5;
        const auto startX = (getWidth() - totalWidth) / 2;
        const auto knobHeight = std::max ({ predelay.getPreferredHeight(),
            decay.getPreferredHeight(), size.getPreferredHeight(),
            damping.getPreferredHeight(), width.getPreferredHeight(), mix.getPreferredHeight() });
        const auto knobY = (getHeight() - knobHeight) / 2;
#if MAXXXTUDIO_REVERB_STAGE3_UI
        modeLabel.setBounds (startX, knobY, modeWidth, modeLabelHeight);
        mode.setBounds (startX, knobY + (knobHeight - modeControlHeight) / 2,
                        modeWidth, modeControlHeight);
#else
        const auto modeHeight = modeLabelHeight + labelGap + modeControlHeight;
        const auto modeY = (getHeight() - modeHeight) / 2;
        modeLabel.setBounds (startX, modeY, modeWidth, modeLabelHeight);
        mode.setBounds (startX, modeY + modeLabelHeight + labelGap,
                        modeWidth, modeControlHeight);
#endif
        auto x = startX + modeWidth + modeGap;
        for (auto* knob : { &predelay, &decay, &size, &damping, &width, &mix })
        {
            knob->setBounds (x, knobY, knobWidth, knobHeight);
            x += knobWidth + knobGap;
        }
    }

private:
    mx::MxValueField modeLabel;
    mx::MxComboBox mode;
    mx::MxKnob predelay, decay, size, damping, width, mix;
};

class ReverbStage3Display final : public juce::Component
{
public:
    explicit ReverbStage3Display (ReverbMasterProcessor& processor)
        : reverb (processor)
    {
        setName ("reverb_stage3_display");
        addAndMakeVisible (decayGraph);
        addAndMakeVisible (levelMeters);
    }

    void setSkin (mx::MxSkin skin)
    {
        decayGraph.setSkin (skin);
        levelMeters.setSkin (std::move (skin));
    }

    void refresh()
    {
        auto& parameters = reverb.getParameters();
        decayGraph.setParameters (
            parameters.getRawParameterValue ("predelay_ms")->load (std::memory_order_relaxed),
            parameters.getRawParameterValue ("decay_s")->load (std::memory_order_relaxed),
            parameters.getRawParameterValue ("size")->load (std::memory_order_relaxed),
            parameters.getRawParameterValue ("damping")->load (std::memory_order_relaxed));
        levelMeters.setLevels (
            std::max (reverb.getInputPeak (0), reverb.getInputPeak (1)),
            std::max (reverb.getWetPeak (0), reverb.getWetPeak (1)));
    }

    void resized() override
    {
        auto bounds = getLocalBounds();
        constexpr int meterWidth = 108;
        constexpr int gap = 12;
        levelMeters.setBounds (bounds.removeFromRight (meterWidth));
        bounds.removeFromRight (gap);
        decayGraph.setBounds (bounds);
    }

private:
    ReverbMasterProcessor& reverb;
    mx::MxReverbDecay decayGraph;
    mx::MxLevelMeters levelMeters;
};

class ReverbMasterEditor final : public juce::AudioProcessorEditor,
                                 private juce::ChangeListener
#if MAXXXTUDIO_REVERB_STAGE3_UI
                                , private juce::Timer
#endif
{
public:
    explicit ReverbMasterEditor (ReverbMasterProcessor& processor)
        : juce::AudioProcessorEditor (processor),
          state (processor.getParameters()),
          shell ("Reverb Master", "SPACE / DECAY & DAMPING", mx::MxSizeClass::M),
#if MAXXXTUDIO_REVERB_STAGE3_UI
          display (processor),
#endif
          controls (processor.getParameters())
    {
        auto skin = mx::MxSkin::current();
        shell.setPresetControlsVisible (true);
        shell.setResetControlVisible (false);
        shell.setABControlVisible (true);
        shell.onABToggled = [this] (bool toB) { swapABState (toB); };
        captureSnapshot (snapshotA);
        captureSnapshot (snapshotB);
        shell.setFooterVisible (false);
#if MAXXXTUDIO_REVERB_STAGE3_UI
        shell.setDisplayHeightOverride (130);
        shell.setDisplay (&display);
#endif
        shell.setBody (controls);
        shell.setSkin (skin);
        controls.setSkin (skin);
#if MAXXXTUDIO_REVERB_STAGE3_UI
        display.setSkin (skin);
        startTimerHz (30);
#endif
        addAndMakeVisible (shell);
        mx::MxSkinManager::getInstance().addChangeListener (this);

        auto makePreset = [&processor] (
            const juce::String& name,
            std::initializer_list<std::pair<juce::String, float>> changes)
        {
            std::vector<mx::MxPresetValue> values;
            static constexpr std::array<const char*, 7> parameterIds {
                "mode", "predelay_ms", "decay_s", "size",
                "damping", "width", "mix"
            };
            for (const auto* id : parameterIds)
                if (auto* parameter = processor.getParameters().getParameter (id))
                    values.push_back ({ id, parameter->getValue() });
            for (const auto& change : changes)
            {
                for (auto& value : values)
                    if (value.parameterId == change.first)
                        if (auto* parameter = processor.getParameters().getParameter (change.first))
                            value.normalizedValue =
                                parameter->convertTo0to1 (change.second);
            }
            return mx::MxFactoryPreset { name, std::move (values) };
        };
        std::vector<mx::MxFactoryPreset> presets;
        presets.push_back (makePreset ("Init", {}));
        presets.push_back (makePreset ("Small Room", {
            {"mode", 0.0f}, {"predelay_ms", 10.0f}, {"decay_s", 0.8f},
            {"size", 35.0f}, {"damping", 55.0f}, {"width", 80.0f}, {"mix", 25.0f} }));
        presets.push_back (makePreset ("Bright Plate", {
            {"mode", 1.0f}, {"predelay_ms", 4.0f}, {"decay_s", 1.8f},
            {"size", 45.0f}, {"damping", 20.0f}, {"width", 95.0f}, {"mix", 28.0f} }));
        presets.push_back (makePreset ("Large Hall", {
            {"mode", 2.0f}, {"predelay_ms", 35.0f}, {"decay_s", 5.5f},
            {"size", 75.0f}, {"damping", 35.0f}, {"width", 100.0f}, {"mix", 30.0f} }));
        presets.push_back (makePreset ("Vocal Plate", {
            {"mode", 1.0f}, {"predelay_ms", 20.0f}, {"decay_s", 1.6f},
            {"size", 50.0f}, {"damping", 45.0f}, {"width", 90.0f}, {"mix", 22.0f} }));
        presets.push_back (makePreset ("Ambience", {
            {"mode", 0.0f}, {"predelay_ms", 5.0f}, {"decay_s", 1.2f},
            {"size", 20.0f}, {"damping", 65.0f}, {"width", 75.0f}, {"mix", 18.0f} }));
        presets.push_back (makePreset ("Tight Drum Room", {
            {"mode", 0.0f}, {"predelay_ms", 8.0f}, {"decay_s", 0.65f},
            {"size", 32.0f}, {"damping", 42.0f}, {"width", 85.0f}, {"mix", 22.0f} }));
        presets.push_back (makePreset ("Snare Plate", {
            {"mode", 1.0f}, {"predelay_ms", 14.0f}, {"decay_s", 1.35f},
            {"size", 52.0f}, {"damping", 25.0f}, {"width", 95.0f}, {"mix", 30.0f} }));
        presets.push_back (makePreset ("Dark Vintage Plate", {
            {"mode", 1.0f}, {"predelay_ms", 28.0f}, {"decay_s", 2.4f},
            {"size", 62.0f}, {"damping", 72.0f}, {"width", 88.0f}, {"mix", 26.0f} }));
        presets.push_back (makePreset ("Warm Chamber", {
            {"mode", 0.0f}, {"predelay_ms", 18.0f}, {"decay_s", 1.9f},
            {"size", 58.0f}, {"damping", 52.0f}, {"width", 90.0f}, {"mix", 24.0f} }));
        presets.push_back (makePreset ("Concert Hall", {
            {"mode", 2.0f}, {"predelay_ms", 42.0f}, {"decay_s", 3.4f},
            {"size", 82.0f}, {"damping", 40.0f}, {"width", 100.0f}, {"mix", 28.0f} }));
        presets.push_back (makePreset ("Cathedral Tail", {
            {"mode", 2.0f}, {"predelay_ms", 55.0f}, {"decay_s", 9.5f},
            {"size", 96.0f}, {"damping", 48.0f}, {"width", 100.0f}, {"mix", 34.0f} }));
        presets.push_back (makePreset ("Guitar Spring", {
            {"mode", 1.0f}, {"predelay_ms", 2.0f}, {"decay_s", 1.45f},
            {"size", 38.0f}, {"damping", 32.0f}, {"width", 65.0f}, {"mix", 26.0f} }));
        presets.push_back (makePreset ("Lush Synth Pad", {
            {"mode", 2.0f}, {"predelay_ms", 48.0f}, {"decay_s", 7.2f},
            {"size", 90.0f}, {"damping", 22.0f}, {"width", 100.0f}, {"mix", 38.0f} }));
        presets.push_back (makePreset ("Slap Tightener", {
            {"mode", 0.0f}, {"predelay_ms", 60.0f}, {"decay_s", 0.45f},
            {"size", 24.0f}, {"damping", 60.0f}, {"width", 70.0f}, {"mix", 18.0f} }));
        presets.push_back (makePreset ("Infinite Wash", {
            {"mode", 2.0f}, {"predelay_ms", 30.0f}, {"decay_s", 14.0f},
            {"size", 95.0f}, {"damping", 30.0f}, {"width", 100.0f}, {"mix", 100.0f} }));
        presetManager = std::make_unique<mx::MxPresetManager> (
            processor, "Reverb Master", std::move (presets),
            processor.getPresetName().isEmpty() ? "Init" : processor.getPresetName(),
            [&processor] (const juce::String& name) { processor.setPresetName (name); });
        presetController = std::make_unique<mx::MxPresetController> (shell, *presetManager);
        presetController->onPresetLoaded = [this]
        {
            controls.repaint();
#if MAXXXTUDIO_REVERB_STAGE3_UI
            display.refresh();
#endif
        };

        const auto size = mx::MxPluginShell::sizeForClass (mx::MxSizeClass::M);
        setSize (size.x, size.y - 40);
        setResizable (false, false);
    }

    ~ReverbMasterEditor() override
    {
#if MAXXXTUDIO_REVERB_STAGE3_UI
        stopTimer();
#endif
        mx::MxSkinManager::getInstance().removeChangeListener (this);
    }

    void resized() override
    {
        shell.setBounds (getLocalBounds());
    }

private:
    static constexpr std::array<const char*, 7> trackedParameterIds {
        "mode", "predelay_ms", "decay_s", "size", "damping", "width", "mix"
    };

    void captureSnapshot (std::array<float, 7>& target) const
    {
        for (std::size_t i = 0; i < trackedParameterIds.size(); ++i)
            if (auto* param = state.getParameter (trackedParameterIds[i]))
                target[i] = param->getValue();
    }

    void applySnapshot (const std::array<float, 7>& source)
    {
        for (std::size_t i = 0; i < trackedParameterIds.size(); ++i)
            if (auto* param = state.getParameter (trackedParameterIds[i]))
            {
                param->beginChangeGesture();
                param->setValueNotifyingHost (source[i]);
                param->endChangeGesture();
            }
        controls.repaint();
#if MAXXXTUDIO_REVERB_STAGE3_UI
        display.refresh();
#endif
    }

    void swapABState (bool toB)
    {
        if (toB == activeStateB)
            return;
        captureSnapshot (activeStateB ? snapshotB : snapshotA);
        activeStateB = toB;
        applySnapshot (activeStateB ? snapshotB : snapshotA);
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        const auto skin = mx::MxSkin::current();
        shell.setSkin (skin);
        controls.setSkin (skin);
#if MAXXXTUDIO_REVERB_STAGE3_UI
        display.setSkin (skin);
#endif
        repaint();
    }

#if MAXXXTUDIO_REVERB_STAGE3_UI
    void timerCallback() override
    {
        display.refresh();
    }
#endif

    juce::AudioProcessorValueTreeState& state;
    mx::MxPluginShell shell;
#if MAXXXTUDIO_REVERB_STAGE3_UI
    ReverbStage3Display display;
#endif
    ReverbMasterControls controls;
    std::unique_ptr<mx::MxPresetManager> presetManager;
    std::unique_ptr<mx::MxPresetController> presetController;
    std::array<float, 7> snapshotA {}, snapshotB {};
    bool activeStateB = false;
};
}

juce::AudioProcessorEditor* createReverbMasterEditor (ReverbMasterProcessor& processor)
{
    return new ReverbMasterEditor (processor);
}
