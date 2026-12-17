#include "ChainMasterEditor.h"
#include "NativeEffectProcessors.h"

#include "MxComboBox.h"
#include "MxGlassDisplay.h"
#include "MxLavaKnobControl.h"
#include "MxLayoutTokens.h"
#include "MxPluginShell.h"
#include "MxABStateHelper.h"
#include "MxSkinManager.h"
#include "MxPresetController.h"
#include "MxPresetManager.h"
#include "MxSkin.h"
#include "MxToggle.h"
#include "MxValueField.h"
#include "StereoLevelMeter.h"
#include "Fonts.h"
#include "NativePluginPresets.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <numeric>
#include <vector>

namespace
{
class ChainDisplayPanel final : public juce::Component
{
public:
    ChainDisplayPanel (mx::MxGlassDisplay& envelopeDisplay,
                       std::array<StereoLevelMeter*,
                                  mx::MxLayoutTokens::chainMeterColumns> meterBars)
        : display (envelopeDisplay), meters (meterBars)
    {
        addAndMakeVisible (display);
        const std::array<const char*, mx::MxLayoutTokens::chainMeterColumns> labels {{
            "IN", "OUT", "SC"
        }};
        const auto skin = mx::MxSkin::current();
        for (std::size_t index = 0; index < meters.size(); ++index)
        {
            auto* meter = meters[index];
            addAndMakeVisible (*meter);
            channelLabels[index].setSkin (skin);
            channelLabels[index].setTransparentBackground (true);
            channelLabels[index].setTextRole (mx::MxValueField::TextRole::Secondary);
            channelLabels[index].setFont (Fonts::label (10.0f));
            channelLabels[index].setJustificationType (juce::Justification::centred);
            channelLabels[index].setColour (juce::Label::textColourId, skin.meterScale);
            channelLabels[index].setText (labels[index], juce::dontSendNotification);
            addAndMakeVisible (channelLabels[index]);
        }
    }

