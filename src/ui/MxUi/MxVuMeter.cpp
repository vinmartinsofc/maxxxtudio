#include "MxVuMeter.h"

#include "MxSkinManager.h"
#include "Fonts.h"
#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace mx
{
MxVuMeter::MxVuMeter()
    : skin (MxSkin::current())
{
    lastUpdateMs = juce::Time::getMillisecondCounterHiRes();
    MxSkinManager::getInstance().addChangeListener (this);
    startTimerHz (30);
    setSize (96, 96);
}

MxVuMeter::~MxVuMeter()
{
    stopTimer();
    MxSkinManager::getInstance().removeChangeListener (this);
}

void MxVuMeter::setSkin (MxSkin newSkin)
{
    skin = std::move (newSkin);
    rebuildCache();
    repaint();
}

void MxVuMeter::setValue (float linearPeak) noexcept
{
    const float peak = juce::jlimit (0.000001f, 2.0f,
                                     std::max (0.0f, linearPeak));
    targetValue.store (juce::Decibels::gainToDecibels (peak),
                       std::memory_order_relaxed);
}

void MxVuMeter::setTitle (const juce::String& newTitle)
{
    title = newTitle;
    repaint();
}

void MxVuMeter::paint (juce::Graphics& graphics)
{
    if (frameCache.isValid())
        graphics.drawImage (frameCache, getLocalBounds().toFloat());

    const float db = juce::jlimit (-20.0f, 3.0f,
                                   juce::jmax (displayedDb, overshootDb));
    const float proportion = (db + 20.0f) / 23.0f;
    const auto face = getLocalBounds().toFloat().reduced (7.0f);
    const float centreX = face.getX() + face.getWidth() * 0.5f;
    const float pivotY = face.getBottom() - 8.0f;
    const float angle = juce::degreesToRadians (
        juce::jmap (proportion, -52.0f, 52.0f));
    const float length = juce::jmin (face.getWidth() * 0.38f,
                                     face.getHeight() * 0.54f);

    juce::Path needleShadow;
    needleShadow.startNewSubPath (centreX, pivotY);
    needleShadow.lineTo (centreX + std::sin (angle) * length + 1.5f,
                         pivotY - std::cos (angle) * length + 1.5f);
    graphics.setColour (juce::Colours::black.withAlpha (0.62f));
    graphics.strokePath (needleShadow, juce::PathStrokeType (2.2f,
        juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path needle;
    needle.startNewSubPath (centreX, pivotY);
    needle.lineTo (centreX + std::sin (angle) * length,
                   pivotY - std::cos (angle) * length);
    graphics.setColour (skin.lavaCoreToken);
    graphics.strokePath (needle, juce::PathStrokeType (1.15f,
        juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    graphics.setColour (skin.lavaOrangeToken.withAlpha (0.38f));
    graphics.fillEllipse (centreX - 3.0f, pivotY - 3.0f, 6.0f, 6.0f);

    if (! title.isEmpty())
    {
        graphics.setColour (skin.textSecondary);
        graphics.setFont (Fonts::label (10.0f));
        graphics.drawText (title, getLocalBounds().removeFromBottom (14).toNearestInt(),
                           juce::Justification::centred, false);
    }
}

void MxVuMeter::resized()
{
    rebuildCache();
}

void MxVuMeter::rebuildCache()
{
    const int w = juce::jmax (1, getWidth());
    const int h = juce::jmax (1, getHeight());
    frameCache = juce::Image (juce::Image::ARGB, w, h, true);
    juce::Graphics graphics (frameCache);
    const auto bounds = getLocalBounds().toFloat();
    graphics.setColour (skin.meterWell.darker (0.18f));
    graphics.fillRoundedRectangle (bounds, 5.0f);

    graphics.setColour (skin.panelBorder);
    graphics.drawRoundedRectangle (bounds.reduced (0.5f), 5.0f, 1.0f);
    graphics.setColour (skin.lavaAmberToken.withAlpha (0.10f));
    graphics.drawRoundedRectangle (bounds.reduced (3.0f), 3.0f, 0.8f);

    const auto face = bounds.reduced (7.0f);
    juce::ColourGradient faceGradient (
        juce::Colours::black.withAlpha (0.42f), face.getX(), face.getY(),
        skin.meterScale.withAlpha (0.15f), face.getX(), face.getBottom(), false);
    graphics.setGradientFill (faceGradient);
    graphics.fillRoundedRectangle (face, 3.0f);

    const float scaleFontSize = juce::jlimit (6.5f, 8.5f,
                                               juce::jmin (face.getWidth(), face.getHeight()) * 0.09f);
    graphics.setFont (Fonts::mono (scaleFontSize));
    graphics.setColour (skin.meterScale);
    const juce::String labels[] = { "-20", "-10", "0", "+3" };
    const float xs[] = { face.getX() + 7.0f, face.getCentreX() - 17.0f,
                         face.getX() + face.getWidth() * 0.68f,
                         face.getRight() - 24.0f };
    for (int index = 0; index < 4; ++index)
    {
        graphics.drawText (labels[index],
                           juce::roundToInt (xs[index]),
                           juce::roundToInt (face.getY() + face.getHeight() * 0.45f),
                           24, 12, juce::Justification::centred, false);
    }

    const float redZoneX = face.getX() + face.getWidth() * 0.82f;
    graphics.setColour (skin.accentWarning.withAlpha (0.58f));
    graphics.fillRect (redZoneX, face.getY() + face.getHeight() * 0.43f,
                       face.getRight() - redZoneX - 5.0f, 1.5f);

    juce::Path reflection;
    reflection.addQuadrilateral (face.getX(), face.getY(),
                                 face.getX() + face.getWidth() * 0.72f, face.getY(),
                                 face.getX() + face.getWidth() * 0.36f, face.getBottom(),
                                 face.getX(), face.getBottom());
    graphics.setColour (juce::Colours::white.withAlpha (0.055f));
    graphics.fillPath (reflection);
}

void MxVuMeter::changeListenerCallback (juce::ChangeBroadcaster*)
{
    setSkin (MxSkin::current (256, 256, getDesktopScaleFactor()));
}

void MxVuMeter::timerCallback()
{
    if (! isShowing())
        return;

    const double now = juce::Time::getMillisecondCounterHiRes();
    const float elapsed = static_cast<float> (
        std::clamp ((now - lastUpdateMs) / 1000.0, 0.0, 0.1));
    lastUpdateMs = now;

    const float targetDb = juce::jlimit (-60.0f, 3.0f,
        targetValue.load (std::memory_order_relaxed));
    const float coefficient = targetDb > displayedDb
        ? 1.0f - std::exp (-elapsed / vuAttackSeconds)
        : 1.0f - std::exp (-elapsed / vuReleaseSeconds);
    displayedDb += (targetDb - displayedDb) * coefficient;

    if (targetDb > overshootDb)
        overshootDb = targetDb + 0.35f;
    overshootDb += (-60.0f - overshootDb)
                 * (1.0f - std::exp (-elapsed / vuOvershootDecaySeconds));

    repaint();
}
}
