#include "HarmonicMasterEditor.h"

#include "Fonts.h"
#include "MxGlassDisplay.h"
#include "MxKnob.h"
#include "MxKnobRow.h"
#include "MxLayoutTokens.h"
#include "MxMeterBar.h"
#include "MxPluginShell.h"
#include "MxSkin.h"
#include "MxToggle.h"
#include "MxValueField.h"
#include <algorithm>
#include <cmath>
#include <memory>

namespace
{
float meterValue (float peak)
{
    const float decibels = juce::Decibels::gainToDecibels (peak, -60.0f);
    return juce::jlimit (0.0f, 1.0f, (decibels + 60.0f) / 60.0f);
}

class HarmonicMeterStrip final : public juce::Component
{
public:
    HarmonicMeterStrip (juce::String componentName, juce::String title,
                        juce::String status, bool hasActivity)
        : titleField (std::move (title)),
          statusField (std::move (status)),
          hasActivityMeter (hasActivity)
    {
        setName (componentName);
        titleField.setName (componentName + "_title");
        statusField.setName (componentName + "_status");
        leftMeter.setName (componentName + "_left");
        rightMeter.setName (componentName + "_right");
        activityMeter.setName ("effect_meter");
        leftCaption.setText ("L", juce::dontSendNotification);
        rightCaption.setText ("R", juce::dontSendNotification);
        activityCaption.setText ("FX", juce::dontSendNotification);
        for (auto* caption : { &titleField, &statusField, &leftCaption,
                               &rightCaption, &activityCaption })
        {
            caption->setTransparentBackground (true);
            caption->setTextRole (mx::MxValueField::TextRole::Secondary);
            caption->setFont (Fonts::label (mx::MxLayoutTokens::labelFontSize));
            caption->setJustificationType (juce::Justification::centred);
            addAndMakeVisible (*caption);
        }
        addAndMakeVisible (leftMeter);
        addAndMakeVisible (rightMeter);
        activityMeter.setVisible (hasActivityMeter);
        if (hasActivityMeter)
            addAndMakeVisible (activityMeter);
    }

    void setSkin (mx::MxSkin skin)
    {
        for (auto* caption : { &titleField, &statusField, &leftCaption,
                               &rightCaption, &activityCaption })
            caption->setSkin (skin);
        leftMeter.setSkin (skin);
        rightMeter.setSkin (skin);
        activityMeter.setSkin (std::move (skin));
    }

    void setLevels (float left, float right)
    {
        leftMeter.setValue (left);
        rightMeter.setValue (right);
    }

    void setActivity (float activity)
    {
        activityMeter.setValue (activity);
    }

    void setOverloaded (bool overloaded)
    {
        statusField.setText (overloaded ? "OVER" : "CLEAR",
                             juce::dontSendNotification);
    }