    void resized() override
    {
        auto bounds = getLocalBounds();
        const std::array<int, mx::MxLayoutTokens::chainMeterColumns> meterWidths {{
            42 + 2 + mx::MxLayoutTokens::meterWidth,
            24,
            24
        }};
        const auto meterGroupWidth =
            std::accumulate (meterWidths.begin(), meterWidths.end(), 0)
            + mx::MxLayoutTokens::chainMeterColumnGap
                * (mx::MxLayoutTokens::chainMeterColumns - 1);
        auto meterGroup = bounds.removeFromRight (meterGroupWidth);
        bounds.removeFromRight (mx::MxLayoutTokens::gap);
        display.setBounds (bounds);

        for (std::size_t index = 0; index < meters.size(); ++index)
        {
            auto column = meterGroup.removeFromLeft (meterWidths[index]);
            auto meterArea = column;
            const auto labelHeight = 14;
            auto labelRow = meterArea.removeFromTop (labelHeight);
            const auto meterCentre = index == 0
                ? static_cast<float> (column.getRight()) - 4.5f
                : static_cast<float> (column.getCentreX());
            constexpr int labelWidth = 24;
            channelLabels[index].setBounds (
                juce::roundToInt (meterCentre - labelWidth * 0.5f),
                labelRow.getY(), labelWidth, labelRow.getHeight());
            meters[index]->setBounds (meterArea);
            if (index + 1 < meters.size())
                meterGroup.removeFromLeft (mx::MxLayoutTokens::chainMeterColumnGap);
        }
    }

private:
    mx::MxGlassDisplay& display;
    std::array<StereoLevelMeter*, mx::MxLayoutTokens::chainMeterColumns> meters;
    std::array<mx::MxValueField, mx::MxLayoutTokens::chainMeterColumns> channelLabels;
};

class ChainControlPanel final : public juce::Component
{
public:
    explicit ChainControlPanel (ChainMasterProcessor& processor)
        : processor (processor),
          attack (processor.parameters, "attack", "ATTACK", mx::MxPluginKnobSize::Main,
                  mx::MxValuePill::Unit::milliseconds, 0.5, 150.0),
          sustain (processor.parameters, "sustain", "SUSTAIN", mx::MxPluginKnobSize::Main,
                   mx::MxValuePill::Unit::percent, 0.0, 100.0),
          decay (processor.parameters, "decay", "DECAY", mx::MxPluginKnobSize::Main,
                 mx::MxValuePill::Unit::milliseconds, 5.0, 800.0),
          release (processor.parameters, "release", "RELEASE", mx::MxPluginKnobSize::Main,
                   mx::MxValuePill::Unit::milliseconds, 5.0, 1000.0),
          mix (processor.parameters, "mix", "MIX", mx::MxPluginKnobSize::Main,
               mx::MxValuePill::Unit::percent, 0.0, 100.0),
          lowFreq (processor.parameters, "low_freq", "LOW HZ", mx::MxPluginKnobSize::Main,
                   mx::MxValuePill::Unit::hertz, 20.0, 20000.0),
          highFreq (processor.parameters, "high_freq", "HIGH HZ", mx::MxPluginKnobSize::Main,
                    mx::MxValuePill::Unit::hertz, 20.0, 20000.0),
          sidechainBox ("sidechain_source"),
          bandToggle (processor.parameters, "band_enabled", "FREQ BAND"),
          bypass (processor.parameters, "bypass", "BYPASS"),
          sidechainLabel ("SIDECHAIN TRIGGER"),
          displayAndMeters (display, { &inputMeter, &outputMeter, &sidechainMeter })
    {
        setName ("chain_master_controls");
        const auto skin = mx::MxSkin::current();
        for (auto* knob : { &attack, &sustain, &decay, &release, &mix, &lowFreq, &highFreq })
        {
            knob->setSkin (skin);
            addAndMakeVisible (*knob);
        }

        display.setSkin (skin);
        display.setContentPainter ([this] (juce::Graphics& g, juce::Rectangle<float> area)
        {
            paintEnvelopeDisplay (g, area);
        });

        sidechainBox.setSkin (skin);
        sidechainBox.getComboBox().setTooltip ("Escolha qual canal aciona o ducking do Chain Master");
        sidechainBox.getComboBox().onChange = [this]
        {
            if (updatingSidechainCombo)
                return;
            const int selectedId = sidechainBox.getSelectedId();
            const int sourceTrackId = selectedId <= 1 ? 0 : selectedId - 1;
            if (this->processor.onSidechainSourceSelected)
                this->processor.onSidechainSourceSelected (sourceTrackId);
            else
                this->processor.setSidechainSourceTrackId (sourceTrackId);
        };
        addAndMakeVisible (sidechainBox);

        sidechainLabel.setSkin (skin);
        sidechainLabel.setTransparentBackground (true);
        sidechainLabel.setTextRole (mx::MxValueField::TextRole::Secondary);
        sidechainLabel.setFont (Fonts::label (mx::MxLayoutTokens::labelFontSize));
        sidechainLabel.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (sidechainLabel);

        bandToggle.setSkin (skin);
        bypass.setSkin (skin);
        addAndMakeVisible (bandToggle);
        addAndMakeVisible (bypass);

        inputMeter.setName ("input_level_meter");
        outputMeter.setName ("output_level_meter");
        sidechainMeter.setName ("sidechain_level_meter");
        for (auto* meter : { &inputMeter, &outputMeter, &sidechainMeter })
        {
            meter->setChannelCount (1);
            meter->setChannelLabel (0, {});
        }
        refreshSidechainSources();
    }

    void refreshSkin()
    {
        const auto skin = mx::MxSkin::current();
        for (auto* knob : { &attack, &sustain, &decay, &release, &mix, &lowFreq, &highFreq })
            knob->setSkin (skin);
        display.setSkin (skin);
        sidechainBox.setSkin (skin);
        sidechainLabel.setSkin (skin);
        bandToggle.setSkin (skin);
        bypass.setSkin (skin);
    }

