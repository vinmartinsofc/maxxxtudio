#include "HarmonicMasterEditor.h"

#include "Fonts.h"
#include "MxGlassDisplay.h"
#include "MxKnob.h"
#include "MxKnobRow.h"
#include "MxLayoutTokens.h"
#include "MxPluginShell.h"
#include "MxPresetController.h"
#include "MxPresetManager.h"
#include "MxSkin.h"
#include "MxSkinManager.h"
#include "MxToggle.h"
#include "MxValueField.h"
#include "NativePluginPresets.h"
#include "StereoLevelMeter.h"
#include <functional>
#include <utility>
#include <vector>

namespace
{
class HarmonicMeterStrip final : public juce::Component
{
public:
    HarmonicMeterStrip (juce::String componentName, bool hasActivity,
                        std::function<void()> clearPeaks)
        : hasActivityMeter (hasActivity),
          clearPeaksCallback (std::move (clearPeaks))
    {
        setName (componentName);
        leftMeter.setName (componentName + "_left");
        rightMeter.setName (componentName + "_right");
        activityMeter.setName ("effect_meter");
        clipIndicator.setName (componentName + "_clip");
        clipIndicator.setTransparentBackground (true);
        clipIndicator.setTextRole (mx::MxValueField::TextRole::Primary);
        clipIndicator.setFont (Fonts::label (mx::MxLayoutTokens::labelFontSize));
        clipIndicator.setJustificationType (juce::Justification::centred);
        clipIndicator.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (clipIndicator);
        leftCaption.setText ("L", juce::dontSendNotification);
        rightCaption.setText ("R", juce::dontSendNotification);
        activityCaption.setText ("FX", juce::dontSendNotification);
        for (auto* caption : { &leftCaption, &rightCaption, &activityCaption })
        {
            caption->setTransparentBackground (true);
            caption->setTextRole (mx::MxValueField::TextRole::Secondary);
            caption->setFont (Fonts::label (mx::MxLayoutTokens::labelFontSize));
            caption->setJustificationType (juce::Justification::centred);
            caption->setInterceptsMouseClicks (false, false);
            addAndMakeVisible (*caption);
        }
        for (auto* meter : { &leftMeter, &rightMeter, &activityMeter })
        {
            meter->setChannelCount (1);
            meter->setChannelLabel (0, {});
            meter->setInterceptsMouseClicks (false, false);
        }
        addAndMakeVisible (leftMeter);
        addAndMakeVisible (rightMeter);
        activityMeter.setVisible (hasActivityMeter);
        if (hasActivityMeter)
            addAndMakeVisible (activityMeter);
    }

    void setSkin (mx::MxSkin skin)
    {
        clipIndicator.setSkin (skin);
        for (auto* caption : { &leftCaption, &rightCaption, &activityCaption })
            caption->setSkin (skin);
    }

    void setLevels (float left, float right)
    {
        leftMeter.setLevels (left, 0.0f);
        rightMeter.setLevels (right, 0.0f);
    }

    void setActivity (float activity)
    {
        activityMeter.setLevels (activity, 0.0f);
    }

    void setOverloaded (bool overloaded)
    {
        clipIndicator.setText (overloaded ? juce::String ("OVER") : juce::String(),
                               juce::dontSendNotification);
    }

    void mouseUp (const juce::MouseEvent& event) override
    {
        if (event.mouseWasClicked() && clearPeaksCallback)
            clearPeaksCallback();
    }

