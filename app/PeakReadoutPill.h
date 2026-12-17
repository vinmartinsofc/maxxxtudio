#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Arrangement.h"
#include "Theme.h"
#include <algorithm>
#include <cmath>
#include <functional>

class PeakReadoutPill final : public juce::Component,
                             public juce::SettableTooltipClient
{
public:
    PeakReadoutPill()
    {
        setTooltip (theme::ui ("Peak level; click to reset."));
    }

    std::function<void()> onReset;

    float peakDecibels() const noexcept { return peakDisplayDb; }
    const juce::String& text() const noexcept { return displayText; }

    void updatePeakLevel (float linearPeak)
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        const float currentDb = linearPeak > 0.000001f
            ? std::clamp (roll::gainToDecibels (linearPeak), -60.0f, 6.0f) : -60.0f;
        const float elapsedSeconds = lastPeakUpdateMs > 0.0
            ? static_cast<float> (std::clamp ((now - lastPeakUpdateMs) / 1000.0, 0.0, 0.1))
            : 0.0f;
        lastPeakUpdateMs = now;

        if (currentDb > peakDisplayDb)
        {
            peakDisplayDb = currentDb;
            peakHoldUntilMs = now + 1500.0;
        }
        else if (now >= peakHoldUntilMs)
        {
            peakDisplayDb = std::max (currentDb, peakDisplayDb - 26.0f * elapsedSeconds);
        }

        const auto nextText = formatPeakText (peakDisplayDb);
        const bool clippingNow = peakDisplayDb >= 0.0f;
        if (nextText != displayText || clippingNow != wasClipping)
        {
            displayText = nextText;
            wasClipping = clippingNow;
            repaint();
        }
    }

    void reset()
    {
        peakDisplayDb = -60.0f;
        peakHoldUntilMs = 0.0;
        lastPeakUpdateMs = juce::Time::getMillisecondCounterHiRes();
        displayText = "-inf dB";
        wasClipping = false;
        repaint();
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        if (event.mods.isLeftButtonDown())
        {
            reset();
            if (onReset)
                onReset();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        if (bounds.isEmpty())
            return;

        g.setColour (theme::background().darker (0.48f));
        g.fillRoundedRectangle (bounds, 3.5f);
        g.setColour (peakDisplayDb >= 0.0f
                         ? theme::recording().withAlpha (0.65f)
                         : theme::border().withAlpha (0.75f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), 3.5f, 1.0f);

        const auto dotBounds = juce::Rectangle<float> (
            bounds.getX() + 5.0f, bounds.getCentreY() - 2.5f, 5.0f, 5.0f);
        g.setColour (peakDisplayDb >= 0.0f
                         ? theme::recording()
                         : theme::textDim().withAlpha (0.75f));
        g.fillEllipse (dotBounds);

        auto textArea = getLocalBounds().withTrimmedLeft (12).withTrimmedRight (5);
        g.setColour (peakDisplayDb >= 0.0f ? theme::recording() : theme::textDim());
        g.setFont (Fonts::mono (9.5f));
        g.drawFittedText (displayText, textArea, juce::Justification::centredRight, 1);
    }

private:
    static juce::String formatPeakText (float db)
    {
        if (db <= -60.0f)
            return "-inf dB";
        if (std::abs (db) < 0.05f)
            return "0.0 dB";
        return (db >= 0.05f ? "+" : "") + juce::String (db, 1) + " dB";
    }

    float peakDisplayDb = -60.0f;
    double peakHoldUntilMs = 0.0;
    double lastPeakUpdateMs = 0.0;
    juce::String displayText { "-inf dB" };
    bool wasClipping = false;
};