    void refreshSidechainSources()
    {
        std::vector<std::pair<int, juce::String>> sources;
        if (processor.sidechainSourcesProvider)
            sources = processor.sidechainSourcesProvider();
        else
            sources.push_back ({ 0, "None (Tempo Sync)" });

        const int activeSource = processor.getSidechainSourceTrackId();
        const int targetItemId = activeSource <= 0 ? 1 : (activeSource + 1);

        auto& box = sidechainBox.getComboBox();
        bool changed = box.getNumItems() != static_cast<int> (sources.size());
        if (! changed)
        {
            for (int i = 0; i < static_cast<int> (sources.size()); ++i)
            {
                const int itemId = sources[static_cast<std::size_t> (i)].first <= 0
                    ? 1 : (sources[static_cast<std::size_t> (i)].first + 1);
                if (box.getItemId (i) != itemId
                    || box.getItemText (i) != sources[static_cast<std::size_t> (i)].second)
                {
                    changed = true;
                    break;
                }
            }
        }

        updatingSidechainCombo = true;
        if (changed)
        {
            box.clear (juce::dontSendNotification);
            for (const auto& [trackId, name] : sources)
                box.addItem (name, trackId <= 0 ? 1 : (trackId + 1));
        }
        if (box.indexOfItemId (targetItemId) >= 0)
            box.setSelectedId (targetItemId, juce::dontSendNotification);
        else if (box.getNumItems() > 0)
            box.setSelectedId (1, juce::dontSendNotification);
        updatingSidechainCombo = false;
    }

    void updateBandControlsState()
    {
        const bool bandEnabled =
            processor.parameters.getRawParameterValue ("band_enabled")->load (std::memory_order_relaxed) >= 0.5f;
        lowFreq.setEnabled (bandEnabled);
        highFreq.setEnabled (bandEnabled);
        lowFreq.setAlpha (bandEnabled ? 1.0f : 0.45f);
        highFreq.setAlpha (bandEnabled ? 1.0f : 0.45f);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (mx::MxLayoutTokens::outerMargin);
        const int selectorHeight = mx::MxLayoutTokens::controlLabelHeight
                                 + mx::MxLayoutTokens::gap / 2
                                 + mx::MxLayoutTokens::controlHeight;
        const int contentHeight = attack.getPreferredHeight()
                                + mx::MxLayoutTokens::gap * 2
                                + selectorHeight;
        area.removeFromTop (juce::jmax (0, (area.getHeight() - contentHeight) / 2));

        auto knobRow = area.removeFromTop (attack.getPreferredHeight());
        const int colW = knobRow.getWidth() / 7;
        mx::MxLavaKnobControl* knobs[] {
            &attack, &sustain, &decay, &release, &mix, &lowFreq, &highFreq
        };
        for (int index = 0; index < 7; ++index)
            knobs[index]->setBounds (knobRow.removeFromLeft (colW));

        area.removeFromTop (mx::MxLayoutTokens::gap * 2);
        auto bottomRow = area.removeFromTop (selectorHeight);
        auto bypassArea = bottomRow.removeFromRight (mx::MxLayoutTokens::chainBypassToggleWidth);
        bypass.setBounds (bypassArea.removeFromBottom (mx::MxLayoutTokens::controlHeight));
        bottomRow.removeFromRight (mx::MxLayoutTokens::gap);

        auto bandArea = bottomRow.removeFromRight (112);
        bandToggle.setBounds (bandArea.removeFromBottom (mx::MxLayoutTokens::controlHeight));
        bottomRow.removeFromRight (mx::MxLayoutTokens::gap * 2);

        sidechainLabel.setBounds (bottomRow.removeFromTop (mx::MxLayoutTokens::controlLabelHeight));
        bottomRow.removeFromTop (mx::MxLayoutTokens::gap / 2);
        sidechainBox.setBounds (bottomRow.removeFromTop (mx::MxLayoutTokens::controlHeight));
    }

