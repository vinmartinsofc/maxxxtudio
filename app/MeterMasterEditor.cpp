#include "MeterMasterEditor.h"

#include "MeterMasterProcessor.h"
#include "MxBipolarMeter.h"
#include "MxButton.h"
#include "MxComboBox.h"
#include "MxDynamicRangeMeter.h"
#include "MxLayoutTokens.h"
#include "MxMeter.h"
#include "MxPanel.h"
#include "MxPluginShell.h"
#include "MxSkin.h"
#include "MxValueField.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace
{
constexpr float meterFloor = 1.0e-6f;

juce::String formatDb (float linear)
{
    if (linear <= meterFloor)
        return "-inf dB";
    const auto db = juce::Decibels::gainToDecibels (linear);
    return (db > 0.0f ? "+" : "") + juce::String (db, 1) + " dB";
}

float meterPosition (float linear)
{
    const auto db = juce::Decibels::gainToDecibels (std::max (linear, meterFloor));
    return juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
}

class MeterColumn final : public juce::Component
{
public:
    explicit MeterColumn (const juce::String& heading)
        : title (heading)
    {
        meter.setThemeTokenStyle (true);
        title.setTransparentBackground (true);
        title.setTextRole (mx::MxValueField::TextRole::Primary);
        addAndMakeVisible (title);
        addAndMakeVisible (leftValue);
        addAndMakeVisible (rightValue);
        addAndMakeVisible (meter);
        addAndMakeVisible (leftHold);
        addAndMakeVisible (rightHold);
    }

    void setMeterLabels (const juce::String& left, const juce::String& right)
    {
        meter.setChannelLabels (left, right);
    }

    void setLevels (float left, float right, float leftHoldValue, float rightHoldValue,
                    bool over, bool leftOver, bool rightOver, double nowMilliseconds)
    {
        meter.setStereoLevelsWithPeakHold (
            meterPosition (left), meterPosition (right), leftOver, rightOver,
            over, nowMilliseconds);
        leftValue.setText ("L  " + formatDb (left), juce::dontSendNotification);
        rightValue.setText ("R  " + formatDb (right), juce::dontSendNotification);
        leftHold.setText ("H " + formatDb (leftHoldValue),
                          juce::dontSendNotification);
        rightHold.setText ("H " + formatDb (rightHoldValue),
                           juce::dontSendNotification);
        const auto textRole = over ? mx::MxValueField::TextRole::Warning
                                   : mx::MxValueField::TextRole::Value;
        leftValue.setTextRole (textRole);
        rightValue.setTextRole (textRole);
        leftHold.setTextRole (textRole);
        rightHold.setTextRole (textRole);
    }

    void resetHoldMarkers() { meter.resetPeakHoldMarkers(); }

    void resized() override
    {
        auto area = getLocalBounds().reduced (4);
        title.setBounds (area.removeFromTop (22));
        area.removeFromTop (4);
        const auto readoutHeight = 22;
        auto current = area.removeFromTop (readoutHeight);
        leftValue.setBounds (current.removeFromLeft (current.getWidth() / 2).reduced (1));
        rightValue.setBounds (current.reduced (1));
        area.removeFromTop (4);
        auto hold = area.removeFromBottom (readoutHeight);
        leftHold.setBounds (hold.removeFromLeft (hold.getWidth() / 2).reduced (1));
        rightHold.setBounds (hold.reduced (1));
        meter.setBounds (area.reduced (0, 1));
    }

private:
    mx::MxValueField title, leftValue, rightValue, leftHold, rightHold;
    mx::MxMeter meter { mx::MxMeter::Mode::stereo };
};

class StereoStatsColumn final : public juce::Component
{
public:
    StereoStatsColumn()
    {
        title.setTextRole (mx::MxValueField::TextRole::Primary);
        title.setTransparentBackground (true);
        balanceLabel.setTextRole (mx::MxValueField::TextRole::Secondary);
        balanceLabel.setTransparentBackground (true);
        balanceLabel.setText ("BALANCE", juce::dontSendNotification);
        correlationLabel.setTextRole (mx::MxValueField::TextRole::Secondary);
        correlationLabel.setTransparentBackground (true);
        correlationLabel.setText ("CORRELATION", juce::dontSendNotification);
        correlationMeter.setColourMode (mx::MxBipolarMeter::ColourMode::correlation);
        addAndMakeVisible (title);
        addAndMakeVisible (leftRange);
        addAndMakeVisible (rightRange);
        addAndMakeVisible (balanceLabel);
        addAndMakeVisible (balanceValue);
        addAndMakeVisible (balanceMeter);
        addAndMakeVisible (correlationLabel);
        addAndMakeVisible (correlationValue);
        addAndMakeVisible (correlationMeter);
        addAndMakeVisible (rangeMeter);
    }

    void setReadings (const juce::String& leftName, const juce::String& rightName,
                      float leftRangeDb, float rightRangeDb, float balance,
                      float correlation)
    {
        leftRange.setText (leftName + "  " + juce::String (leftRangeDb, 1) + " dB",
                           juce::dontSendNotification);
        rightRange.setText (rightName + "  " + juce::String (rightRangeDb, 1) + " dB",
                            juce::dontSendNotification);
        balanceValue.setText (formatBalance (balance), juce::dontSendNotification);
        correlationValue.setText (juce::String (correlation, 2),
                                  juce::dontSendNotification);
        balanceMeter.setValue (balance);
        correlationMeter.setValue (correlation);
        rangeMeter.setValues (leftRangeDb, rightRangeDb);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (8);
        title.setBounds (area.removeFromTop (22));
        area.removeFromTop (6);
        leftRange.setBounds (area.removeFromTop (22));
        rightRange.setBounds (area.removeFromTop (22));
        area.removeFromTop (10);
        auto balanceRow = area.removeFromTop (20);
        balanceLabel.setBounds (balanceRow.removeFromLeft (balanceRow.getWidth() / 2));
        balanceValue.setBounds (balanceRow);
        balanceMeter.setBounds (area.removeFromTop (36));
        area.removeFromTop (8);
        auto correlationRow = area.removeFromTop (20);
        correlationLabel.setBounds (correlationRow.removeFromLeft (
            correlationRow.getWidth() / 2));
        correlationValue.setBounds (correlationRow);
        correlationMeter.setBounds (area.removeFromTop (36));
        constexpr int rangeMeterHeight = 110;
        const auto rangeMeterY = juce::jmax (
            area.getY(), getHeight() - 4 - rangeMeterHeight);
        rangeMeter.setBounds (getLocalBounds().reduced (14, 0)
                                  .withY (rangeMeterY)
                                  .withHeight (getHeight() - 4 - rangeMeterY));
    }

private:
    static juce::String formatBalance (float value)
    {
        if (std::abs (value) < 0.005f)
            return "CENTER";
        const auto percentage = juce::String (std::abs (value) * 100.0f, 1) + "%";
        return value > 0.0f ? "R " + percentage : "L " + percentage;
    }

    mx::MxValueField title { "DYNAMIC RANGE" };
    mx::MxValueField leftRange, rightRange;
    mx::MxValueField balanceLabel { "BALANCE" }, balanceValue;
    mx::MxValueField correlationLabel { "CORRELATION" }, correlationValue;
    mx::MxBipolarMeter balanceMeter, correlationMeter;
    mx::MxDynamicRangeMeter rangeMeter;
};

class MeterMasterBody final : public juce::Component
{
public:
    explicit MeterMasterBody (MeterMasterProcessor& effect)
        : processor (effect)
    {
        peakColumn.setMeterLabels ("L", "R");
        rmsColumn.setMeterLabels ("L", "R");
        addAndMakeVisible (panel);
        addAndMakeVisible (peakColumn);
        addAndMakeVisible (rmsColumn);
        addAndMakeVisible (stereoStats);
    }

    void setMode (int itemId)
    {
        mode = juce::jlimit (1, 3, itemId);
        const auto left = mode == 3 ? "M" : "L";
        const auto right = mode == 3 ? "S" : "R";
        peakColumn.setMeterLabels (left, right);
        rmsColumn.setMeterLabels (left, right);
        resetHoldMarkers();
        updateReadings();
    }

    void updateReadings()
    {
        const auto snapshot = processor.copyMeterSnapshot();
        auto left = mode == 3 ? std::size_t (2) : std::size_t (0);
        auto right = mode == 3 ? std::size_t (3) : std::size_t (1);
        auto leftPeak = snapshot.peak[left];
        auto rightPeak = snapshot.peak[right];
        auto leftRms = snapshot.rms[left];
        auto rightRms = snapshot.rms[right];
        auto leftPeakHold = snapshot.peakHold[left];
        auto rightPeakHold = snapshot.peakHold[right];
        auto leftRmsHold = snapshot.rmsHold[left];
        auto rightRmsHold = snapshot.rmsHold[right];

        if (mode == 2)
        {
            const auto linkedPeak = std::max (snapshot.peak[0], snapshot.peak[1]);
            const auto linkedRms = std::sqrt ((snapshot.rms[0] * snapshot.rms[0]
                                               + snapshot.rms[1] * snapshot.rms[1]) * 0.5f);
            const auto linkedPeakHold = std::max (snapshot.peakHold[0],
                                                  snapshot.peakHold[1]);
            const auto linkedRmsHold = std::sqrt ((snapshot.rmsHold[0] * snapshot.rmsHold[0]
                                                   + snapshot.rmsHold[1] * snapshot.rmsHold[1])
                                                  * 0.5f);
            leftPeak = rightPeak = linkedPeak;
            leftRms = rightRms = linkedRms;
            leftPeakHold = rightPeakHold = linkedPeakHold;
            leftRmsHold = rightRmsHold = linkedRmsHold;
        }

        const auto nowMilliseconds = juce::Time::getMillisecondCounterHiRes();
        peakColumn.setLevels (leftPeak, rightPeak, leftPeakHold, rightPeakHold,
                              snapshot.over, leftPeak > 1.0f, rightPeak > 1.0f,
                              nowMilliseconds);
        rmsColumn.setLevels (leftRms, rightRms, leftRmsHold, rightRmsHold,
                             false, leftRms > 1.0f, rightRms > 1.0f,
                             nowMilliseconds);
        stereoStats.setReadings (mode == 3 ? "M" : mode == 2 ? "LINK" : "L",
                                 mode == 3 ? "S" : mode == 2 ? "LINK" : "R",
                                 MeterMasterProcessor::dynamicRangeDb (leftPeak, leftRms),
                                 MeterMasterProcessor::dynamicRangeDb (rightPeak, rightRms),
                                 snapshot.balance, snapshot.correlation);
    }

    void resetHoldMarkers()
    {
        peakColumn.resetHoldMarkers();
        rmsColumn.resetHoldMarkers();
    }

    void resized() override
    {
        panel.setBounds (getLocalBounds().reduced (8));
        auto content = panel.getBounds().reduced (12);
        constexpr int panelGap = 12;
        constexpr int statsWidth = 190;
        const auto meterWidth = juce::jmax (
            1, (content.getWidth() - statsWidth - panelGap * 2) / 2);
        peakColumn.setBounds (content.removeFromLeft (meterWidth));
        content.removeFromLeft (panelGap);
        rmsColumn.setBounds (content.removeFromLeft (meterWidth));
        content.removeFromLeft (panelGap);
        stereoStats.setBounds (content);
    }

private:
    MeterMasterProcessor& processor;
    mx::MxPanel panel { {}, {} };
    MeterColumn peakColumn { "PEAK" }, rmsColumn { "RMS" };
    StereoStatsColumn stereoStats;
    int mode = 1;
};

class MeterMasterEditor final : public juce::AudioProcessorEditor,
                                private juce::Timer
{
public:
    explicit MeterMasterEditor (MeterMasterProcessor& effect)
        : juce::AudioProcessorEditor (effect),
          processor (effect),
          body (effect),
          shell ({}, {}, mx::MxSizeClass::L)
    {
        modeSelector.addItemList (juce::StringArray { "Stereo", "Link", "M/S" }, 1);
        modeSelector.setSelectedId (1, juce::dontSendNotification);
        modeSelector.getComboBox().setTooltip (
            "Choose Stereo, linked level, or Mid/Side channel metering.");
        modeSelector.getComboBox().onChange = [this]
        {
            body.setMode (modeSelector.getSelectedId());
        };

        resetButton.setButtonText ("RESET HOLDS");
        resetButton.setActionStyle (true);
        resetButton.setPluginStandardStyle (true);
        resetButton.setTooltip ("Reset the peak and RMS hold readouts.");
        resetButton.onClick = [this]
        {
            processor.resetHolds();
            body.resetHoldMarkers();
        };

        shell.setPresetControlsVisible (false);
        shell.setResetControlVisible (false);
        shell.setSkin (mx::MxSkin::current());
        shell.setBody (body);
        shell.addExtraAction (modeSelector, 112);
        shell.addExtraAction (resetButton, 104);
        addAndMakeVisible (shell);

        const auto size = mx::MxPluginShell::sizeForClass (mx::MxSizeClass::L);
        setResizable (false, false);
        setSize (size.x, size.y);
        body.updateReadings();
        startTimerHz (30);
    }

    ~MeterMasterEditor() override { stopTimer(); }

    void resized() override
    {
        shell.setBounds (getLocalBounds());
    }

private:
    void timerCallback() override { body.updateReadings(); }

    MeterMasterProcessor& processor;
    MeterMasterBody body;
    mx::MxPluginShell shell;
    mx::MxComboBox modeSelector { "meter_mode" };
    mx::MxButton resetButton { "RESET HOLDS" };
};
}

juce::AudioProcessorEditor* createMeterMasterEditor (MeterMasterProcessor& processor)
{
    return new MeterMasterEditor (processor);
}
