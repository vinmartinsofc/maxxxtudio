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
#include <algorithm>
#include <array>
#include <cmath>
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
        const auto barGap = 4;
        const auto captionWidth = 14;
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

class HarmonicSideMeterRail final : public juce::Component
{
public:
    explicit HarmonicSideMeterRail (HarmonicMasterProcessor& processor)
        : processorRef (processor),
          skin (mx::MxSkin::current()),
          inputMeter ("input_meter", false,
                      [&processor] { processor.clearInputMeterPeaks(); }),
          outputMeter ("output_meter", true,
                       [&processor] { processor.clearOutputMeterPeaks(); })
    {
        addAndMakeVisible (inputMeter);
        addAndMakeVisible (outputMeter);
    }

    void setSkin (const mx::MxSkin& newSkin)
    {
        skin = newSkin;
        inputMeter.setSkin (newSkin);
        outputMeter.setSkin (newSkin);
        repaint();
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

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        g.setColour (skin.meterWell);
        g.fillRoundedRectangle (bounds, 6.0f);
        g.setColour (skin.panelBorder);
        g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

        g.setColour (skin.textSecondary);
        g.setFont (Fonts::label (9.0f));
        const auto footerArea = getLocalBounds().reduced (6, 4).removeFromBottom (11);
        g.drawText ("IN", footerArea.withWidth (footerArea.getWidth() * 2 / 5),
                    juce::Justification::centred, false);
        g.drawText ("OUT / FX", footerArea.withTrimmedLeft (footerArea.getWidth() * 2 / 5),
                    juce::Justification::centred, false);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (4, 6);
        area.removeFromBottom (13);
        const int inWidth = 34;
        inputMeter.setBounds (area.removeFromLeft (inWidth));
        area.removeFromLeft (4);
        outputMeter.setBounds (area);
    }

private:
    HarmonicMasterProcessor& processorRef;
    mx::MxSkin skin;
    HarmonicMeterStrip inputMeter;
    HarmonicMeterStrip outputMeter;
};

class HarmonicControlRow final : public juce::Component
{
public:
    explicit HarmonicControlRow (juce::AudioProcessorValueTreeState& state)
        : inputDb (state, "input_db", "INPUT", mx::MxPluginKnobSize::Main,
                   mx::ValueFormat::decibels),
          effectAmount (state, "effect", "EFFECT", mx::MxPluginKnobSize::Main,
                        mx::ValueFormat::percent),
          curve (state, "curve", "CURVE", mx::MxPluginKnobSize::Main,
                 mx::ValueFormat::number),
          outputDb (state, "output_db", "OUTPUT", mx::MxPluginKnobSize::Main,
                    mx::ValueFormat::decibels)
    {
        inputDb.setName ("input_db");
        effectAmount.setName ("effect");
        curve.setName ("curve");
        outputDb.setName ("output_db");
        knobRow.setKnob (0, &inputDb);
        knobRow.setKnob (1, &effectAmount);
        knobRow.setKnob (2, &curve);
        knobRow.setKnob (3, &outputDb);
        addAndMakeVisible (knobRow);
    }

    void setSkin (const mx::MxSkin& skin)
    {
        inputDb.setSkin (skin);
        effectAmount.setSkin (skin);
        curve.setSkin (skin);
        outputDb.setSkin (skin);
    }

