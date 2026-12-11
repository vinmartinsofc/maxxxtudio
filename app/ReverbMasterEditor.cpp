#include "ReverbMasterEditor.h"

#include "ReverbMasterProcessor.h"
#include "MxComboBox.h"
#include "MxKnob.h"
#include "MxLayoutTokens.h"
#include "MxPluginShell.h"
#include "MxValueField.h"

#include <algorithm>
#include <memory>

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
        constexpr int labelGap = 4;
        const auto totalWidth = modeWidth + modeGap + knobWidth * 6 + knobGap * 5;
        const auto startX = (getWidth() - totalWidth) / 2;
        const auto modeHeight = modeLabelHeight + labelGap + modeControlHeight;
        const auto modeY = (getHeight() - modeHeight) / 2;
        modeLabel.setBounds (startX, modeY, modeWidth, modeLabelHeight);
        mode.setBounds (startX, modeY + modeLabelHeight + labelGap,
                        modeWidth, modeControlHeight);

        const auto knobHeight = std::max ({ predelay.getPreferredHeight(),
            decay.getPreferredHeight(), size.getPreferredHeight(),
            damping.getPreferredHeight(), width.getPreferredHeight(), mix.getPreferredHeight() });
        auto x = startX + modeWidth + modeGap;
        const auto knobY = (getHeight() - knobHeight) / 2;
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

class ReverbMasterEditor final : public juce::AudioProcessorEditor
{
public:
    explicit ReverbMasterEditor (ReverbMasterProcessor& processor)
        : juce::AudioProcessorEditor (processor),
          shell ({}, {}, mx::MxSizeClass::M),
          controls (processor.getParameters())
    {
        auto skin = mx::MxSkin::current();
        shell.setPresetControlsVisible (false);
        shell.setResetControlVisible (false);
        shell.setFooterVisible (false);
        shell.setBody (controls);
        shell.setSkin (skin);
        controls.setSkin (skin);
        addAndMakeVisible (shell);

        const auto size = mx::MxPluginShell::sizeForClass (mx::MxSizeClass::M);
        setSize (size.x, size.y);
        setResizable (false, false);
    }

    void resized() override
    {
        shell.setBounds (getLocalBounds());
    }

private:
    mx::MxPluginShell shell;
    ReverbMasterControls controls;
};
}

juce::AudioProcessorEditor* createReverbMasterEditor (ReverbMasterProcessor& processor)
{
    return new ReverbMasterEditor (processor);
}