    mx::MxGlassDisplay& shapeDisplay() noexcept { return display; }
    ChainDisplayPanel& displayAndMetersPanel() noexcept { return displayAndMeters; }
    void setLevels (float input, float output, float sidechain)
    {
        inputMeter.setLevels (input, 0.0f);
        outputMeter.setLevels (output, 0.0f);
        sidechainMeter.setLevels (sidechain, 0.0f);
    }

private:
    void paintEnvelopeDisplay (juce::Graphics& g, juce::Rectangle<float> area)
    {
        const auto plot = area.reduced (
            static_cast<float> (mx::MxLayoutTokens::curvePlotInsetX),
            static_cast<float> (mx::MxLayoutTokens::curvePlotInsetY));
        const auto skin = mx::MxSkin::current();
        if (plot.getWidth() < 8.0f || plot.getHeight() < 8.0f)
            return;

        g.setColour (skin.labelText.withAlpha (0.08f));
        for (int i = 1; i < 4; ++i)
        {
            const float x = plot.getX() + plot.getWidth() * static_cast<float> (i) * 0.25f;
            const float y = plot.getY() + plot.getHeight() * static_cast<float> (i) * 0.25f;
            g.drawVerticalLine (juce::roundToInt (x), plot.getY(), plot.getBottom());
            g.drawHorizontalLine (juce::roundToInt (y), plot.getX(), plot.getRight());
        }

        const bool bandEnabled =
            processor.parameters.getRawParameterValue ("band_enabled")->load (std::memory_order_relaxed) >= 0.5f;
        const float lowHz = processor.parameters.getRawParameterValue ("low_freq")->load (std::memory_order_relaxed);
        const float highHz = processor.parameters.getRawParameterValue ("high_freq")->load (std::memory_order_relaxed);

        // Shaded frequency band strip at bottom when Band Split is enabled
        if (bandEnabled)
        {
            const auto normFreq = [] (float hz)
            {
                return std::clamp (std::log10 (std::max (hz, 20.0f) / 20.0f) / 3.0f, 0.0f, 1.0f);
            };
            const float x0 = plot.getX() + normFreq (lowHz) * plot.getWidth();
            const float x1 = plot.getX() + normFreq (std::max (lowHz * 1.05f, highHz)) * plot.getWidth();
            const auto bandStrip = juce::Rectangle<float> (
                x0, plot.getBottom() - 6.0f, std::max (2.0f, x1 - x0), 4.0f);
            g.setColour (skin.accent.withAlpha (0.55f));
            g.fillRoundedRectangle (bandStrip, 2.0f);
        }

        juce::Path curve;
        juce::Path fill;
        constexpr int points = mx::MxLayoutTokens::chainCurveSampleCount;
        for (int i = 0; i < points; ++i)
        {
            const float t = static_cast<float> (i) / static_cast<float> (points - 1);
            const float val = processor.envelopeValueAt (t);
            const float px = plot.getX() + t * plot.getWidth();
            const float py = plot.getBottom() - val * plot.getHeight();
            if (i == 0)
            {
                curve.startNewSubPath (px, py);
                fill.startNewSubPath (px, plot.getY());
                fill.lineTo (px, py);
            }
            else
            {
                curve.lineTo (px, py);
                fill.lineTo (px, py);
            }
        }
        fill.lineTo (plot.getRight(), plot.getY());
        fill.closeSubPath();

        g.setColour (skin.accent.withAlpha (0.14f));
        g.fillPath (fill);
        g.setColour (skin.accent);
        g.strokePath (curve, juce::PathStrokeType (2.0f));

        // Active trigger progress cursor & gain-reduction badge
        const float activePhase = processor.phase();
        if (activePhase > 0.0f)
        {
            const float cursorX = plot.getX() + activePhase * plot.getWidth();
            g.setColour (skin.accent.brighter (0.4f).withAlpha (0.85f));
            g.drawVerticalLine (juce::roundToInt (cursorX), plot.getY(), plot.getBottom());
        }

        const auto formatHz = [] (float hz)
        {
            return hz >= 1000.0f ? juce::String (hz / 1000.0f, 1) + " kHz"
                                 : juce::String (juce::roundToInt (hz)) + " Hz";
        };
        const juce::String badge = bandEnabled
            ? "BAND  " + formatHz (lowHz) + " - " + formatHz (std::max (lowHz * 1.05f, highHz))
            : "FULL SPECTRUM";
        g.setFont (Fonts::label (10.0f));
        g.setColour (bandEnabled ? skin.accent : skin.textSecondary);
        g.drawText (badge, plot.toNearestInt().withHeight (14), juce::Justification::topLeft, false);

        const float gr = processor.currentGainReduction();
        if (gr > 0.001f)
        {
            const float grDb = juce::Decibels::gainToDecibels (std::max (1.0f - gr, 0.01f));
            g.setColour (skin.accent);
            g.drawText ("GR " + juce::String (grDb, 1) + " dB",
                        plot.toNearestInt().withHeight (14), juce::Justification::topRight, false);
        }
    }