    void resized() override
    {
        auto meterArea = getLocalBounds();
        auto statusArea = meterArea.removeFromTop (mx::MxLayoutTokens::meterStatusHeight);
        const auto captionHeight = mx::MxLayoutTokens::meterCaptionHeight;
        auto captionArea = meterArea.removeFromBottom (captionHeight);
        const auto barWidth = mx::MxLayoutTokens::meterWidth;
        const auto barGap = mx::MxLayoutTokens::stereoMeterGap;
        const auto captionWidth = mx::MxLayoutTokens::meterCaptionWidth;
        const auto count = hasActivityMeter ? 3 : 2;
        const auto groupWidth = count * captionWidth + (count - 1) * barGap;
        const auto startX = (getWidth() - groupWidth) / 2;
        const auto cellX = [=] (int index)
        {
            return startX + index * (captionWidth + barGap);
        };
        const auto setMeterAndCaption = [&] (int index, StereoLevelMeter& meter,
                                              mx::MxValueField& caption)
        {
            const auto x = cellX (index);
            meter.setBounds (x + (captionWidth - barWidth) / 2,
                             meterArea.getY(), barWidth, meterArea.getHeight());
            caption.setBounds (x, captionArea.getY(), captionWidth,
                               captionArea.getHeight());
        };
        setMeterAndCaption (0, leftMeter, leftCaption);
        setMeterAndCaption (1, rightMeter, rightCaption);
        if (hasActivityMeter)
            setMeterAndCaption (2, activityMeter, activityCaption);
        clipIndicator.setBounds (statusArea);
    }

private:
    mx::MxValueField clipIndicator;
    mx::MxValueField leftCaption { "L" };
    mx::MxValueField rightCaption { "R" };
    mx::MxValueField activityCaption { "FX" };
    StereoLevelMeter leftMeter { StereoLevelMeter::Density::Compact };
    StereoLevelMeter rightMeter { StereoLevelMeter::Density::Compact };
    StereoLevelMeter activityMeter { StereoLevelMeter::Density::Compact };
    bool hasActivityMeter;
    std::function<void()> clearPeaksCallback;
};

class HarmonicControlRow final : public juce::Component
{
public:
    HarmonicControlRow (juce::AudioProcessorValueTreeState& state,
                        HarmonicMasterProcessor& processor)
        : inputMeter ("input_meter", false,
                      [&processor] { processor.clearInputMeterPeaks(); }),
          outputMeter ("output_meter", true,
                       [&processor] { processor.clearOutputMeterPeaks(); }),
          inputDb (state, "input_db", "INPUT", mx::MxPluginKnobSize::Main,
                   mx::ValueFormat::decibels),
          effectAmount (state, "effect", "EFFECT", mx::MxPluginKnobSize::Main,
                        mx::ValueFormat::percent),
          curve (state, "curve", "CURVE", mx::MxPluginKnobSize::Main,
                 mx::ValueFormat::number),
          outputDb (state, "output_db", "OUTPUT", mx::MxPluginKnobSize::Main,
                    mx::ValueFormat::decibels),
          processorRef (processor)
    {
        inputDb.setName ("input_db");
        effectAmount.setName ("effect");
        curve.setName ("curve");
        outputDb.setName ("output_db");
        knobRow.setKnob (0, &inputDb);
        knobRow.setKnob (1, &effectAmount);
        knobRow.setKnob (2, &curve);
        knobRow.setKnob (3, &outputDb);
        addAndMakeVisible (inputMeter);
        addAndMakeVisible (knobRow);
        addAndMakeVisible (outputMeter);
    }

    void setSkin (const mx::MxSkin& skin)
    {
        inputMeter.setSkin (skin);
        outputMeter.setSkin (skin);
        inputDb.setSkin (skin);
        effectAmount.setSkin (skin);
        curve.setSkin (skin);
        outputDb.setSkin (skin);
    }

    void updateMeters()
    {
        inputMeter.setLevels (processorRef.getInputPeak (0),
                              processorRef.getInputPeak (1));
        outputMeter.setLevels (processorRef.getOutputPeak (0),
                               processorRef.getOutputPeak (1));
        outputMeter.setActivity (juce::jlimit (
            0.0f, 1.0f, processorRef.getEffectActivity() * 8.0f));
        inputMeter.setOverloaded (processorRef.inputOverloaded());
        outputMeter.setOverloaded (processorRef.outputOverloaded());
    }

    void resized() override
    {
        juce::Grid grid;
        grid.templateColumns = {
            juce::Grid::TrackInfo (
                juce::Grid::Px (mx::MxLayoutTokens::inputMeterStripWidth)),
            juce::Grid::TrackInfo (juce::Grid::Fr (1)),
            juce::Grid::TrackInfo (
                juce::Grid::Px (mx::MxLayoutTokens::outputMeterStripWidth))
        };
        grid.templateRows = { juce::Grid::TrackInfo (juce::Grid::Fr (1)) };
        grid.columnGap = juce::Grid::Px (mx::MxLayoutTokens::groupGap);
        grid.items.add (juce::GridItem (inputMeter));
        grid.items.add (juce::GridItem (knobRow));
        grid.items.add (juce::GridItem (outputMeter));
        grid.performLayout (getLocalBounds());
    }

private:
    HarmonicMeterStrip inputMeter;
    HarmonicMeterStrip outputMeter;
    mx::MxKnobRow knobRow { 4 };
    mx::MxKnob inputDb, effectAmount, curve, outputDb;
    HarmonicMasterProcessor& processorRef;
};

class HarmonicFooter final : public juce::Component
{
public:
    explicit HarmonicFooter (juce::AudioProcessorValueTreeState& state)
        : effectIn (state, "enabled", "IN"),
          bandSplit (state, "band_split", "THREE BANDS"),
          clipAtZero (state, "clip_0db", "CLIP 0 dB")
    {
        effectIn.setName ("enabled");
        bandSplit.setName ("band_split");
        clipAtZero.setName ("clip_0db");
        addAndMakeVisible (effectIn);
        addAndMakeVisible (bandSplit);
        addAndMakeVisible (clipAtZero);
    }