    void resized() override
    {
        const auto titleHeight = mx::MxLayoutTokens::controlHeight / 2;
        const auto captionHeight = mx::MxLayoutTokens::controlHeight / 2;
        titleField.setBounds (getLocalBounds().removeFromTop (titleHeight));
        statusField.setBounds (getLocalBounds().removeFromBottom (captionHeight));

        auto meterArea = getLocalBounds().reduced (0, titleHeight + captionHeight);
        const auto barWidth = mx::MxMeterBar::preferredWidth();
        const auto barGap = mx::MxLayoutTokens::stereoMeterGap;
        const auto count = hasActivityMeter ? 3 : 2;
        const auto groupWidth = count * barWidth + (count - 1) * barGap;
        const auto startX = (getWidth() - groupWidth) / 2;
        const auto barHeight = meterArea.getHeight() - captionHeight;
        const auto captionY = meterArea.getBottom() - captionHeight;
        const auto barX = [=] (int index)
        {
            return startX + index * (barWidth + barGap);
        };

        leftMeter.setBounds (barX (0), meterArea.getY(), barWidth, barHeight);
        rightMeter.setBounds (barX (1), meterArea.getY(), barWidth, barHeight);
        leftCaption.setBounds (barX (0) - 2, captionY, barWidth + 4, captionHeight);
        rightCaption.setBounds (barX (1) - 2, captionY, barWidth + 4, captionHeight);
        if (hasActivityMeter)
        {
            activityMeter.setBounds (barX (2), meterArea.getY(), barWidth, barHeight);
            activityCaption.setBounds (barX (2) - 2, captionY,
                                       barWidth + 4, captionHeight);
        }
    }

private:
    mx::MxValueField titleField;
    mx::MxValueField statusField;
    mx::MxValueField leftCaption { "L" };
    mx::MxValueField rightCaption { "R" };
    mx::MxValueField activityCaption { "FX" };
    mx::MxMeterBar leftMeter;
    mx::MxMeterBar rightMeter;
    mx::MxMeterBar activityMeter;
    bool hasActivityMeter;
};

class HarmonicControlRow final : public juce::Component
{
public:
    HarmonicControlRow (juce::AudioProcessorValueTreeState& state,
                        HarmonicMasterProcessor& processor)
        : inputMeter ("input_meter", "INPUT", "CLEAR", false),
          outputMeter ("output_meter", "OUTPUT", "CLEAR", true),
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
        inputMeter.setLevels (meterValue (processorRef.getInputPeak (0)),
                              meterValue (processorRef.getInputPeak (1)));
        outputMeter.setLevels (meterValue (processorRef.getOutputPeak (0)),
                               meterValue (processorRef.getOutputPeak (1)));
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
                                   private juce::Timer
{
public:
    explicit HarmonicMasterEditor (HarmonicMasterProcessor& effect)
        : juce::AudioProcessorEditor (effect),
          processor (effect),
          state (effect.getParameters()),
          uiSkin (mx::MxSkin::current()),
          shell ("HARMONIC MASTER", "HARMONIC DENSITY PROCESSOR",
                 mx::MxSizeClass::M),
          controls (state, effect),
          footer (state)
    {
        uiSkin.textureOpacity = 0.12f;
        transferDisplay.setName ("transfer_display");
        transferDisplay.setSkin (uiSkin);
        transferDisplay.setContentPainter ([this] (
            juce::Graphics& graphics, juce::Rectangle<float> bounds)
        {
            drawTransferCurve (graphics, bounds);
        });
        controls.setSkin (uiSkin);
        footer.setSkin (uiSkin);

        shell.setSkin (uiSkin);
        shell.setDisplay (&transferDisplay);
        shell.setBody (controls);
        shell.setFooter (&footer);
        addAndMakeVisible (shell);

        const auto size = mx::MxPluginShell::sizeForClass (mx::MxSizeClass::M);
        setSize (size.x, size.y);
        setResizable (false, false);
        startTimerHz (24);
    }

    ~HarmonicMasterEditor() override
    {
        stopTimer();
    }

    void resized() override
    {
        shell.setBounds (getLocalBounds());
    }

private:
    void drawTransferCurve (juce::Graphics& graphics, juce::Rectangle<float> bounds)
    {
        bounds = bounds.reduced (18.0f, 14.0f);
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
            1.0f, juce::PathStrokeType::JointStyle::curved,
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
        graphics.setColour (uiSkin.accentGlow.withAlpha (0.30f));
        graphics.strokePath (transfer, juce::PathStrokeType (4.0f));
        graphics.setColour (uiSkin.accentEnd);
        graphics.strokePath (transfer, juce::PathStrokeType (1.8f));

        graphics.setColour (uiSkin.textSecondary.withAlpha (0.75f));
        graphics.setFont (Fonts::label (8.5f));
        graphics.drawText ("INPUT", bounds.toNearestInt().withHeight (13),
                           juce::Justification::centredLeft);
        graphics.drawText ("OUTPUT", bounds.toNearestInt().removeFromRight (55).withHeight (13),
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
};
}

juce::AudioProcessorEditor* createHarmonicMasterEditor (HarmonicMasterProcessor& processor)
{
    return new HarmonicMasterEditor (processor);
}