    void resized() override
    {
        knobRow.setBounds (getLocalBounds());
    }

private:
    mx::MxKnobRow knobRow { 4 };
    mx::MxKnob inputDb, effectAmount, curve, outputDb;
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
          shell ("Harmonic Master", "CURVE / BAND SPLIT", mx::MxSizeClass::M),
          effectIn (state, "enabled", ""),
          bandSplit (state, "band_split", "3-BAND"),
          clipAtZero (state, "clip_0db", "CLIP 0 dB"),
          controls (state),
          meterRail (effect)
    {
        uiSkin.textureOpacity = 0.04f;
        mx::MxSkinManager::getInstance().addChangeListener (this);

        effectIn.setName ("enabled");
        effectIn.setTooltip ("Bypass / Enable Harmonic Master");
        bandSplit.setName ("band_split");
        bandSplit.setPairLeftAligned (true);
        clipAtZero.setName ("clip_0db");
        clipAtZero.setPairLeftAligned (true);

        transferDisplay.setName ("transfer_display");
        transferDisplay.setSkin (uiSkin);
        transferDisplay.addAndMakeVisible (bandSplit);
        transferDisplay.addAndMakeVisible (clipAtZero);
        transferDisplay.setContentPainter ([this] (
            juce::Graphics& graphics, juce::Rectangle<float> bounds)
        {
            drawTransferCurve (graphics, bounds);
        });
        transferDisplay.onMouseDown = [this] (const juce::MouseEvent& event)
        {
            handleDisplayMouseDown (event);
        };
        transferDisplay.onMouseDrag = [this] (const juce::MouseEvent& event)
        {
            handleDisplayMouseDrag (event);
        };
        transferDisplay.onMouseUp = [this] (const juce::MouseEvent&)
        {
            endDisplayDrag();
        };

        shell.setHeaderLeftControl (&effectIn, 34);
        shell.setPresetControlsVisible (true);
        shell.setResetControlVisible (true);
        shell.setABControlVisible (true);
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
        shell.onABToggled = [this] (bool toB)
        {
            swapABState (toB);
        };

        captureSnapshot (snapshotA);
        captureSnapshot (snapshotB);

        effectIn.setSkin (uiSkin);
        bandSplit.setSkin (uiSkin);
        clipAtZero.setSkin (uiSkin);
        controls.setSkin (uiSkin);
        meterRail.setSkin (uiSkin);

        shell.setSkin (uiSkin);
        shell.setDisplay (&transferDisplay);
        shell.setBody (controls);
        shell.setRightSidebar (&meterRail, 92);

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
            meterRail.updateMeters();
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
        endDisplayDrag();
        stopTimer();
        mx::MxSkinManager::getInstance().removeChangeListener (this);
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        uiSkin = mx::MxSkin::current();
        uiSkin.textureOpacity = 0.04f;
        effectIn.setSkin (uiSkin);
        bandSplit.setSkin (uiSkin);
        clipAtZero.setSkin (uiSkin);
        transferDisplay.setSkin (uiSkin);
        controls.setSkin (uiSkin);
        meterRail.setSkin (uiSkin);
        repaint();
    }

    void resized() override
    {
        shell.setBounds (getLocalBounds());
        bandSplit.setBounds (12, 8, 92, 22);
        clipAtZero.setBounds (108, 8, 100, 22);
    }

private:
    static constexpr std::array<const char*, 7> trackedParameterIds {
        "enabled", "input_db", "effect", "curve", "output_db", "band_split", "clip_0db"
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
        transferDisplay.repaint();
    }

    void swapABState (bool toB)
    {
        if (toB == activeStateB)
            return;
        captureSnapshot (activeStateB ? snapshotB : snapshotA);
        activeStateB = toB;
        applySnapshot (activeStateB ? snapshotB : snapshotA);
    }

    juce::Rectangle<float> plotBoundsFor (juce::Rectangle<float> bounds) const
    {
        return bounds.reduced (
            static_cast<float> (mx::MxLayoutTokens::transferCurveInsetX),
            static_cast<float> (mx::MxLayoutTokens::transferCurveInsetY));
    }

    juce::Point<float> evaluateCurvePoint (juce::Rectangle<float> bounds,
                                           float proportion) const
    {
        const float amount = state.getRawParameterValue ("effect")->load() * 0.01f;
        const float curveAmount = state.getRawParameterValue ("curve")->load();
        const bool enabled = state.getRawParameterValue ("enabled")->load() >= 0.5f;
        const bool clip = state.getRawParameterValue ("clip_0db")->load() >= 0.5f;
        const float inputGain = juce::Decibels::decibelsToGain (
            state.getRawParameterValue ("input_db")->load());
        const float outputGain = juce::Decibels::decibelsToGain (
            state.getRawParameterValue ("output_db")->load());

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
        return { bounds.getX() + proportion * bounds.getWidth(), y };
    }