    void setSkin (const mx::MxSkin& skin)
    {
        effectIn.setSkin (skin);
        bandSplit.setSkin (skin);
        clipAtZero.setSkin (skin);
    }

    void resized() override
    {
        juce::Grid grid;
        grid.templateColumns = {
            juce::Grid::TrackInfo (juce::Grid::Fr (1)),
            juce::Grid::TrackInfo (juce::Grid::Fr (1)),
            juce::Grid::TrackInfo (juce::Grid::Fr (1))
        };
        grid.templateRows = {
            juce::Grid::TrackInfo (juce::Grid::Px (mx::MxLayoutTokens::controlHeight))
        };
        grid.columnGap = juce::Grid::Px (mx::MxLayoutTokens::gap);
        grid.items.add (juce::GridItem (effectIn));
        grid.items.add (juce::GridItem (bandSplit));
        grid.items.add (juce::GridItem (clipAtZero));
        grid.performLayout (getLocalBounds());
    }

private:
    mx::MxToggle effectIn, bandSplit, clipAtZero;
};

class HarmonicMasterEditor final : public juce::AudioProcessorEditor,
                                   private juce::ChangeListener,
                                   private juce::Timer
{
public:
    explicit HarmonicMasterEditor (HarmonicMasterProcessor& effect)
        : juce::AudioProcessorEditor (effect),
          processor (effect),
          state (effect.getParameters()),
          uiSkin (mx::MxSkin::current()),
          shell (juce::String(), juce::String(),
                 mx::MxSizeClass::M),
          controls (state, effect),
          footer (state)
    {
        uiSkin.textureOpacity = 0.04f;
        mx::MxSkinManager::getInstance().addChangeListener (this);
        transferDisplay.setName ("transfer_display");
        transferDisplay.setSkin (uiSkin);
        transferDisplay.setContentPainter ([this] (
            juce::Graphics& graphics, juce::Rectangle<float> bounds)
        {
            drawTransferCurve (graphics, bounds);
        });
        shell.setPresetControlsVisible (true);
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
        controls.setSkin (uiSkin);
        footer.setSkin (uiSkin);

        shell.setSkin (uiSkin);
        shell.setDisplay (&transferDisplay);
        shell.setBody (controls);
        shell.setFooter (&footer);
        std::vector<mx::MxFactoryPreset> presets;
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Init"));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Warm Saturation", {
            { "input_db", "3 dB" }, { "effect", "28%" }, { "curve", "12" },
            { "output_db", "-1 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Tube Drive", {
            { "input_db", "6 dB" }, { "effect", "45%" }, { "curve", "22" },
            { "output_db", "-4 dB" }, { "clip_0db", "Off" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Bright Harmonics", {
            { "input_db", "2 dB" }, { "effect", "24%" }, { "curve", "-18" },
            { "output_db", "-1 dB" }
        }));
        presets.push_back (mx::makeNativeFactoryPreset (processor, "Three-Band Color", {
            { "input_db", "3 dB" }, { "effect", "32%" }, { "curve", "18" },
            { "output_db", "-2 dB" }, { "band_split", "On" }
        }));
        presetManager = std::make_unique<mx::MxPresetManager> (
            processor, "Harmonic Master", std::move (presets),
            state.state.getProperty ("presetName").toString().isEmpty()
                ? "Init" : state.state.getProperty ("presetName").toString(),
            [this] (const juce::String& name)
            {
                state.state.setProperty ("presetName", name, nullptr);
            });
        presetController = std::make_unique<mx::MxPresetController> (shell, *presetManager);
        presetController->onPresetLoaded = [this]
        {
            controls.updateMeters();
            transferDisplay.repaint();
        };
        addAndMakeVisible (shell);

        const auto size = mx::MxPluginShell::sizeForClass (mx::MxSizeClass::M);
        setSize (size.x, size.y);
        setResizable (false, false);
        startTimerHz (24);
    }

    ~HarmonicMasterEditor() override
    {
        stopTimer();
        mx::MxSkinManager::getInstance().removeChangeListener (this);
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        uiSkin = mx::MxSkin::current();
        uiSkin.textureOpacity = 0.04f;
        transferDisplay.setSkin (uiSkin);
        controls.setSkin (uiSkin);
        footer.setSkin (uiSkin);
        repaint();
    }

    void resized() override
    {
        shell.setBounds (getLocalBounds());
    }

private:
    void drawTransferCurve (juce::Graphics& graphics, juce::Rectangle<float> bounds)
    {
        bounds = bounds.reduced (
            static_cast<float> (mx::MxLayoutTokens::transferCurveInsetX),
            static_cast<float> (mx::MxLayoutTokens::transferCurveInsetY));
        if (bounds.isEmpty())
            return;

        graphics.setColour (uiSkin.plateTopHighlight.withAlpha (0.16f));
        graphics.drawHorizontalLine (static_cast<int> (bounds.getCentreY()),
                                     bounds.getX(), bounds.getRight());
        graphics.drawVerticalLine (static_cast<int> (bounds.getCentreX()),
                                   bounds.getY(), bounds.getBottom());

        juce::Path unity;
        unity.startNewSubPath (bounds.getX(), bounds.getBottom());
        unity.lineTo (bounds.getRight(), bounds.getY());
        graphics.setColour (uiSkin.textSecondary.withAlpha (0.42f));
        graphics.strokePath (unity, juce::PathStrokeType (
            mx::MxLayoutTokens::transferCurveReferenceStroke,
            juce::PathStrokeType::JointStyle::curved,
            juce::PathStrokeType::EndCapStyle::butt));

        const float amount = state.getRawParameterValue ("effect")->load() * 0.01f;
        const float curveAmount = state.getRawParameterValue ("curve")->load();
        const bool enabled = state.getRawParameterValue ("enabled")->load() >= 0.5f;
        const bool clip = state.getRawParameterValue ("clip_0db")->load() >= 0.5f;
        const float inputGain = juce::Decibels::decibelsToGain (
            state.getRawParameterValue ("input_db")->load());
        const float outputGain = juce::Decibels::decibelsToGain (
            state.getRawParameterValue ("output_db")->load());
        juce::Path transfer;
        constexpr int pointCount = 128;
        for (int point = 0; point <= pointCount; ++point)
        {
            const float proportion = static_cast<float> (point) / pointCount;
            const float x = proportion * 2.0f - 1.0f;
            const float gainedInput = x * inputGain;
            const float processInput = clip
                ? juce::jlimit (-1.0f, 1.0f, gainedInput)
                : juce::jlimit (-2.0f, 2.0f, gainedInput);
            const float shaped = enabled && amount > 0.0f
                ? HarmonicMasterProcessor::shapeSample (processInput, curveAmount)
                : gainedInput;
            const float yValue = (gainedInput + (shaped - gainedInput) * amount) * outputGain;
            const float y = bounds.getBottom()
                - (juce::jlimit (-1.0f, 1.0f, yValue) + 1.0f) * 0.5f * bounds.getHeight();
            const float px = bounds.getX() + proportion * bounds.getWidth();
            if (point == 0)
                transfer.startNewSubPath (px, y);
            else
                transfer.lineTo (px, y);
        }
        graphics.setColour (uiSkin.accentStart.withAlpha (0.30f));
        graphics.strokePath (transfer, juce::PathStrokeType (
            mx::MxLayoutTokens::transferCurveGlowStroke));
        graphics.setColour (uiSkin.accentEnd);
        graphics.strokePath (transfer, juce::PathStrokeType (
            mx::MxLayoutTokens::transferCurveStroke));

        graphics.setColour (uiSkin.textSecondary);
        graphics.setFont (Fonts::label (mx::MxLayoutTokens::transferCurveLabelFontSize));
        graphics.drawText ("INPUT",
                           bounds.toNearestInt().withHeight (
                               mx::MxLayoutTokens::transferCurveLabelHeight),
                           juce::Justification::centredLeft);
        graphics.drawText ("OUTPUT",
                           bounds.toNearestInt().removeFromRight (
                               mx::MxLayoutTokens::transferCurveOutputLabelWidth)
                               .withHeight (mx::MxLayoutTokens::transferCurveLabelHeight),
                           juce::Justification::centredRight);
    }

    void timerCallback() override
    {
        controls.updateMeters();
        transferDisplay.repaint();
    }

    HarmonicMasterProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    mx::MxSkin uiSkin;
    mx::MxPluginShell shell;
    mx::MxGlassDisplay transferDisplay;
    HarmonicControlRow controls;
    HarmonicFooter footer;
    std::unique_ptr<mx::MxPresetManager> presetManager;
    std::unique_ptr<mx::MxPresetController> presetController;
};
}

juce::AudioProcessorEditor* createHarmonicMasterEditor (HarmonicMasterProcessor& processor)
{
    return new HarmonicMasterEditor (processor);
}