    ChainMasterProcessor& processor;
    mx::MxLavaKnobControl attack, sustain, decay, release, mix, lowFreq, highFreq;
    mx::MxComboBox sidechainBox;
    mx::MxToggle bandToggle, bypass;
    mx::MxValueField sidechainLabel;
    StereoLevelMeter inputMeter { StereoLevelMeter::Density::Scope, true };
    StereoLevelMeter outputMeter { StereoLevelMeter::Density::Compact };
    StereoLevelMeter sidechainMeter { StereoLevelMeter::Density::Compact };
    mx::MxGlassDisplay display;
    ChainDisplayPanel displayAndMeters;
    bool updatingSidechainCombo = false;
};

mx::MxSizeClass sizeClassForWidth (int width)
{
    if (width < mx::MxLayoutTokens::chainSizeMWidth)
        return mx::MxSizeClass::S;
    if (width < mx::MxLayoutTokens::chainSizeLWidth)
        return mx::MxSizeClass::M;
    return mx::MxSizeClass::L;
}

int displayHeightForSizeClass (mx::MxSizeClass sizeClass)
{
    switch (sizeClass)
    {
        case mx::MxSizeClass::S: return mx::MxLayoutTokens::chainDisplayHeightS;
        case mx::MxSizeClass::M: return mx::MxLayoutTokens::chainDisplayHeightM;
        case mx::MxSizeClass::L: return mx::MxLayoutTokens::chainDisplayHeightL;
    }
    return mx::MxLayoutTokens::chainDisplayHeightM;
}

class ChainMasterEditor final : public juce::AudioProcessorEditor,
                                private juce::Timer,
                                private juce::ChangeListener
{
public:
    explicit ChainMasterEditor (ChainMasterProcessor& processor)
        : juce::AudioProcessorEditor (processor), chainProcessor (processor),
          controls (processor)
    {
        shell.setSizeClass (mx::MxSizeClass::M);
        shell.setDisplay (&controls.displayAndMetersPanel());
        shell.setBody (controls);
        shell.setSkin (mx::MxSkin::current());
        shell.setPresetControlsVisible (true);
        shell.setABControlVisible (true);
        abState.initialise (chainProcessor);
        shell.onABToggled = [this] (bool toB)
        {
            abState.swapTo (chainProcessor, toB);
            controls.refreshSidechainSources();
            controls.shapeDisplay().repaint();
        };
        mx::MxSkinManager::getInstance().addChangeListener (this);
        shell.setDisplayHeightOverride (displayHeightForSizeClass (mx::MxSizeClass::M));

        std::vector<mx::MxFactoryPreset> presets;
        presets.push_back (mx::makeNativeFactoryPreset (chainProcessor, "Init"));
        presets.push_back (mx::makeNativeFactoryPreset (chainProcessor, "Tight Kick Duck", {
            { "attack", "1.5 ms" }, { "sustain", "0%" }, { "decay", "110 ms" },
            { "release", "120 ms" }, { "mix", "100%" }, { "band_enabled", "Off" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (chainProcessor, "Deep Bass Pump", {
            { "attack", "4.0 ms" }, { "sustain", "15%" }, { "decay", "220 ms" },
            { "release", "240 ms" }, { "mix", "90%" }, { "band_enabled", "Off" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (chainProcessor, "Sub Only (<180 Hz)", {
            { "attack", "1.5 ms" }, { "sustain", "0%" }, { "decay", "130 ms" },
            { "release", "130 ms" }, { "mix", "100%" }, { "band_enabled", "On" },
            { "low_freq", "20 Hz" }, { "high_freq", "180 Hz" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (chainProcessor, "Mid Pocket (350-4k)", {
            { "attack", "6.0 ms" }, { "sustain", "35%" }, { "decay", "180 ms" },
            { "release", "200 ms" }, { "mix", "85%" }, { "band_enabled", "On" },
            { "low_freq", "350 Hz" }, { "high_freq", "4000 Hz" }
        }));

        presetManager = std::make_unique<mx::MxPresetManager> (
            chainProcessor, "Chain Master", std::move (presets),
            chainProcessor.parameters.state.getProperty ("presetName").toString().isEmpty()
                ? "Init" : chainProcessor.parameters.state.getProperty ("presetName").toString(),
            [this] (const juce::String& name)
            {
                chainProcessor.parameters.state.setProperty ("presetName", name, nullptr);
            });
        presetController = std::make_unique<mx::MxPresetController> (shell, *presetManager);
        presetController->onPresetLoaded = [this]
        {
            controls.updateBandControlsState();
            controls.shapeDisplay().repaint();
        };
        shell.onResetRequested = [this]
        {
            juce::String error;
            if (! presetManager->loadPreset (0, error))
                return;
            if (presetController->onPresetLoaded)
                presetController->onPresetLoaded();
            presetController->refresh();
        };
        addAndMakeVisible (shell);
        setResizable (false, false);
        setSize (mx::MxLayoutTokens::chainSizeMWidth, mx::MxLayoutTokens::chainSizeMHeight);
        startTimerHz (30);
    }

    ~ChainMasterEditor() override
    {
        stopTimer();
        mx::MxSkinManager::getInstance().removeChangeListener (this);
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        const auto skin = mx::MxSkin::current();
        shell.setSkin (skin);
        controls.refreshSkin();
        controls.shapeDisplay().repaint();
        repaint();
    }

    void resized() override
    {
        const auto newSizeClass = sizeClassForWidth (getWidth());
        if (shell.getSizeClass() != newSizeClass)
        {
            shell.setSizeClass (newSizeClass);
            shell.setDisplayHeightOverride (displayHeightForSizeClass (newSizeClass));
        }
        shell.setBounds (getLocalBounds());
    }

private:
    void timerCallback() override
    {
        controls.refreshSidechainSources();
        controls.updateBandControlsState();
        controls.shapeDisplay().repaint();
        controls.setLevels (chainProcessor.inputLevel(), chainProcessor.outputLevel(),
                            chainProcessor.sidechainLevel());
    }

    ChainMasterProcessor& chainProcessor;
    ChainControlPanel controls;
    mx::MxPluginShell shell { "Chain Master", "ASDR SIDECHAIN & BAND",
                              mx::MxSizeClass::M };
    MxAudioProcessorABState abState;
    std::unique_ptr<mx::MxPresetManager> presetManager;
    std::unique_ptr<mx::MxPresetController> presetController;
};
}

juce::AudioProcessorEditor* createChainMasterEditor (ChainMasterProcessor& processor)
{
    return new ChainMasterEditor (processor);
}