    std::array<juce::Point<float>, 3> curveNodes (juce::Rectangle<float> bounds) const
    {
        return {
            evaluateCurvePoint (bounds, 0.34f),
            evaluateCurvePoint (bounds, 0.52f),
            evaluateCurvePoint (bounds, 0.70f)
        };
    }

    void handleDisplayMouseDown (const juce::MouseEvent& event)
    {
        const auto plot = plotBoundsFor (transferDisplay.getContentBounds());
        const auto nodes = curveNodes (plot);
        draggedNode = -1;
        for (int i = 0; i < 3; ++i)
        {
            if (event.position.getDistanceFrom (nodes[static_cast<std::size_t> (i)]) < 16.0f)
            {
                draggedNode = i;
                break;
            }
        }
        if (draggedNode < 0)
            return;

        dragStartPos = event.position;
        if (draggedNode == 0)
        {
            if (auto* p = state.getParameter ("input_db"))
            {
                dragStartNormA = p->getValue();
                p->beginChangeGesture();
            }
        }
        else if (draggedNode == 1)
        {
            if (auto* p = state.getParameter ("curve"))
            {
                dragStartNormA = p->getValue();
                p->beginChangeGesture();
            }
            if (auto* p = state.getParameter ("effect"))
            {
                dragStartNormB = p->getValue();
                p->beginChangeGesture();
            }
        }
        else if (draggedNode == 2)
        {
            if (auto* p = state.getParameter ("output_db"))
            {
                dragStartNormA = p->getValue();
                p->beginChangeGesture();
            }
        }
    }

    void handleDisplayMouseDrag (const juce::MouseEvent& event)
    {
        if (draggedNode < 0)
            return;

        const float sensitivity = event.mods.isShiftDown() ? 320.0f : 120.0f;
        const float dx = (event.position.x - dragStartPos.x) / sensitivity;
        const float dy = (dragStartPos.y - event.position.y) / sensitivity;

        if (draggedNode == 0)
        {
            if (auto* p = state.getParameter ("input_db"))
                p->setValueNotifyingHost (std::clamp (dragStartNormA + dy, 0.0f, 1.0f));
        }
        else if (draggedNode == 1)
        {
            if (auto* p = state.getParameter ("curve"))
                p->setValueNotifyingHost (std::clamp (dragStartNormA + dx, 0.0f, 1.0f));
            if (auto* p = state.getParameter ("effect"))
                p->setValueNotifyingHost (std::clamp (dragStartNormB + dy, 0.0f, 1.0f));
        }
        else if (draggedNode == 2)
        {
            if (auto* p = state.getParameter ("output_db"))
                p->setValueNotifyingHost (std::clamp (dragStartNormA + dy, 0.0f, 1.0f));
        }
        transferDisplay.repaint();
    }

    void endDisplayDrag()
    {
        if (draggedNode < 0)
            return;
        if (draggedNode == 0)
        {
            if (auto* p = state.getParameter ("input_db"))
                p->endChangeGesture();
        }
        else if (draggedNode == 1)
        {
            if (auto* p = state.getParameter ("curve"))
                p->endChangeGesture();
            if (auto* p = state.getParameter ("effect"))
                p->endChangeGesture();
        }
        else if (draggedNode == 2)
        {
            if (auto* p = state.getParameter ("output_db"))
                p->endChangeGesture();
        }
        draggedNode = -1;
    }

