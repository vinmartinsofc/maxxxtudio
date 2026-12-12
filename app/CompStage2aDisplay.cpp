#include "CompStage2aDisplay.h"

#include "Fonts.h"
#include "MxLayoutTokens.h"

CompStage2aDisplay::CompStage2aDisplay (CompMasterProcessor& processor)
    : compressor (processor), skin (mx::MxSkin::current())
{
    setName ("comp_stage2a_display");
    addAndMakeVisible (transferPanel);
    addAndMakeVisible (historyPanel);
    addAndMakeVisible (grMeter);
    transferPanel.addAndMakeVisible (compCurve);
#if MAXXXTUDIO_COMP_STAGE2C_HISTORY_UI
    historyPanel.addAndMakeVisible (grHistory);
#endif

    transferPanel.setContentPainter ([this] (
        juce::Graphics& graphics, juce::Rectangle<float> bounds)
    {
        drawCaption (graphics, bounds, "TRANSFER", skin);
    });
#if MAXXXTUDIO_COMP_STAGE2B_CURVE_UI
    compCurve.onThresholdDragStart = [this]
    {
        if (auto* threshold = compressor.getParameters()[0])
            threshold->beginChangeGesture();
    };
    compCurve.onThresholdChanged = [this] (float thresholdDb)
    {
        if (auto* threshold = compressor.getParameters()[0])
            threshold->setValueNotifyingHost ((thresholdDb + 60.0f) / 60.0f);
    };
    compCurve.onThresholdDragEnd = [this]
    {
        if (auto* threshold = compressor.getParameters()[0])
            threshold->endChangeGesture();
    };
#else
    compCurve.setVisible (false);
#endif
    historyPanel.setContentPainter ([this] (
        juce::Graphics& graphics, juce::Rectangle<float> bounds)
    {
        drawCaption (graphics, bounds, "GR HISTORY", skin);
    });
#if ! MAXXXTUDIO_COMP_STAGE2C_HISTORY_UI
    grHistory.setVisible (false);
#endif
    setSkin (skin);
}

void CompStage2aDisplay::setSkin (mx::MxSkin newSkin)
{
    skin = std::move (newSkin);
    transferPanel.setSkin (skin);
    compCurve.setSkin (skin);
    historyPanel.setSkin (skin);
    grHistory.setSkin (skin);
    grMeter.setSkin (skin);
    repaint();
}

void CompStage2aDisplay::refresh()
{
    grMeter.setGainReductionDb (compressor.gainReductionDb());
    grHistory.pushGainReductionDb (compressor.gainReductionDb());
    const auto parameters = compressor.getParameters();
    const auto thresholdDb = parameters[0]->getValue() * 60.0f - 60.0f;
    const auto ratio = 1.0f + parameters[1]->getValue() * 19.0f;
    const auto kneeDb = parameters[4]->getValue() * 24.0f;
    compCurve.setCurveParameters (thresholdDb, ratio, kneeDb);
    compCurve.setInputLevelDb (juce::Decibels::gainToDecibels (
        juce::jmax (compressor.inputPeak (0), compressor.inputPeak (1)), -96.0f));
}

void CompStage2aDisplay::resized()
{
    auto bounds = getLocalBounds();
    constexpr int transferWidth = 200;
    constexpr int meterWidth = 108;
    constexpr int gap = 12;

    transferPanel.setBounds (bounds.removeFromLeft (transferWidth));
    auto curveBounds = transferPanel.getContentBounds().withTrimmedTop (14.0f);
    compCurve.setBounds (curveBounds.toNearestInt());
    bounds.removeFromLeft (gap);
    grMeter.setBounds (bounds.removeFromRight (meterWidth));
    bounds.removeFromRight (gap);
    historyPanel.setBounds (bounds);
    auto historyBounds = historyPanel.getContentBounds().withTrimmedTop (14.0f);
    grHistory.setBounds (historyBounds.toNearestInt());
}

void CompStage2aDisplay::drawCaption (
    juce::Graphics& graphics, juce::Rectangle<float> bounds,
    const juce::String& text, const mx::MxSkin& skin)
{
    graphics.setColour (skin.textSecondary.withAlpha (0.82f));
    graphics.setFont (juce::Font (Fonts::label (11.0f))
                          .withExtraKerningFactor (0.12f));
    graphics.drawText (text,
        juce::Rectangle<int> (juce::roundToInt (bounds.getX()),
                              juce::roundToInt (bounds.getY()),
                              juce::roundToInt (bounds.getWidth()), 14),
        juce::Justification::centredLeft, false);
}