    void drawTransferCurve (juce::Graphics& graphics, juce::Rectangle<float> bounds)
    {
        bounds = plotBoundsFor (bounds);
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

        juce::Path transfer;
        juce::Path fillPath;
        constexpr int pointCount = 128;
        for (int point = 0; point <= pointCount; ++point)
        {
            const float proportion = static_cast<float> (point) / pointCount;
            const auto pt = evaluateCurvePoint (bounds, proportion);
            if (point == 0)
            {
                transfer.startNewSubPath (pt);
                fillPath.startNewSubPath (pt.x, bounds.getBottom());
                fillPath.lineTo (pt);
            }
            else
            {
                transfer.lineTo (pt);
                fillPath.lineTo (pt);
            }
        }
        fillPath.lineTo (bounds.getRight(), bounds.getBottom());
        fillPath.closeSubPath();

        const bool enabled = state.getRawParameterValue ("enabled")->load() >= 0.5f;
        const float opacity = enabled ? 1.0f : 0.35f;

        juce::ColourGradient fillGrad (
            uiSkin.accent.withAlpha (0.20f * opacity), bounds.getCentreX(), bounds.getY(),
            juce::Colours::transparentBlack, bounds.getCentreX(), bounds.getBottom(), false);
        graphics.setGradientFill (fillGrad);
        graphics.fillPath (fillPath);

        graphics.setColour (uiSkin.accentStart.withAlpha (0.30f * opacity));
        graphics.strokePath (transfer, juce::PathStrokeType (
            mx::MxLayoutTokens::transferCurveGlowStroke));
        graphics.setColour (uiSkin.accentEnd.withAlpha (opacity));
        graphics.strokePath (transfer, juce::PathStrokeType (
            mx::MxLayoutTokens::transferCurveStroke));

        const auto nodes = curveNodes (bounds);
        graphics.setColour (uiSkin.textPrimary.withAlpha (0.32f * opacity));
        graphics.drawLine (nodes[0].x, nodes[0].y, nodes[1].x, nodes[1].y, 1.0f);
        graphics.drawLine (nodes[1].x, nodes[1].y, nodes[2].x, nodes[2].y, 1.0f);
        for (int i = 0; i < 3; ++i)
        {
            const auto pt = nodes[static_cast<std::size_t> (i)];
            const bool active = draggedNode == i;
            graphics.setColour (uiSkin.accent.withAlpha ((active ? 0.40f : 0.22f) * opacity));
            graphics.fillEllipse (pt.x - 8.0f, pt.y - 8.0f, 16.0f, 16.0f);
            graphics.setColour (uiSkin.windowBackground);
            graphics.fillEllipse (pt.x - 5.0f, pt.y - 5.0f, 10.0f, 10.0f);
            graphics.setColour ((active ? juce::Colours::white : uiSkin.textPrimary).withAlpha (opacity));
            graphics.drawEllipse (pt.x - 5.0f, pt.y - 5.0f, 10.0f, 10.0f, 1.2f);
            graphics.drawHorizontalLine (juce::roundToInt (pt.y), pt.x - 3.0f, pt.x + 3.0f);
            graphics.drawVerticalLine (juce::roundToInt (pt.x), pt.y - 3.0f, pt.y + 3.0f);
        }

        graphics.setColour (uiSkin.textSecondary);
        graphics.setFont (Fonts::label (mx::MxLayoutTokens::transferCurveLabelFontSize));
        graphics.drawText ("OUTPUT",
                           bounds.toNearestInt()
                               .removeFromBottom (mx::MxLayoutTokens::transferCurveLabelHeight)
                               .removeFromRight (mx::MxLayoutTokens::transferCurveOutputLabelWidth),
                           juce::Justification::centredRight);
    }

    void timerCallback() override
    {
        meterRail.updateMeters();
        transferDisplay.repaint();
    }

    HarmonicMasterProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    mx::MxSkin uiSkin;
    mx::MxPluginShell shell;
    mx::MxToggle effectIn, bandSplit, clipAtZero;
    mx::MxGlassDisplay transferDisplay;
    HarmonicControlRow controls;
    HarmonicSideMeterRail meterRail;
    std::unique_ptr<mx::MxPresetManager> presetManager;
    std::unique_ptr<mx::MxPresetController> presetController;
    std::array<float, 7> snapshotA {};
    std::array<float, 7> snapshotB {};
    bool activeStateB = false;
    int draggedNode = -1;
    juce::Point<float> dragStartPos;
    float dragStartNormA = 0.0f;
    float dragStartNormB = 0.0f;
};
}

juce::AudioProcessorEditor* createHarmonicMasterEditor (HarmonicMasterProcessor& processor)
{
    return new HarmonicMasterEditor (processor);
}
